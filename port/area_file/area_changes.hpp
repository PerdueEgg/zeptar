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

// Makes the changes; those that cannot be made are left out, with a line each in `problems`. false: not such a file.
// `disc`: the area with no mod's changes, which the new records are copies from.
bool apply_changes(Area &area, const Area &disc, std::string_view json, std::vector<std::string> &problems);

// Names for the editor, from the disc's own text; "" when there is none
struct Names {
    std::string title;
    std::function<std::string(int)> creature, item; // by CreatureType.kind, by item number
};
// Every list `area` has: its fields, its records (free places are null) and names
std::string export_json(const Area &area, int number, const Names &names);

} // namespace port::area

#endif
