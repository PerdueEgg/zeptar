// Telling the player about a newer release (update_offer.h)
#include "update_offer.h"

#include "curl_download.h"
#include "window.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <system_error>

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr const char *latest_url = "https://api.github.com/repos/verdite-project/zeptar/releases/latest";
constexpr std::uint64_t answer_most_bytes = std::uint64_t{1024} * 1024;

std::int64_t now_s() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace

UpdateCheckThread::UpdateCheckThread(fs::path state_file, std::string version) {
    const char *off = std::getenv("ZEPTAR_UPDATE_CHECK");
    if (version.empty() || state_file.empty() || (off != nullptr && std::string(off) == "0"))
        return;
    thread_ = std::thread([this, state_file = std::move(state_file), version = std::move(version)] {
        const char *test = std::getenv("ZEPTAR_UPDATE_LATEST_URL"); // (a test's answer: file:// allowed)
        const bool testing = test != nullptr && *test != 0;
        UpdateCheckRequest request;
        request.running_version = version;
        request.state_file = state_file;
        request.now_s = now_s();
        request.pace = testing ? UpdatePace::Now : UpdatePace::Hourly;
        request.fetch_latest = [&]() -> std::optional<std::string> {
            fs::path through = state_file;
            through += ".partial";
            const std::string why = curl_download(
                {testing ? test : latest_url, through, answer_most_bytes,
                 testing ? Protocols::https_and_file : Protocols::https_only},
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
        };
        if (std::optional<UpdateRelease> newer = update_check_run(request))
            std::fprintf(stderr, "[update] %s is out\n", newer->tag.c_str());
    });
}

UpdateCheckThread::~UpdateCheckThread() {
    stopping_ = true;
    if (thread_.joinable())
        thread_.join();
}

std::optional<UpdateRelease> known_newer_release(const fs::path &state_file, const std::string &version) {
    if (version.empty() || state_file.empty())
        return std::nullopt;
    UpdateCheckRequest request;
    request.running_version = version;
    request.state_file = state_file;
    request.now_s = now_s();
    request.pace = UpdatePace::Hourly;
    request.fetch_latest = [] { return std::optional<std::string>(); }; // (the kept answer only)
    return update_check_run(request);
}

OfferAnswer offer_update(const UpdateRelease &release, const fs::path &state_file, const std::string &version_text) {
    std::unique_ptr<Window> window = Window::open("Zeptar");
    if (!window)
        return OfferAnswer::later;
    while (window->begin_frame()) {
        window->show_page("update_offer.rml");
        window->set_text("heading-text", "Zeptar " + release.tag + " is out");
        window->set_text("version", version_text);
        if (window->take_action("update"))
            return OfferAnswer::update;
        if (window->take_action("skip")) {
            update_check_skip(state_file, release.tag);
            return OfferAnswer::skip;
        }
        if (window->take_action("later"))
            return OfferAnswer::later;
        window->end_frame();
    }
    return OfferAnswer::closed;
}

} // namespace launcher
