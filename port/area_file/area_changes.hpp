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
#include "new_area.hpp"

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
    std::string kind; // "items", "descriptions", "creatures", "areas", "magic", "magic_descriptions": as in the file, not checked
    int number;
    std::string text;
};
// A new kind that begins as a copy of another, for what of the two is not in their records
struct Copied {
    std::string list; // "creature_types", "item_types", "magic"
    int from, to;
};
// The number of a new item's model or picture, which its record has no room for
struct Picked {
    int item;
    bool is_icon;
    int number;
};
// The number of the weapon or shield an item is in the player's hand. The game goes by the item's "model"; an item whose
// model is changed keeps the one it had, unless "held_model" says otherwise.
struct Held {
    int item, model;
};
// The player's magic a ring lets them use
struct RingSpells {
    int item;
    unsigned spells;        // bit n: the disc's magic n
    std::vector<int> added; // the mods' beside them
};
// The colour a new magic's pictures get: "#40c0ff", not checked
struct Tinted {
    int magic;
    std::string colour;
};
// Whether a new magic has the glow of the disc's around what flies
struct Glowing {
    int magic;
    bool glows;
};
// A kind of creature the mods add, for an area that has one of it
struct NewType {
    std::string key;    // "my-mod/stone_maid"
    std::string record; // as JSON: "from_area" and a number in "copy_of", and what is changed
};
struct MadeType {
    std::string key;
    int number;     // here
    int area, from; // the disc's it is a copy of
    std::string script; // "" none
};
// A thing put where the area has none; `id`: what the file calls it, else "#3", the fourth of its list there
struct Placed {
    std::string list;
    int number;
    std::string id;
};
// The disc's own lists, which new records are copies from
struct Disc {
    const Area &here;
    std::function<std::optional<Area>(int area)> other; // another area; nullopt, or no function: there is none
    std::function<std::optional<Area>(std::string_view piece)> piece = {}; // the same of a map that is a mod's: only its blocks
};
// An area a warp can lead to, and where one comes into it, if it says
struct Entrance {
    int area;
    std::optional<NewArea::Start> start;
};
// What the mods' new kinds, and the areas there are, are called. Without functions there are none.
struct NewKinds {
    std::function<int(std::string_view list, std::string_view name)> number_of; // (a name may be a number, "320") -1: there is none
    std::function<int(int item)> like; // the disc's item that one is a copy of
    std::function<std::optional<NewType>(std::string_view name)> creature; // one that has no number in this area yet
    std::function<std::optional<Entrance>(std::string_view name)> area; // (a name may be a number, "17")
    std::function<int(int type)> object_kind; // the "kind" of a type of object, which is in the lists all areas share
};
// A block that is a part of another map, whose number is that map's still
struct Brought {
    int block;
    int area;          // the disc's; -1: the piece's
    std::string piece; // "pieces/hall", as in the file
    int part;
};
struct Changed {
    bool read = false;                 // false: it is not a file of changes
    std::vector<std::string> problems; // a line for each change that cannot be made and is left out
    std::vector<Behaviour> behaviours;
    std::vector<Borrowed> borrowed;
    std::vector<Held> held;
    std::vector<RingSpells> rings;
    unsigned events_off = 0; // PORT_AREA_...: the parts of the area's own code that are not to run
    std::vector<Copied> copied;
    std::vector<Tinted> tinted;
    std::vector<Glowing> glowing;
    std::vector<MadeType> made_types;
    std::vector<Placed> placed;
    std::vector<Brought> brought;
    std::vector<Picked> picked;
    std::vector<Text> texts; // "names": {"items": {"70": "MOON BLADE"}}
};

// Things whose block was there in `before` and is no more get another where they stand. Creatures with none under them are
// taken away: their numbers.
std::vector<int> settle(Area &area, const Area &before);

Changed apply_changes(Area &area, const Disc &disc, const NewKinds &kinds, std::string_view json);

// The kinds a file of changes makes: "new": {"item_types": {"moon_blade": {"copy_of": 3, ...}}}, in its order
struct NewKind {
    std::string key;     // "moon_blade"
    std::string copy_of; // a number or a name, "" none
    bool from_area;      // it says which area that number is of
    std::string record;  // all of it, as JSON
    std::string name = {}; // "name": what players read; "" none
};
std::vector<NewKind> new_kinds(std::string_view json, std::string_view list);
// The record of a copy of another new kind: `base` with all that `over` says, but what each is a copy of
std::string merged(std::string_view base, std::string_view over);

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
