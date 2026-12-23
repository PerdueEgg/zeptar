// The names mods give to what they add: "moon_blade" in the mod itself, "my-mod/moon_blade" everywhere. Any thread.
#ifndef PORT_MODS_KEYS_HPP
#define PORT_MODS_KEYS_HPP

#include <string>
#include <string_view>

namespace port::mods {

// Small letters, digits and _ after a letter, 48 at most: it is a folder's name and a part of a script's text
bool is_key(std::string_view key);
inline constexpr const char *kKeyRule = "a name is small letters, digits and _, and begins with a letter";

// With the mod's name before it, unless it has one
std::string full_key(std::string_view mod, std::string_view name);

} // namespace port::mods

#endif
