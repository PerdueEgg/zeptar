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

constexpr auto reread_after = std::chrono::seconds(5); // (the launcher writes update.json once, early in a run)

struct Known {
    bool read = false;
    std::chrono::steady_clock::time_point read_at;
    std::optional<launcher::UpdateRelease> newer;
};

Known known;
std::string message;
bool quit_wanted = false;

fs::path data_file(const char *name) {
    char path[1024];
    port_data_folder(path, sizeof path, name, 0);
    return fs::path(path);
}

const std::optional<launcher::UpdateRelease> &newer_release() {
    const auto now = std::chrono::steady_clock::now();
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

extern "C" void port_update_start(void) {
    const std::optional<launcher::UpdateRelease> newer = newer_release();
    if (!newer) {
        message = "No newer release is known.";
        return;
    }
    if (port_update_by_launcher()) {
        if (!launcher::update_request_write(data_file("update-request.json"), newer->tag)) {
            message = "The launcher could not be left the request to update.";
            port_log("[update] update-request.json could not be written for %s\n", newer->tag.c_str());
            return;
        }
        port_log("[update] the launcher installs %s once the game has quit\n", newer->tag.c_str());
        message = "Closing the game: the launcher updates to " + newer->tag + ".";
        quit_wanted = true;
        return;
    }
    port_log("[update] no launcher: the release's page %s\n", newer->page_url.c_str());
    if (port_report_no_open()) {
        message = "The release's page: " + newer->page_url + " (not opened here).";
        return;
    }
    if (!SDL_OpenURL(newer->page_url.c_str())) {
        message = "The release's page could not be opened: " + newer->page_url;
        port_log("[update] cannot open %s: %s\n", newer->page_url.c_str(), SDL_GetError());
        return;
    }
    message = "The release's page is open in your browser.";
}

extern "C" void port_update_skip(void) {
    const std::optional<launcher::UpdateRelease> newer = newer_release();
    if (!newer) {
        return;
    }
    launcher::update_check_skip(data_file("update.json"), newer->tag);
    port_log("[update] %s skipped: not announced again\n", newer->tag.c_str());
    message = newer->tag + " skipped. A later release is announced again.";
    port_update_reload();
}

extern "C" const char *port_update_message(void) {
    return message.c_str();
}

extern "C" int port_update_quit_wanted(void) {
    return quit_wanted ? 1 : 0;
}
