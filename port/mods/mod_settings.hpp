// What a mod's mod.json lets the player set (docs/MODS.md "Settings and keys"): the settings on the Mods page and the keys on
// Key Bindings. Reading only: the player's values are in mods.json (mod_list.hpp) and settings.ini.
#ifndef PORT_MODS_MOD_SETTINGS_HPP
#define PORT_MODS_MOD_SETTINGS_HPP

#include <cstdint>
#include <string>
#include <vector>

struct cJSON;

namespace port::mods {

enum class SettingKind : std::uint8_t { toggle, choice, number };

struct Setting {
    std::string key, label, help;
    SettingKind kind = SettingKind::toggle;
    std::vector<std::string> choices; // a choice's words; its value is the place of one
    int least = 0, most = 1, step = 1;
    int otherwise = 0; // until the player sets it
};

struct Key {
    std::string key, label;
    std::string bound; // until the player binds it: "B" or "B, Pad y", as settings.ini writes them
};

// What the mod.json has under "settings" and "keys". One that cannot be used is left out, and `problems` gets a line.
std::vector<Setting> read_settings(const cJSON *mod_json, std::vector<std::string> &problems);
std::vector<Key> read_keys(const cJSON *mod_json, std::vector<std::string> &problems);

// The nearest value the setting can have
int allowed(const Setting &setting, std::int64_t value);

} // namespace port::mods

#endif
