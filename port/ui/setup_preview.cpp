// The setup's lighting preview: the hidden run and its scene (port/ui/setup_preview.h)
#include "setup_preview.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

#define _Noreturn [[noreturn]] // (host.h is written for C)
extern "C" {
#include <port/host.h>
#undef _Noreturn
#include "../platform/setup_preview_child.h"
#include "../render/render.h"
}

namespace player_menu {

namespace {

using Clock = std::chrono::steady_clock;

// a run that takes longer is given up (about a second is usual; a slow disc drive or a busy computer more)
constexpr auto patience = std::chrono::seconds(60);
constexpr size_t scene_bytes_max = 16u << 20; // (a record's 4 MiB, its VRAM and tables at most)

struct Preview {
    PreviewState state = PreviewState::none;
    std::thread reader;
    std::atomic<bool> cancel{false}, done{false};
    // the reader's, until done
    std::vector<uint8_t> bytes;
    std::string why; // empty: the run ended well
    Clock::time_point started;
    RFrame *scene = nullptr;
    const char *test = "";
};
Preview preview;

// One chunk of the run's output after another into preview.bytes; false: cancelled, or too long or too much
bool wait_a_little() {
    if (preview.cancel) {
        preview.why = "cancelled";
        return false;
    }
    if (Clock::now() - preview.started > patience) {
        preview.why = "it took too long";
        return false;
    }
    return true;
}

bool keep(const uint8_t *data, size_t size) {
    if (preview.bytes.size() + size > scene_bytes_max) {
        preview.why = "it wrote too much";
        return false;
    }
    preview.bytes.insert(preview.bytes.end(), data, data + size);
    return true;
}

#ifdef _WIN32

std::wstring wide(const std::string &text) { // (argv's: the C runtime's code page, as the run's main gets it again)
    int n = MultiByteToWideChar(CP_ACP, 0, text.data(), int(text.size()), nullptr, 0);
    std::wstring out(size_t(n > 0 ? n : 0), L'\0');
    MultiByteToWideChar(CP_ACP, 0, text.data(), int(text.size()), out.data(), n);
    return out;
}

std::wstring this_program() {
    std::vector<wchar_t> path(32768);
    DWORD n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    return std::wstring(path.data(), n);
}

void run(std::string disc) {
    std::string quoted = disc;
    if (!quoted.empty() && quoted.back() == '\\') {
        quoted += '\\'; // (a backslash before the closing quote would escape it)
    }
    std::wstring program = this_program();
    std::wstring line = L"zeptar " + wide(PORT_SETUP_PREVIEW_CHILD) + L" \"" + wide(quoted) + L"\"";
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE from = nullptr, to = nullptr;
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                             OPEN_EXISTING, 0, nullptr);
    if (nul == INVALID_HANDLE_VALUE || !CreatePipe(&from, &to, &inherit, 1u << 20)) {
        preview.why = "no pipe";
        if (nul != INVALID_HANDLE_VALUE) {
            CloseHandle(nul);
        }
        return;
    }
    SetHandleInformation(from, HANDLE_FLAG_INHERIT, 0);
    // (only these two handles go along, not the game's open files)
    HANDLE along[2] = {nul, to};
    SIZE_T attributes_size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributes_size);
    std::vector<uint8_t> attributes(attributes_size);
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof startup;
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = startup.StartupInfo.hStdError = nul;
    startup.StartupInfo.hStdOutput = to;
    startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributes.data());
    PROCESS_INFORMATION info{};
    // (the run ends with this program, however it ends)
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);
    bool started =
        InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &attributes_size) &&
        UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, along, sizeof along,
                                  nullptr, nullptr) &&
        CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, TRUE,
                       CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT | BELOW_NORMAL_PRIORITY_CLASS,
                       nullptr, nullptr, &startup.StartupInfo, &info);
    DWORD error = GetLastError();
    CloseHandle(to);
    CloseHandle(nul);
    if (!started) {
        preview.why = "it did not start (error " + std::to_string(error) + ")";
    } else {
        AssignProcessToJobObject(job, info.hProcess);
        ResumeThread(info.hThread);
        CloseHandle(info.hThread);
        std::vector<uint8_t> part(1u << 20);
        for (;;) {
            DWORD there = 0, got = 0;
            if (!PeekNamedPipe(from, nullptr, 0, nullptr, &there, nullptr)) {
                break; // (the run closed its end: it is through)
            }
            if (there == 0) {
                if (!wait_a_little()) {
                    break;
                }
                Sleep(2);
                continue;
            }
            if (!ReadFile(from, part.data(), DWORD(std::min<size_t>(there, part.size())), &got, nullptr) ||
                !keep(part.data(), got)) {
                break;
            }
        }
        if (!preview.why.empty()) {
            TerminateProcess(info.hProcess, 1);
        }
        DWORD code = 1;
        if (WaitForSingleObject(info.hProcess, 5000) != WAIT_OBJECT_0) {
            TerminateProcess(info.hProcess, 1);
            WaitForSingleObject(info.hProcess, 5000);
        }
        GetExitCodeProcess(info.hProcess, &code);
        if (preview.why.empty() && code != 0) {
            preview.why = "it ended with code " + std::to_string(code);
        }
        CloseHandle(info.hProcess);
    }
    CloseHandle(from);
    CloseHandle(job);
}

#else

void run(std::string disc) {
    char program[4096];
    ssize_t n = readlink("/proc/self/exe", program, sizeof program - 1);
    int ends[2];
    if (n <= 0 || pipe2(ends, O_CLOEXEC) != 0) {
        preview.why = "no pipe";
        return;
    }
    program[n] = 0;
    char name[] = "zeptar", option[] = PORT_SETUP_PREVIEW_CHILD;
    char *argv[] = {name, option, disc.data(), nullptr};
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&actions, ends[1], 1);
    posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0);
    pid_t pid = -1;
    int error = posix_spawn(&pid, program, &actions, nullptr, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    close(ends[1]);
    if (error != 0) {
        preview.why = std::string("it did not start (") + std::strerror(error) + ")";
        close(ends[0]);
        return;
    }
    std::vector<uint8_t> part(1u << 16);
    for (;;) {
        pollfd ready{ends[0], POLLIN, 0};
        if (poll(&ready, 1, 20) <= 0) {
            if (!wait_a_little()) {
                break;
            }
            continue;
        }
        ssize_t got = read(ends[0], part.data(), part.size());
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0 || !keep(part.data(), size_t(got))) {
            break; // (0: the run closed its end: it is through)
        }
    }
    close(ends[0]);
    if (!preview.why.empty()) {
        kill(pid, SIGKILL);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    if (preview.why.empty() && !(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
        preview.why = "it ended badly";
    }
}

#endif

} // namespace

bool preview_test(const char *how) {
    if (std::strcmp(how, "loading") != 0 && std::strcmp(how, "fail") != 0) {
        return false;
    }
    preview.test = how;
    return true;
}

void preview_start() {
    if (preview.state != PreviewState::none) {
        return;
    }
    preview.state = PreviewState::loading;
    preview.started = Clock::now();
    if (std::strcmp(preview.test, "loading") == 0) {
        return;
    }
    preview.cancel = preview.done = false;
    preview.bytes.clear();
    preview.why.clear();
    std::string disc = std::strcmp(preview.test, "fail") == 0 ? "no such disc"
                       : port_options.disc != nullptr         ? port_options.disc
                                                              : "";
    preview.reader = std::thread([disc] {
        run(disc);
        preview.done = true;
    });
}

PreviewState preview_state() {
    if (preview.state != PreviewState::loading || !preview.done) {
        return preview.state;
    }
    preview.reader.join();
    preview.done = false;
    double ms = std::chrono::duration<double, std::milli>(Clock::now() - preview.started).count();
    if (preview.why.empty()) {
        preview.scene = render_record_unpack(preview.bytes.data(), preview.bytes.size());
        if (preview.scene == nullptr) {
            preview.why = "its output is no scene";
        }
    }
    if (preview.scene != nullptr) {
        port_log("[menu] setup preview: ready after %.0f ms (%u parts, %.1f MB)\n", ms, preview.scene->chunk_count,
                 double(preview.bytes.size()) / 1048576.0);
        preview.state = PreviewState::ready;
    } else {
        port_log("[menu] setup preview: none, %s (%.0f ms)\n", preview.why.c_str(), ms);
        preview.state = PreviewState::failed;
    }
    std::vector<uint8_t>().swap(preview.bytes);
    return preview.state;
}

PreviewState preview_wait() {
    while (preview.state == PreviewState::loading && preview.reader.joinable() && !preview.done) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return preview_state();
}

void preview_show(bool on) {
    render_preview_show(on ? preview.scene : nullptr);
}

void preview_stop() {
    preview_show(false);
    if (preview.reader.joinable()) {
        preview.cancel = true;
        preview.reader.join();
    }
    render_record_free(preview.scene);
    preview.scene = nullptr;
    preview.done = false;
    preview.bytes.clear();
    preview.state = PreviewState::none;
}

} // namespace player_menu
