// A mod's changes to an area or to the shared lists (maps/017.json, shared.json: docs/MODS.md), and the lists as JSON for
// the editor. Any thread.
#ifndef PORT_AREA_CHANGES_HPP
#define PORT_AREA_CHANGES_HPP

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "area_file.hpp"

namespace port::area {

// A record given a script of the mod's ("behaviour": "scripts/maid.gd")
struct Behaviour {
    std::string list; // "creatures", "objects", "creature_types", "item_types"
    int number;       // its place in the list
    std::string script;
};
struct Changed {
    bool read = false;                 // false: it is not a file of changes
    std::vector<std::string> problems; // a line for each change that cannot be made and is left out
    std::vector<Behaviour> behaviours;
};

// Makes the changes. `disc`: the area with no mod's changes, which the new records are copies from.
Changed apply_changes(Area &area, const Area &disc, std::string_view json);

// Names for the editor, from the disc's own text; "" when there is none
struct Names {
    std::string title;
    std::function<std::string(int)> creature, item; // by CreatureType.kind, by item number
};
// Every list `area` has: its fields, its records (free places are null) and names
std::string export_json(const Area &area, int number, const Names &names);

} // namespace port::area

#endif
