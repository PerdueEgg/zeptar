#ifndef ZEPTAR_LAUNCHER_UPDATE_REQUEST_H
#define ZEPTAR_LAUNCHER_UPDATE_REQUEST_H
// The game's request for an update (docs/LAUNCHER.md, "Updates"): the F1 menu's Update writes update-request.json
// ({"tag": "v0.2.0"}) in the data folder and quits; the launcher, which waited for the game, takes it and updates.
// Built into the game (port/report/update_notice.cpp) and the launcher alike, without SDL.
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace launcher {

// Whether `tag` reads as a release's tag (v1.2.3, 1.2.3-rc1): what may go into a URL.
[[nodiscard]] bool release_tag_is_plain(std::string_view tag);

// The request for the update to `tag`, as update_request_take reads it. False when `tag` is not
// plain or the file cannot be written.
[[nodiscard]] bool update_request_write(const std::filesystem::path &file, std::string_view tag);
// The tag of the update asked for, the file removed; nothing when there is none or it is not one.
[[nodiscard]] std::optional<std::string> update_request_take(const std::filesystem::path &file);

} // namespace launcher

#endif // ZEPTAR_LAUNCHER_UPDATE_REQUEST_H
