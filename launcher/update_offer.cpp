// Telling the player about a newer release (update_offer.h)
#include "update_offer.h"

#include "window.h"

#include <chrono>
#include <memory>

namespace launcher {
namespace {

namespace fs = std::filesystem;

std::int64_t now_s() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace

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
