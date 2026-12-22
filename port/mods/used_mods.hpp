// The mods this start uses and what they give scripts to, for port/scripts. After port_mods_open; the same for the whole
// run. Any thread.
#ifndef PORT_MODS_USED_MODS_HPP
#define PORT_MODS_USED_MODS_HPP

#include <string>
#include <vector>

#include "mod_list.hpp"

namespace port::mods {

// In the order they were applied
std::vector<Mod> used_mods();

// A record of an area's lists or the shared ones, given a script (its "behaviour"). When several mods give the same one a
// script, the last is used.
struct ScriptedRecord {
    std::string mod;
    std::string list;   // "creatures", "objects", "creature_types"; "item_types"
    int area;           // -1: a shared list's
    int number;         // its place in the list
    std::string script; // in the mod's folder: "scripts/maid.gd"
};
const std::vector<ScriptedRecord> &scripted_records();

} // namespace port::mods

#endif
