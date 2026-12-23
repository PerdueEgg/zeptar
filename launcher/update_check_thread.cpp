// The launcher's check for the latest release while the game runs (update_check_thread.h)
#include "update_check_thread.h"

#include "curl_download.h"
#include "update_request.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr const char *latest_url = "https://api.github.com/repos/verdite-project/zeptar/releases/latest";
constexpr std::uint64_t answer_most_bytes = std::uint64_t{1024} * 1024;
constexpr auto look_every = std::chrono::milliseconds(200); // for the game's request
constexpr auto network_rest = std::chrono::seconds(30);     // between two questions, however often the game asks

std::int64_t now_s() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

// a test's answer in place of GitHub's (file:// allowed), or nullptr
const char *test_url() {
    const char *test = std::getenv("ZEPTAR_UPDATE_LATEST_URL");
    return test != nullptr && *test != 0 ? test : nullptr;
}

} // namespace

UpdateCheckThread::UpdateCheckThread(fs::path state_file, std::string version)
    : state_file_(std::move(state_file)), version_(std::move(version)) {
    const char *off = std::getenv("ZEPTAR_UPDATE_CHECK");
    if (version_.empty() || state_file_.empty() || (off != nullptr && std::string(off) == "0"))
        return;
    // (before the game starts: a request an earlier run left is not this one's)
    (void)update_ask_take(state_file_.parent_path() / "update-check.json");
    thread_ = std::thread([this] { run(); });
}

UpdateCheckThread::~UpdateCheckThread() {
    stopping_ = true;
    if (thread_.joinable())
        thread_.join();
}

void UpdateCheckThread::run() {
    const fs::path folder = state_file_.parent_path();
    check(test_url() != nullptr ? UpdatePace::Now : UpdatePace::Hourly);
    std::optional<std::chrono::steady_clock::time_point> asked; // the last question a request made, and how it went
    bool ok = false;
    while (!stopping_) {
        if (const std::optional<std::string> id = update_ask_take(folder / "update-check.json")) {
            const auto now = std::chrono::steady_clock::now();
            if (!asked || now - *asked >= network_rest || test_url() != nullptr) {
                ok = check(UpdatePace::Now);
                asked = now;
            }
            if (stopping_)
                return;
            std::fprintf(stderr, "[update] the game asked for a check: %s\n", ok ? "ok" : "failed");
            if (!update_answer_write(folder / "update-checked.json", *id, ok))
                std::fprintf(stderr, "[update] update-checked.json could not be written\n");
        }
        std::this_thread::sleep_for(look_every);
    }
}

bool UpdateCheckThread::check(UpdatePace pace) {
    bool told = false;
    UpdateCheckRequest request;
    request.running_version = version_;
    request.state_file = state_file_;
    request.now_s = now_s();
    request.pace = pace;
    request.fetch_latest = [this, &told] {
        std::optional<std::string> answer = fetch();
        // (an answer that names no release, GitHub's "rate limit exceeded", is no answer)
        told = answer && update_release_from_json(*answer);
        return answer;
    };
    if (const std::optional<UpdateRelease> newer = update_check_run(request))
        std::fprintf(stderr, "[update] %s is out\n", newer->tag.c_str());
    return told;
}

std::optional<std::string> UpdateCheckThread::fetch() {
    const char *test = test_url();
    fs::path through = state_file_;
    through += ".partial";
    const std::string why = curl_download({test != nullptr ? test : latest_url, through, answer_most_bytes,
                                           test != nullptr ? Protocols::https_and_file : Protocols::https_only},
                                          [this](std::uint64_t) { return !stopping_.load(); });
    if (!why.empty()) {
        std::fprintf(stderr, "[update] the latest release could not be asked for: %s\n", why.c_str());
        return std::nullopt;
    }
    std::ifstream in(through, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    std::error_code error;
    fs::remove(through, error);
    return text;
}

} // namespace launcher
