// The mods folder read (docs/MODS.md): which mods there are, what each says of itself (mod.json), which are on, and the
// order they are applied in. Files only: no game and no disc, and nothing is applied here (port/mods/mods.cpp does that).
#ifndef PORT_MODS_MOD_LIST_HPP
#define PORT_MODS_MOD_LIST_HPP

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "mod_settings.hpp"

namespace port::mods {

inline constexpr std::string_view kGame = "zeptar"; // mod.json's "game", which every mod for Zeptar says

// Why a mod is not used at this start
enum class Standing : std::uint8_t {
    used,
    off,         // the player's choice, or a mod with code not turned on yet
    other_game,  // its mod.json has another "game", or none
    unreadable,  // no mod.json, or not JSON
    needs_other, // a mod it needs is not used: `missing`
};

struct Mod {
    std::string id; // its folder's name
    std::filesystem::path folder;
    std::string name, version, author, description;
    std::vector<std::string> needs; // mods that must be used too, applied before it
    std::vector<std::string> after; // mods applied before it when they are used
    std::string script;             // the whole mod's (mod.json "script"), "" none
    std::map<std::string, std::string> plugins; // its native code by system: "linux-x64" -> "bin/linux-x64/hello.so"
    std::vector<Setting> settings;
    std::vector<Key> keys;
    std::vector<std::string> problems; // what its mod.json has that is not used, for the log
    bool has_scripts = false;       // it has .gd files
    bool has_story = false;         // it has a story.json, which the scripts' engine tells; no code of the mod's
    bool has_code = false;          // it has scripts or a plugin: off until the player turns it on
    Standing standing = Standing::unreadable;
    std::string missing;
};

// What the player chose of a mod: mods.json in the data folder
struct Choice {
    std::optional<bool> on;              // none: on, unless the mod has code
    std::map<std::string, int> settings; // those changed, by key; kept for one the mod has no more
};
using Choices = std::map<std::string, Choice>; // by mod
bool is_on(const Mod &mod, const Choices &choices);
Choices read_choices(const std::filesystem::path &file);
bool write_choices(const std::filesystem::path &file, const Choices &choices);

// Every mod in `folder`, in the order they are applied: by name, each after those it needs or comes after. Folders whose
// name starts with "." or "_" are passed over.
std::vector<Mod> read_mods(const std::filesystem::path &folder, const Choices &choices);

// Whether it names a place in the mod's own folder: no way out of it, nor another drive or root
bool is_path_within(std::string_view path);
// Where a mod may have a script: in its own folder, "scripts/maid.gd"
bool is_script_path(std::string_view path);

// The areas a mod adds by name: its folders areas/sunken_hall, in the order of their names
std::vector<std::filesystem::path> area_folders(const Mod &mod);

// A file a mod has for the disc: files/CHR1/M17.T/0005.bin is member 5 of \ST\CHR1\M17.T
struct MemberFile {
    std::string archive; // "CHR1/M17.T"
    int member;
    std::filesystem::path path;
};
// In order of archive and member. `problems` gets a line for each file that is not named so.
std::vector<MemberFile> member_files(const Mod &mod, std::vector<std::string> &problems);

// A file whole; nullopt when it is not a plain file, cannot be read or is over `most` bytes
std::optional<std::vector<std::uint8_t>> read_file(const std::filesystem::path &path, std::uintmax_t most);

} // namespace port::mods

#endif
