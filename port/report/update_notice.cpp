// The update notice in the game (port/include/port/update_notice.h): the launcher's release check read back, and the
// request that hands an update over to the launcher. Verdite1's port/ext/update_notice.cpp and
// update_install_launcher.cpp in what they do, on the launcher's own parts (launcher/update_check.h,
// launcher/update_request.h), without a network client of the game's own.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>

#include <SDL3/SDL.h>

#include "update_check.h"
#include "update_request.h"

extern "C" {
#include "../platform/data_dir.h"
#include <port/update_notice.h>
void port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
int port_report_no_open(void); /* port/report/report_host.c: headless, or ZEPTAR_REPORT_NO_OPEN=1 */
}

#ifndef ZEPTAR_VERSION_TEXT
#define ZEPTAR_VERSION_TEXT
#endif
#define ZEPTAR_UPDATE_STRING_(x) #x
#define ZEPTAR_UPDATE_STRING(x) ZEPTAR_UPDATE_STRING_(x)

namespace fs = std::filesystem;

namespace {

using Clock = std::chrono::steady_clock;
constexpr auto reread_after = std::chrono::seconds(5); // (the launcher writes update.json early in a run)

// Check for Updates: asked of the launcher, which answers (launcher/update_request.h)
constexpr auto answer_look_every = std::chrono::milliseconds(200);
constexpr auto answer_wait = std::chrono::seconds(30); // (curl gives up a connection after 20 s)
constexpr auto check_again_after = std::chrono::seconds(60);

enum class CheckEnd { none, ok, failed, no_answer };

struct Check {
    std::string id; // the request's, "" before the first
    bool waiting = false;
    Clock::time_point asked_at, looked_at;
    CheckEnd end = CheckEnd::none;
};

struct Known {
    bool read = false;
    Clock::time_point read_at;
    std::optional<launcher::UpdateRelease> newer;
    launcher::UpdateKept kept;
};

Known known;
Check check;
std::string message;
bool quit_wanted = false;

fs::path data_file(const char *name) {
    char path[1024];
    port_data_folder(path, sizeof path, name, 0);
    return fs::path(path);
}

// the waits; ZEPTAR_UPDATE_TEST_WAIT_MS=N (a test only): N milliseconds at most for each
Clock::duration wait_of(Clock::duration usual) {
    const char *test = std::getenv("ZEPTAR_UPDATE_TEST_WAIT_MS");
    const Clock::duration most = std::chrono::milliseconds(test != nullptr ? std::atoi(test) : 0);
    return test != nullptr && test[0] != 0 && most < usual ? most : usual;
}

// The launcher's answer looked for, a few times a second while one is awaited (and after the wait ran out: a late
// answer still counts)
void look_for_answer() {
    const auto now = Clock::now();
    if (check.id.empty() || check.end == CheckEnd::ok || check.end == CheckEnd::failed ||
        now - check.looked_at < wait_of(answer_look_every)) {
        return;
    }
    check.looked_at = now;
    if (const std::optional<bool> ok = launcher::update_answer_read(data_file("update-checked.json"), check.id)) {
        check.waiting = false;
        check.end = *ok ? CheckEnd::ok : CheckEnd::failed;
        const launcher::UpdateKept kept = launcher::update_check_kept(data_file("update.json"));
        if (*ok && !kept.skipped.empty() && kept.skipped == kept.tag) {
            launcher::update_check_skip(data_file("update.json"), ""); // (asked for: a skipped release shows again)
        }
        known.read = false;
        port_log("[update] check: %s, latest %s\n", *ok ? "ok" : "failed",
                 kept.tag.empty() ? "none" : kept.tag.c_str());
    } else if (check.waiting && now - check.asked_at >= wait_of(answer_wait)) {
        check.waiting = false;
        check.end = CheckEnd::no_answer;
        port_log("[update] check: the launcher did not answer\n");
    }
}

bool check_is_off() {
    const char *off = std::getenv("ZEPTAR_UPDATE_CHECK");
    return off != nullptr && std::strcmp(off, "0") == 0;
}

const std::optional<launcher::UpdateRelease> &newer_release() {
    const auto now = Clock::now();
    if (known.read && now - known.read_at < reread_after) {
        return known.newer;
    }
    known.read = true;
    known.read_at = now;
    const std::string version = port_update_version();
    known.newer.reset();
    if (version.empty()) {
        return known.newer; // (a developer's build: never told, as the launcher never asks for one)
    }
    launcher::UpdateCheckRequest request;
    request.running_version = version;
    request.state_file = data_file("update.json");
    request.now_s = std::chrono::duration_cast<std::chrono::seconds>(
                        std::chrono::system_clock::now().time_since_epoch())
                        .count();
    request.pace = launcher::UpdatePace::Hourly;
    request.fetch_latest = [] { return std::optional<std::string>(); }; // (the kept answer only: no network here)
    known.newer = launcher::update_check_run(request);
    known.kept = launcher::update_check_kept(request.state_file);
    return known.newer;
}

} // namespace

extern "C" const char *port_update_version(void) {
    static std::string version;
    const char *test = std::getenv("ZEPTAR_UPDATE_TEST_VERSION"); // (a test's: the game takes itself for it)
    version = test != nullptr && test[0] != 0 ? test : ZEPTAR_UPDATE_STRING(ZEPTAR_VERSION_TEXT);
    return version.c_str();
}

extern "C" const char *port_update_newer(void) {
    const std::optional<launcher::UpdateRelease> &newer = newer_release();
    return newer ? newer->tag.c_str() : "";
}

extern "C" void port_update_reload(void) {
    known.read = false;
}

extern "C" int port_update_by_launcher(void) {
    const char *launcher = std::getenv("ZEPTAR_LAUNCHER");
    return launcher != nullptr && launcher[0] != 0 && std::strcmp(launcher, "0") != 0;
}

extern "C" int port_update_checking(void) {
    look_for_answer();
    return check.waiting ? 1 : 0;
}

extern "C" const char *port_update_check_blocked(void) {
    static std::string why;
    why.clear();
    if (port_update_version()[0] == 0) {
        why = "Requires a release build.";
    } else if (!port_update_by_launcher()) {
        why = "Requires the launcher. Start Zeptar from it to check for updates.";
    } else if (check_is_off()) {
        why = "Update checks are turned off (ZEPTAR_UPDATE_CHECK=0).";
    } else if (port_update_checking()) {
        why = "Checking...";
    } else if (!check.id.empty()) {
        const auto left = check.asked_at + wait_of(check_again_after) - Clock::now();
        if (left > Clock::duration::zero()) {
            const auto seconds = std::chrono::ceil<std::chrono::seconds>(left).count();
            why = "Available again in " + std::to_string(seconds) + " s.";
        }
    }
    return why.c_str();
}

extern "C" void port_update_check_start(void) {
    if (port_update_check_blocked()[0] != 0) {
        return;
    }
    static int number;
    const auto now = Clock::now();
    const std::string id = std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + "-" +
                           std::to_string(++number);
    message.clear();
    check = Check{id, true, now, now, CheckEnd::none};
    std::error_code error;
    fs::remove(data_file("update-checked.json"), error);
    if (!launcher::update_ask_write(data_file("update-check.json"), id)) {
        check.waiting = false;
        check.end = CheckEnd::failed;
        port_log("[update] update-check.json could not be written\n");
        return;
    }
    port_log("[update] check asked of the launcher\n");
}

extern "C" const char *port_update_status(void) {
    static std::string text;
    const std::string version = port_update_version();
    if (version.empty()) {
        text = "Developer build. Update checks are off.";
        return text.c_str();
    }
    if (port_update_checking()) {
        text = "Checking for updates...";
        return text.c_str();
    }
    const std::optional<launcher::UpdateRelease> &newer = newer_release();
    const launcher::UpdateKept &kept = known.kept;
    if (newer) {
        text = "Zeptar " + newer->tag + " is available. You have " + version + ".";
    } else if (check.end == CheckEnd::failed) {
        text = "The update check failed. Check your internet connection.";
    } else if (check.end == CheckEnd::no_answer) {
        text = "The launcher did not answer. Restart Zeptar from the launcher to check again.";
    } else if (!kept.tag.empty() && kept.tag == kept.skipped && launcher::version_is_newer(kept.tag, version)) {
        text = "Zeptar " + kept.tag + " was skipped. You have " + version + ".";
    } else if (kept.checked_s == 0) {
        text = "Zeptar " + version + ". No update check has finished yet.";
    } else {
        text = "Zeptar " + version + " is up to date.";
    }
    return text.c_str();
}

extern "C" void port_update_start(void) {
    const std::optional<launcher::UpdateRelease> newer = newer_release();
    if (!newer) {
        message = "No update available.";
        return;
    }
    if (port_update_by_launcher()) {
        if (!launcher::update_request_write(data_file("update-request.json"), newer->tag)) {
            message = "Could not pass the update request to the launcher.";
            port_log("[update] update-request.json could not be written for %s\n", newer->tag.c_str());
            return;
        }
        port_log("[update] the launcher installs %s once the game has quit\n", newer->tag.c_str());
        message = "Closing the game to update to " + newer->tag + ".";
        quit_wanted = true;
        return;
    }
    port_log("[update] no launcher: the release's page %s\n", newer->page_url.c_str());
    if (port_report_no_open()) {
        message = "Release page: " + newer->page_url + " (not opened).";
        return;
    }
    if (!SDL_OpenURL(newer->page_url.c_str())) {
        message = "Could not open the release page: " + newer->page_url;
        port_log("[update] cannot open %s: %s\n", newer->page_url.c_str(), SDL_GetError());
        return;
    }
    message = "Release page opened in your browser.";
}

extern "C" void port_update_skip(void) {
    const std::optional<launcher::UpdateRelease> newer = newer_release();
    if (!newer) {
        return;
    }
    launcher::update_check_skip(data_file("update.json"), newer->tag);
    port_log("[update] %s skipped: not announced again\n", newer->tag.c_str());
    message = newer->tag + " skipped. Newer releases still show.";
    port_update_reload();
}

extern "C" const char *port_update_message(void) {
    return message.c_str();
}

extern "C" int port_update_quit_wanted(void) {
    return quit_wanted ? 1 : 0;
}
