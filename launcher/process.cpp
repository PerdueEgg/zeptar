// A program the launcher starts (process.h)
#include "process.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <climits>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace launcher {

namespace fs = std::filesystem;

std::string utf8(const fs::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

fs::path path_of(const std::string &text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

#ifdef _WIN32

namespace {

std::wstring widen(const std::string &text) {
    if (text.empty())
        return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0);
    std::wstring out(n > 0 ? std::size_t(n) : 0, L'\0');
    if (n > 0)
        MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), out.data(), n);
    return out;
}

// One argument as CommandLineToArgvW (and the C runtime) reads it back
void append_quoted(std::wstring &line, const std::wstring &arg) {
    if (!line.empty())
        line += L' ';
    line += L'"';
    std::size_t backslashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++backslashes;
            continue;
        }
        line.append(c == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
        backslashes = 0;
        line += c;
    }
    line.append(backslashes * 2, L'\\');
    line += L'"';
}

// The launcher's environment with `extra` set over it, as CreateProcessW takes it
std::wstring environment_block(const std::vector<std::pair<std::string, std::string>> &extra) {
    std::vector<std::wstring> entries;
    if (wchar_t *strings = GetEnvironmentStringsW()) {
        for (const wchar_t *at = strings; *at != 0; at += wcslen(at) + 1)
            entries.emplace_back(at);
        FreeEnvironmentStringsW(strings);
    }
    for (const auto &[name, value] : extra) {
        const std::wstring key = widen(name) + L"=";
        for (auto it = entries.begin(); it != entries.end();) {
            if (it->size() >= key.size() && _wcsnicmp(it->c_str(), key.c_str(), key.size()) == 0)
                it = entries.erase(it);
            else
                ++it;
        }
        entries.push_back(key + widen(value));
    }
    std::wstring block;
    for (const std::wstring &entry : entries) {
        block += entry;
        block += L'\0';
    }
    block += L'\0';
    return block;
}

class WindowsProcess final : public Process {
public:
    WindowsProcess(HANDLE process, HANDLE output) : process_(process), output_(output) {}
    ~WindowsProcess() override {
        if (output_ != nullptr)
            CloseHandle(output_);
        CloseHandle(process_);
    }

    std::string read(bool wait) override {
        if (output_ == nullptr)
            return {};
        DWORD available = 0;
        if (!wait) {
            if (!PeekNamedPipe(output_, nullptr, 0, nullptr, &available, nullptr) || available == 0)
                return {};
        }
        char bytes[4096];
        DWORD got = 0;
        if (!ReadFile(output_, bytes, wait ? DWORD(sizeof bytes) : (available < sizeof bytes ? available : DWORD(sizeof bytes)),
                      &got, nullptr) ||
            got == 0) {
            if (wait) {
                CloseHandle(output_);
                output_ = nullptr;
            }
            return {};
        }
        return std::string(bytes, got);
    }

    std::optional<int> exit_code() override {
        if (WaitForSingleObject(process_, 0) != WAIT_OBJECT_0)
            return std::nullopt;
        DWORD code = 1;
        GetExitCodeProcess(process_, &code);
        return int(code);
    }

    int wait() override {
        WaitForSingleObject(process_, INFINITE);
        return exit_code().value_or(1);
    }

    void kill() override { TerminateProcess(process_, 1); }

private:
    HANDLE process_;
    HANDLE output_;
};

} // namespace

std::unique_ptr<Process> Process::start(const ProcessSpec &spec, std::string &why) {
    if (spec.argv.empty()) {
        why = "no program";
        return nullptr;
    }
    std::wstring line;
    for (const std::string &arg : spec.argv)
        append_quoted(line, widen(arg));
    std::wstring environment = environment_block(spec.env);

    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE read_end = nullptr, write_end = nullptr;
    HANDLE null_in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0,
                                 nullptr);
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = null_in;
    if (spec.capture_output) {
        if (!CreatePipe(&read_end, &write_end, &inherit, 0)) {
            why = "cannot make a pipe (" + std::to_string(GetLastError()) + ")";
            CloseHandle(null_in);
            return nullptr;
        }
        SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);
        startup.hStdOutput = startup.hStdError = write_end;
    } else {
        startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    }
    PROCESS_INFORMATION info{};
    const BOOL started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE,
                                        CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW, environment.data(), nullptr,
                                        &startup, &info);
    const DWORD error = GetLastError();
    if (write_end != nullptr)
        CloseHandle(write_end);
    if (null_in != INVALID_HANDLE_VALUE)
        CloseHandle(null_in);
    if (!started) {
        if (read_end != nullptr)
            CloseHandle(read_end);
        why = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? "it is not there"
                                                                             : "error " + std::to_string(error);
        return nullptr;
    }
    CloseHandle(info.hThread);
    return std::make_unique<WindowsProcess>(info.hProcess, read_end);
}

fs::path program_folder() {
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), DWORD(buffer.size()));
        if (length == 0)
            return {};
        if (length < buffer.size())
            return fs::path(std::wstring(buffer.data(), length)).parent_path();
        buffer.resize(buffer.size() * 2);
    }
}

#else

namespace {

class PosixProcess final : public Process {
public:
    PosixProcess(pid_t pid, int output) : pid_(pid), output_(output) {}
    ~PosixProcess() override {
        if (output_ >= 0)
            close(output_);
        if (!code_) {
            // (not waited for: ended, so that no zombie is left)
            ::kill(pid_, SIGKILL);
            int status = 0;
            waitpid(pid_, &status, 0);
        }
    }

    std::string read(bool wait) override {
        if (output_ < 0)
            return {};
        pollfd fd{output_, POLLIN, 0};
        int ready;
        do {
            ready = poll(&fd, 1, wait ? -1 : 0);
        } while (ready < 0 && errno == EINTR);
        if (ready <= 0)
            return {};
        char bytes[4096];
        ssize_t got;
        do {
            got = ::read(output_, bytes, sizeof bytes);
        } while (got < 0 && errno == EINTR);
        if (got <= 0) {
            close(output_);
            output_ = -1;
            return {};
        }
        return std::string(bytes, std::size_t(got));
    }

    std::optional<int> exit_code() override {
        if (!code_) {
            int status = 0;
            if (waitpid(pid_, &status, WNOHANG) == pid_)
                code_ = decode(status);
        }
        return code_;
    }

    int wait() override {
        while (!code_) {
            int status = 0;
            const pid_t got = waitpid(pid_, &status, 0);
            if (got == pid_)
                code_ = decode(status);
            else if (got < 0 && errno != EINTR)
                code_ = 1;
        }
        return *code_;
    }

    void kill() override {
        if (!code_)
            ::kill(pid_, SIGKILL);
    }

private:
    static int decode(int status) {
        if (WIFEXITED(status))
            return WEXITSTATUS(status);
        if (WIFSIGNALED(status))
            return -WTERMSIG(status);
        return 1;
    }

    pid_t pid_;
    int output_;
    std::optional<int> code_;
};

} // namespace

std::unique_ptr<Process> Process::start(const ProcessSpec &spec, std::string &why) {
    if (spec.argv.empty()) {
        why = "no program";
        return nullptr;
    }
    int fds[2] = {-1, -1};
    if (spec.capture_output && pipe(fds) != 0) {
        why = std::string("cannot make a pipe: ") + std::strerror(errno);
        return nullptr;
    }
    // (made before fork: the child only execs)
    std::vector<char *> argv;
    for (const std::string &arg : spec.argv)
        argv.push_back(const_cast<char *>(arg.c_str()));
    argv.push_back(nullptr);
    int report[2] = {-1, -1}; // the child's exec error, if any
    if (pipe(report) != 0) {
        why = std::string("cannot make a pipe: ") + std::strerror(errno);
        return nullptr;
    }
    fcntl(report[1], F_SETFD, FD_CLOEXEC);
    const pid_t pid = fork();
    if (pid < 0) {
        why = std::string("cannot start it: ") + std::strerror(errno);
        return nullptr;
    }
    if (pid == 0) {
        const int null_in = open("/dev/null", O_RDONLY);
        if (null_in >= 0)
            dup2(null_in, 0);
        if (spec.capture_output) {
            dup2(fds[1], 1);
            dup2(fds[1], 2);
            close(fds[0]);
            close(fds[1]);
        }
        close(report[0]);
        for (const auto &[name, value] : spec.env)
            setenv(name.c_str(), value.c_str(), 1);
        execvp(argv[0], argv.data()); // (a bare name, curl, is found on PATH; a path is taken as it is)
        const int error = errno;
        (void)!write(report[1], &error, sizeof error);
        _exit(127);
    }
    close(report[1]);
    int error = 0;
    ssize_t got;
    do {
        got = ::read(report[0], &error, sizeof error);
    } while (got < 0 && errno == EINTR);
    close(report[0]);
    if (spec.capture_output)
        close(fds[1]);
    if (got == sizeof error) {
        int status = 0;
        waitpid(pid, &status, 0);
        if (spec.capture_output)
            close(fds[0]);
        why = error == ENOENT ? "it is not there" : std::strerror(error);
        return nullptr;
    }
    return std::make_unique<PosixProcess>(pid, spec.capture_output ? fds[0] : -1);
}

fs::path program_folder() {
    std::error_code error;
    const fs::path self = fs::read_symlink("/proc/self/exe", error);
    return error ? fs::path() : self.parent_path();
}

#endif

} // namespace launcher
