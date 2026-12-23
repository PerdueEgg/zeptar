// The kinds of creature the mods add in shared.json, by name. One is a copy of a kind of some area, or of another new one,
// with changes; an area that has such a creature gives it a number (port/area_file/area_changes.hpp makes it there).
// Filled at start, on the main thread.
#ifndef PORT_MODS_NEW_CREATURES_HPP
#define PORT_MODS_NEW_CREATURES_HPP

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "../area_file/area_changes.hpp"

namespace port::mods {

struct NewCreature {
    std::string key;    // "my-mod/stone_maid"
    std::string name;   // what players read, "" that of what it is a copy of
    std::string record; // what shared.json says of it, as JSON, over what it is a copy of
    // creatures/stone_maid/ of the mod, then those of the new kinds it is a copy of: each file is the first one's that has it
    std::vector<std::filesystem::path> folders;
};

class NewCreatures {
public:
    // What is wrong, "" nothing
    std::string add(const std::string &mod, const port::area::NewKind &kind, const std::filesystem::path &mod_folder);
    // "stone_maid" of `mod` itself, "other-mod/stone_maid"; nullptr: there is none
    const NewCreature *find(std::string_view mod, std::string_view name) const;
    const std::vector<NewCreature> &all() const { return all_; }

private:
    std::vector<NewCreature> all_;
};

} // namespace port::mods

#endif
