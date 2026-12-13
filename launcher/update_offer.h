// Telling the player about a newer release (docs/LAUNCHER.md, "Updates"). In Verdite1 the game finds releases; in
// Zeptar the launcher does: it asks GitHub for the latest release on a thread of its own while the game runs (at most
// once an hour, the answer kept in update.json, update_check.h), and at a later start, before the game, shows
// "Zeptar vX is out" with Update, Skip this version and Later. The game's own notice (F1 > Updates,
// port/include/port/update_notice.h) reads the same update.json and writes update-request.json, which the launcher
// takes after the game.
// Only a release (a version) asks; a developer's build never does. Main thread, but for the check's own thread.
#pragma once

#include <atomic>
#include <filesystem>
#include <optional>
#include <string>
#include <thread>

#include "update_check.h"

namespace launcher {

// The check for the latest release, on a thread of its own; stopped (its download ended) when this goes
class UpdateCheckThread {
public:
    // Nothing starts for a developer's build (`version` "") or with ZEPTAR_UPDATE_CHECK=0
    UpdateCheckThread(std::filesystem::path state_file, std::string version);
    ~UpdateCheckThread();
    UpdateCheckThread(const UpdateCheckThread &) = delete;
    UpdateCheckThread &operator=(const UpdateCheckThread &) = delete;

private:
    std::atomic<bool> stopping_{false};
    std::thread thread_;
};

// The newer release update.json knows of and the player did not skip; no network
[[nodiscard]] std::optional<UpdateRelease> known_newer_release(const std::filesystem::path &state_file,
                                                               const std::string &version);

enum class OfferAnswer { update, skip, later, closed };

// "Zeptar vX is out" in a window of its own; the player's answer (Skip is written to update.json here)
[[nodiscard]] OfferAnswer offer_update(const UpdateRelease &release, const std::filesystem::path &state_file,
                                       const std::string &version_text);

} // namespace launcher
