// The problem report (port/include/port/problem_report.h; docs/PROBLEM_REPORTS.md), as Holyland's and Citadel's: the
// facts taken, the zip made and the issue form opened, all on the main thread at the menu's press (the zip is a few
// MB at most, written in well under a second).
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "pc_facts.hpp"
#include "report_bundle.hpp"
#include "report_text.hpp"

extern "C" {
#include "../platform/data_dir.h"
#include <port/automap.h>
#include <port/problem_report.h>
#include <port/quicksave.h>
#include <port/update_notice.h>
#include "../platform/save_slots.h"
void port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
void port_state_notify(const char *format, ...) __attribute__((__format__(__printf__, 1, 2)));
}

#ifndef ZEPTAR_BUILD
#define ZEPTAR_BUILD unknown
#endif
#define REPORT_STRING_(x) #x
#define REPORT_STRING(x) REPORT_STRING_(x)

namespace fs = std::filesystem;

namespace {

constexpr const char *repository = "verdite-project/zeptar";
constexpr std::size_t link_bytes = 8000;        // GitHub refuses a much longer link
constexpr std::size_t log_head_lines = 300;      // a log file's start: the build, the GPU, the options
constexpr std::size_t log_tail_bytes = 3u << 20; // and its end: what happened last
constexpr std::size_t previous_tail_bytes = 512u << 10;
constexpr int kept_log_bytes = 300 * 1024;        // the port's own lines kept in memory (port_log_kept)

constexpr const char *readme =
    "A Zeptar problem report (made by the F1 menu's Report a Problem).\n\n"
    "system.txt         the build, the system, the CPU, memory, the GPU, SDL, displays, the window, free disk\n"
    "game.txt           where in the game, the run, and what the report could not take\n"
    "settings.ini       the settings file (keys, mouse, picture, sound)\n"
    "environment.txt    the command line and the variables that change the game, SDL or the GPU's driver\n"
    "logs/game.log      this run's log\n"
    "logs/previous.log  the run before's log (under the launcher)\n"
    "saves/             the newest quick save and its map, when Include My Quick Save was on\n\n"
    "The home folder, the user's and the computer's names and e-mail addresses are taken out of the texts.\n";

std::string message;
bool include_quick = false;
long report_at = -1; // --report-at's vblank (-1: none)
bool report_at_quick = false;

std::string format(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
std::string format(const char *fmt, ...) {
    char line[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    return line;
}

fs::path data_path(const char *sub) {
    char path[1024];
    port_data_folder(path, sizeof path, sub, 0);
    return fs::path(path);
}

std::string utf8(const fs::path &path) {
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::string utf8_generic(const fs::path &path) {
    const auto text = path.generic_u8string();
    return std::string(text.begin(), text.end());
}

// ---- The facts ----------------------------------------------------------------------------------------------------

std::string build_facts() {
    const std::string version = port_update_version();
    std::string out = "Zeptar: " + (version.empty() ? std::string("a developer's build") : version) +
                      " (build " REPORT_STRING(ZEPTAR_BUILD) ")\n";
#if defined(__OPTIMIZE__)
    out += "Build: optimized";
#else
    out += "Build: NOT optimized (a debug build: slow)";
#endif
#if defined(__clang__)
    out += format("; clang %s\n", __clang_version__);
#elif defined(__GNUC__)
    out += format("; gcc %s\n", __VERSION__);
#else
    out += "\n";
#endif
    return out;
}

std::string sdl_facts() {
    const int v = SDL_GetVersion();
    std::string out = format("SDL: %d.%d.%d, video %s, audio %s\n", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v),
                             SDL_VERSIONNUM_MICRO(v), SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none",
                             SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none");
    int count = 0;
    if (SDL_DisplayID *displays = SDL_GetDisplays(&count)) {
        for (int i = 0; i < count; i++) {
            const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(displays[i]);
            out += format("Display %d: %s, %dx%d at %.2f Hz, scale %.2f\n", i + 1,
                          SDL_GetDisplayName(displays[i]) ? SDL_GetDisplayName(displays[i]) : "?", mode ? mode->w : 0,
                          mode ? mode->h : 0, mode ? double(mode->refresh_rate) : 0.0,
                          double(SDL_GetDisplayContentScale(displays[i])));
        }
        SDL_free(displays);
    }
    int windows = 0;
    if (SDL_Window **list = SDL_GetWindows(&windows)) {
        for (int i = 0; i < windows; i++) {
            int w = 0, h = 0, pw = 0, ph = 0;
            SDL_GetWindowSize(list[i], &w, &h);
            SDL_GetWindowSizeInPixels(list[i], &pw, &ph);
            const SDL_WindowFlags flags = SDL_GetWindowFlags(list[i]);
            out += format("Window: %dx%d (%dx%d pixels)%s%s%s\n", w, h, pw, ph,
                          (flags & SDL_WINDOW_FULLSCREEN) ? ", fullscreen" : "",
                          (flags & SDL_WINDOW_MAXIMIZED) ? ", maximized" : "",
                          (flags & SDL_WINDOW_HIDDEN) ? ", hidden" : "");
        }
        SDL_free(list);
    }
    int pads = 0;
    if (SDL_JoystickID *ids = SDL_GetGamepads(&pads)) {
        for (int i = 0; i < pads; i++) {
            const char *name = SDL_GetGamepadNameForID(ids[i]);
            out += format("Controller %d: %s\n", i + 1, name ? name : "?");
        }
        SDL_free(ids);
    }
    if (pads == 0) {
        out += "Controllers: none\n";
    }
    return out;
}

std::string system_facts() {
    char gpu[512];
    port_report_gpu(gpu, sizeof gpu);
    return build_facts() + report::os_facts() + report::cpu_facts() + report::memory_facts() +
           report::process_memory_facts("The game") + "GPU: " + gpu + "\n" + sdl_facts() +
           report::disk_facts(data_path(nullptr));
}

// The form's "Where in the game": the area (its name, the game's own) and the place, the player's HP and MP
std::string where_in_game() {
    PortQuickInfo now{};
    if (!st_quick_where(&now)) {
        return "Not in play (the title screen, a movie, or an area loading)";
    }
    std::string where = std::string(automap_area_name(now.area)) + " (area " + std::to_string(now.area) + ")";
    if (const char *world = automap_area_world(now.area)) {
        where += std::string(", ") + world;
    }
    // (4096 a cell, as the teleport's pasted place takes it: F1 developers' menu)
    where += format(", at %d, %d, %d, heading %d. HP %d/%d, MP %d/%d", now.position[0], now.position[1],
                    now.position[2], now.rotation[1] & 4095, now.hp, now.max_hp, now.mp, now.max_mp);
    return where;
}

std::string run_facts(const std::string &log_source) {
    const std::string disc = port_report_disc();
    char slot_name[128];
    port_save_slot_name(port_save_slot(), slot_name, sizeof slot_name);
    std::string out = format("Vblanks: %u (about %u s of the game's time)\n", port_report_vblanks(),
                             port_report_vblanks() / 60);
    out += "Disc: " + (disc.empty() ? std::string("none") : utf8(fs::path(disc).filename())) + "\n";
    out += format("Save slot: %d (%s)\n", port_save_slot(), slot_name);
    out += std::string("Started by: ") + (port_update_by_launcher() ? "the launcher" : "itself (no launcher)") + "\n";
    if (port_report_headless()) {
        out += "Headless: yes\n";
    }
    const std::string newer = port_update_newer();
    if (!newer.empty()) {
        out += "A newer release is out: " + newer + "\n";
    }
    out += "Log: " + log_source + "\n";
    return out;
}

// ---- The log -------------------------------------------------------------------------------------------------------

// The file the game's output goes to, when it is one: a shell's or a .bat's redirect (st-play.bat's zeptar.log)
std::optional<fs::path> output_file() {
#ifdef _WIN32
    for (DWORD which : {STD_ERROR_HANDLE, STD_OUTPUT_HANDLE}) {
        HANDLE handle = GetStdHandle(which);
        if (handle == nullptr || handle == INVALID_HANDLE_VALUE || GetFileType(handle) != FILE_TYPE_DISK) {
            continue;
        }
        wchar_t path[1024];
        DWORD n = GetFinalPathNameByHandleW(handle, path, DWORD(std::size(path)), FILE_NAME_NORMALIZED);
        if (n == 0 || n >= std::size(path)) {
            continue;
        }
        std::wstring text(path, n);
        if (text.rfind(L"\\\\?\\UNC\\", 0) == 0) {
            text = L"\\\\" + text.substr(8);
        } else if (text.rfind(L"\\\\?\\", 0) == 0) {
            text = text.substr(4);
        }
        return fs::path(text);
    }
#else
    for (const char *fd : {"/proc/self/fd/2", "/proc/self/fd/1"}) {
        char path[4096];
        ssize_t n = readlink(fd, path, sizeof path - 1);
        struct stat info {};
        if (n <= 0 || path[0] != '/') {
            continue;
        }
        path[n] = 0;
        if (stat(path, &info) == 0 && S_ISREG(info.st_mode)) {
            return fs::path(path);
        }
    }
#endif
    return std::nullopt;
}

std::string kept_lines() {
    std::vector<char> text(kept_log_bytes);
    port_log_kept(text.data(), int(text.size()));
    return text.data();
}

// ---- Making one ----------------------------------------------------------------------------------------------------

void say(const std::string &text) {
    message = text;
    port_state_notify("%s", text.c_str()); // (and logged)
}

void make_report(bool with_quick) {
    const std::string stamp = report::report_timestamp();
    const fs::path reports = data_path("reports");
    const std::vector<report::Redaction> words = report::private_words();
    report::ReportBundle bundle(words);
    std::string notes;

    bundle.add_text("README.txt", readme);
    const std::string system = system_facts();
    bundle.add_text("system.txt", system);
    bundle.add_text("environment.txt", report::environment_facts(report::this_command_line()));
    if (const char *settings = port_report_settings_file()) {
        if (std::optional<std::string> text = report::read_text(fs::path(settings))) {
            bundle.add_text("settings.ini", *text);
        } else {
            notes += "No settings.ini: " + std::string(settings) + " could not be read (none written yet)\n";
        }
    } else {
        notes += "No settings.ini: this run reads none (headless)\n";
    }

    // the log: the output's own file, else the launcher's zeptar.log, else the port's own lines kept in memory
    std::string log_source;
    const std::optional<fs::path> output = output_file();
    const fs::path launcher_log = data_path("zeptar.log");
    std::error_code error;
    if (output && bundle.add_log("logs/game.log", *output, log_head_lines, log_tail_bytes)) {
        log_source = "the game's output, " + utf8(*output);
    } else if (port_update_by_launcher() && fs::exists(launcher_log, error) &&
               bundle.add_log("logs/game.log", launcher_log, log_head_lines, log_tail_bytes)) {
        log_source = "the launcher's zeptar.log";
    } else {
        bundle.add_text("logs/game.log", kept_lines());
        log_source = "the port's own lines kept in memory (the output goes to no file)";
        notes += "The log is the port's own lines only (some of the renderer's and the system's are not kept): start "
                 "Zeptar from its launcher, or send its output to a file, for the whole log\n";
    }
    if (port_update_by_launcher()) {
        const fs::path previous = data_path("zeptar.prev.log");
        if (fs::exists(previous, error)) {
            (void)bundle.add_log("logs/previous.log", previous, 100, previous_tail_bytes);
        }
    }

    if (with_quick) {
        char quick[1024];
        if (port_quick_newest(quick, sizeof quick)) {
            const fs::path file = fs::path(quick);
            bundle.add_save("saves/" + utf8(file.filename()), file);
            fs::path map = file;
            map.replace_extension(".stamap");
            if (fs::exists(map, error)) {
                bundle.add_save("saves/" + utf8(map.filename()), map);
            }
        } else {
            notes += "No quick save: the current slot has none\n";
        }
    }

    const std::string where = where_in_game();
    const std::string run = run_facts(log_source);
    bundle.add_text("game.txt", "Where: " + where + "\n" + run + (notes.empty() ? "" : "\nNot in this report:\n" + notes));

    const std::string name = "zeptar-report-" + stamp;
    const std::optional<fs::path> zip = bundle.write(reports, name);
    if (!zip) {
        say("The report could not be saved in " + bundle.redacted(utf8(reports)) + ".");
        return;
    }
    const std::string details = "Report file: " + utf8(zip->filename()) + "\n\n" + system + "\n" + run;
    const std::string url =
        report::issue_url({repository, "", "", bundle.redacted(where), bundle.redacted(details)}, link_bytes);
    port_log("[report] %s (%ju bytes), the form's link %zu bytes\n", utf8(zip->filename()).c_str(),
             std::uintmax_t(fs::file_size(*zip, error)), url.size());
    if (port_report_no_open()) {
        fs::path link = *zip;
        link += ".url.txt";
        std::ofstream(link, std::ios::binary) << url << "\n";
        say("Report saved: " + utf8(zip->filename()) + " (nothing opened: headless or ZEPTAR_REPORT_NO_OPEN).");
        return;
    }
    const bool form = SDL_OpenURL(url.c_str());
    if (!form) {
        port_log("[report] the form could not be opened: %s\n", SDL_GetError());
    }
    if (!SDL_OpenURL(report::file_link(utf8_generic(zip->parent_path())).c_str())) {
        port_log("[report] the folder could not be opened: %s\n", SDL_GetError());
    }
    say(form ? "Report saved: " + utf8(zip->filename()) +
                   ". Drag it into the GitHub form in your browser (its folder is open too)."
             : "Report saved: " + utf8(zip->filename()) + " in your data folder's reports. Open github.com/" +
                   repository + "/issues and drag it into a new issue.");
}

} // namespace

extern "C" void port_report_start(void) {
    make_report(include_quick);
}

extern "C" const char *port_report_message(void) {
    return message.c_str();
}

extern "C" int port_report_include_quick(void) {
    return include_quick ? 1 : 0;
}

extern "C" void port_report_set_include_quick(int on) {
    include_quick = on != 0;
}

extern "C" void port_report_vblank(void) {
    if (report_at >= 0 && port_report_vblanks() >= unsigned(report_at)) {
        report_at = -1;
        make_report(report_at_quick);
    }
}

extern "C" int port_report_parse_option(int argc, char **argv, int *i) {
    if (std::strcmp(argv[*i], "--report-at") != 0) {
        return 0;
    }
    if (*i + 1 >= argc) {
        std::fprintf(stderr, "--report-at wants VBLANK[,quick]\n");
        std::exit(1);
    }
    const char *value = argv[++*i];
    char *end = nullptr;
    report_at = std::strtol(value, &end, 10);
    report_at_quick = end != nullptr && std::strcmp(end, ",quick") == 0;
    if (end == value || report_at < 0 || (*end != 0 && !report_at_quick)) {
        std::fprintf(stderr, "--report-at wants VBLANK[,quick], not %s\n", value);
        std::exit(1);
    }
    return 1;
}

extern "C" const char *port_report_usage(void) {
    return "  --report-at VBLANK[,quick]  make a problem report (F1 > Report a Problem) at that vblank, with the\n"
           "                    newest quick save given quick (headless: nothing opened, the link in <zip>.url.txt)\n";
}
