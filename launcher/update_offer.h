// Telling the player about a newer release (docs/LAUNCHER.md, "Updates"). In Verdite1 the game finds releases; in
// Zeptar the launcher does: it asks GitHub for the latest release while the game runs (update_check_thread.h; at most
// once an hour, or when the F1 menu asks, the answer kept in update.json, update_check.h), and at a later start,
// before the game, shows "Zeptar vX is out" with Update, Skip this version and Later. The game's own notice (F1 >
// General, port/include/port/update_notice.h) reads the same update.json and writes update-request.json, which the
// launcher takes after the game.
// Only a release (a version) asks; a developer's build never does. Main thread.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "update_check.h"

namespace launcher {

// The newer release update.json knows of and the player did not skip; no network
[[nodiscard]] std::optional<UpdateRelease> known_newer_release(const std::filesystem::path &state_file,
                                                               const std::string &version);

enum class OfferAnswer { update, skip, later, closed };

// "Zeptar vX is out" in a window of its own; the player's answer (Skip is written to update.json here)
[[nodiscard]] OfferAnswer offer_update(const UpdateRelease &release, const std::filesystem::path &state_file,
                                       const std::string &version_text);

} // namespace launcher
