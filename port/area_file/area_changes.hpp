// A mod's changes to an area or to the shared lists (maps/017.json, shared.json: docs/MODS.md), and the lists as JSON for
// the editor. Any thread.
#ifndef PORT_AREA_CHANGES_HPP
#define PORT_AREA_CHANGES_HPP

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "area_file.hpp"

namespace port::area {

// A record given a script of the mod's ("behaviour": "scripts/maid.gd")
struct Behaviour {
    std::string list; // "creatures", "objects", "creature_types", "item_types", "magic"
    int number;       // its place in the list
    std::string script;
};
// A kind of creature that is a copy of another: its model, textures and sounds have to be put in this area's archive
struct Borrowed {
    int type;       // its number here
    int area, from; // where it is on the disc; area -1: this one
};
struct Text {
    std::string kind; // "items", "descriptions", "creatures", "areas", "magic": as in the file, not checked
    int number;
    std::string text;
};
// The number of the weapon or shield an item is in the player's hand. The game goes by the item's "model"; an item whose
// model is changed keeps the one it had, unless "held_model" says otherwise.
struct Held {
    int item, model;
};
// The player's magic a ring lets them use
struct RingSpells {
    int item;
    unsigned spells; // bit n: magic n
};
// The disc's own lists, which new records are copies from
struct Disc {
    const Area &here;
    std::function<std::optional<Area>(int area)> other; // another area; nullopt, or no function: there is none
};
struct Changed {
    bool read = false;                 // false: it is not a file of changes
    std::vector<std::string> problems; // a line for each change that cannot be made and is left out
    std::vector<Behaviour> behaviours;
    std::vector<Borrowed> borrowed;
    std::vector<Held> held;
    std::vector<RingSpells> rings;
    unsigned events_off = 0; // PORT_AREA_...: the parts of the area's own code that are not to run
    std::vector<Text> texts; // "names": {"items": {"70": "MOON BLADE"}}
};

Changed apply_changes(Area &area, const Disc &disc, std::string_view json);

// Names for the editor, from the disc's own text; "" when there is none
struct Names {
    std::string title;
    std::function<std::string(int)> creature, item, magic; // by CreatureType.kind, by the lists' numbers
    std::function<int(int)> ring_spells; // an item's, as RingSpells has them; -1: it is no ring
};
// Every list `area` has: its fields, its records (free places are null) and names
std::string export_json(const Area &area, int number, const Names &names);

} // namespace port::area

#endif
