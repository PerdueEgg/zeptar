// The update notice's logic (port/report/update_notice.cpp) on made-up update.json files: newer, the same, older, skipped,
// none, a developer's build, Update with and without the launcher. No network, no browser.
//
//   st_report_test FOLDER   (a scratch folder of its own: the data folder of the update checks)
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "update_request.h"

extern "C" {
#include <port/update_notice.h>

void port_log(const char *format, ...) {
    (void)format;
}
int port_report_no_open(void) {
    return 1; // (never a browser in a test)
}
}

namespace fs = std::filesystem;

namespace {

int failed, checked;

void check(const char *what, bool ok) {
    checked++;
    if (!ok)
        failed++;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

void set_env(const char *name, const std::string &value) {
#ifdef _WIN32
    _putenv_s(name, value.empty() ? "" : value.c_str());
#else
    if (value.empty())
        unsetenv(name);
    else
        setenv(name, value.c_str(), 1);
#endif
}

// ---- The update notice ------------------------------------------------------------------------------------------

void write_cache(const fs::path &data, const std::string &tag, const std::string &url, const std::string &skipped) {
    std::ofstream(data / "update.json", std::ios::binary)
        << "{\"checked_s\": 1795000000, \"tag\": \"" << tag << "\", \"url\": \"" << url << "\", \"skipped\": \""
        << skipped << "\"}\n";
}

std::string newer_now() {
    port_update_reload();
    return port_update_newer();
}

void updates(const fs::path &root) {
    const fs::path data = root / "update_data";
    std::error_code error;
    fs::remove_all(data, error);
    fs::create_directories(data);
    set_env("ST_DATA_DIR", data.string());
    set_env("ZEPTAR_LAUNCHER", "");
    const std::string page = "https://github.com/verdite-project/zeptar/releases/tag/v0.2.0";

    set_env("ZEPTAR_UPDATE_TEST_VERSION", "");
    write_cache(data, "v0.2.0", page, "");
    check("a developer's build is told of nothing", port_update_version()[0] == 0 && newer_now().empty());

    set_env("ZEPTAR_UPDATE_TEST_VERSION", "0.1.0");
    check("the test's version", std::string(port_update_version()) == "0.1.0");
    fs::remove(data / "update.json", error);
    check("no update.json: no notice", newer_now().empty());
    write_cache(data, "v0.2.0", page, "");
    check("a newer release: v0.2.0", newer_now() == "v0.2.0");
    write_cache(data, "v0.1.0", page, "");
    check("the same version: no notice", newer_now().empty());
    write_cache(data, "v0.0.9", page, "");
    check("an older one: no notice", newer_now().empty());
    write_cache(data, "v0.2.0", "http://example.com/v0.2.0", "");
    check("a page that is not https: no notice", newer_now().empty());
    write_cache(data, "v0.2.0", page, "v0.2.0");
    check("skipped: no notice", newer_now().empty());
    write_cache(data, "v0.3.0", page, "v0.2.0");
    check("a later one than the skipped one is announced", newer_now() == "v0.3.0");
    std::ofstream(data / "update.json", std::ios::binary) << "not json";
    check("a broken update.json: no notice", newer_now().empty());

    write_cache(data, "v0.2.0", page, "");
    newer_now();
    port_update_skip();
    check("Skip This Version: no notice after", newer_now().empty() && port_update_newer()[0] == 0);
    std::ifstream skipped(data / "update.json");
    const std::string kept((std::istreambuf_iterator<char>(skipped)), std::istreambuf_iterator<char>());
    check("Skip is kept in update.json, as the launcher keeps it", kept.find("\"skipped\":\t\"v0.2.0\"") !=
                                                                         std::string::npos ||
                                                                     kept.find("\"skipped\": \"v0.2.0\"") !=
                                                                         std::string::npos);

    // Update without the launcher: the release's page (not opened in a test), no request, the game goes on
    write_cache(data, "v0.2.0", page, "");
    newer_now();
    check("not started by the launcher", port_update_by_launcher() == 0);
    port_update_start();
    check("Update without the launcher names the page and asks no update",
          std::string(port_update_message()).find(page) != std::string::npos &&
              !fs::exists(data / "update-request.json") && port_update_quit_wanted() == 0);

    // Update under the launcher: the request the launcher takes, then the game quits
    set_env("ZEPTAR_LAUNCHER", "1");
    check("started by the launcher", port_update_by_launcher() == 1);
    port_update_start();
    check("Update under the launcher asks the game to quit", port_update_quit_wanted() == 1);
    const std::optional<std::string> taken = launcher::update_request_take(data / "update-request.json");
    check("the launcher reads the request: v0.2.0", taken && *taken == "v0.2.0");
    set_env("ZEPTAR_LAUNCHER", "");
    set_env("ZEPTAR_UPDATE_TEST_VERSION", "");
    set_env("ST_DATA_DIR", "");
}

} // namespace

int main(int argc, char **argv) {
    const fs::path root = argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path() / "zeptar-update-test";
    std::error_code error;
    fs::create_directories(root, error);
    set_env("ZEPTAR_REPORT_NO_OPEN", "1");
    updates(root);
    std::printf("%d of %d checks failed\n", failed, checked);
    return failed == 0 ? 0 : 1;
}
