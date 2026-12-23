// port/area_file: a made-up area read, moved about in and changed by JSON; damaged files and changes refused. With a disc
// (argv[1]) every area of it: each record found again where it was, and moved to where it stands without a byte changed.
#include <port/areas.h>

#include "../area_changes.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>
#include <cstdlib>
#include <string>

#include <port/disc.h>
#include <port/disc_files.h>
#include <port/host.h>

extern "C" void port_log(const char *, ...) {} // (the program's: port/platform/main.c)

using namespace port::area;
using Bytes = std::vector<std::uint8_t>;

namespace {

constexpr std::size_t kBlockListBytes = std::size_t{512} * 12;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

const List &list_of(const char *name) { return *find_list(name); }

void add_section(Bytes &to, std::size_t size, std::uint8_t fill) {
    for (int i = 0; i < 4; i++) {
        to.push_back(static_cast<std::uint8_t>(size >> (8 * i)));
    }
    to.insert(to.end(), size, fill);
}

Bytes made_tables() {
    Bytes out;
    for (const auto &[size, fill] : {std::pair{11264, 0}, {4800, 0xFF}, {7200, 0}, {8400, 0xFF}, {768, 0xFF}, {2048, 0xFF}}) {
        add_section(out, static_cast<std::size_t>(size), static_cast<std::uint8_t>(fill));
    }
    return out;
}

Bytes made_shared() {
    Bytes out;
    for (const int size : {7200, 4, 4, 170 * 24, 4, 4, 4, 314 * 44}) {
        add_section(out, static_cast<std::size_t>(size), 0);
    }
    return out;
}

// Blocks 1 (cell 64, 64, 64), 2 (east of it) and 3 (a floor over 1), a creature and an object in 1
Area made_area() {
    auto area = Area::open(Bytes(kBlockListBytes), made_tables(), made_shared());
    CHECK(area.has_value());
    if (!area) {
        std::exit(1);
    }
    const List &blocks = list_of("blocks");
    for (const auto &[index, at] : {std::pair{1, Position{64, 64, 64}}, {2, {65, 64, 64}}, {3, {64, 62, 64}}}) {
        CHECK(area->move(blocks, index, {at[0] * 4096, at[1] * 4096, at[2] * 4096}));
    }
    area->set(list_of("creatures"), 0, *find_field(list_of("creatures"), "spawn_chance"), 0, 100);
    CHECK(area->move(list_of("creatures"), 0, {64 * 4096 + 10, 64 * 4096, 64 * 4096 - 20}));
    area->set(list_of("objects"), 0, *find_field(list_of("objects"), "type"), 0, 38);
    CHECK(area->move(list_of("objects"), 0, {64 * 4096, 64 * 4096, 64 * 4096}));
    return *area;
}

long long value(const Area &area, const char *list, int index, const char *field, int element = 0) {
    return area.get(list_of(list), index, *find_field(list_of(list), field), element);
}

void moving() {
    Area area = made_area();
    CHECK(value(area, "creatures", 0, "block") == 1 && value(area, "creatures", 0, "offset") == 10);
    CHECK(area.position(list_of("creatures"), 0) == Position({64 * 4096 + 10, 64 * 4096, 64 * 4096 - 20}));
    // on the border it stays with its block; past it, the next one's; up a floor, that one's
    CHECK(area.block_at({64 * 4096 + 2048, 64 * 4096, 64 * 4096}, 1) == 1);
    CHECK(area.block_at({64 * 4096 + 2048, 64 * 4096, 64 * 4096}, 2) == 2);
    CHECK(area.block_at({64 * 4096 + 2100, 64 * 4096, 64 * 4096}, 1) == 2);
    CHECK(area.block_at({64 * 4096, 62 * 4096 - 5, 64 * 4096}, 1) == 3);
    CHECK(area.block_at({80 * 4096, 64 * 4096, 64 * 4096}, 1) == -1);
    CHECK(area.move(list_of("creatures"), 0, {65 * 4096 + 5, 64 * 4096 - 7, 64 * 4096}));
    CHECK(value(area, "creatures", 0, "block") == 2 && value(area, "creatures", 0, "offset", 1) == -7);
    CHECK(!area.move(list_of("creatures"), 0, {80 * 4096, 64 * 4096, 64 * 4096}));
    CHECK(value(area, "creatures", 0, "block") == 2);
    CHECK(area.move(list_of("objects"), 0, {80 * 4096 + 3, 64 * 4096, 64 * 4096})); // (an object may hang anywhere)
    CHECK(value(area, "objects", 0, "block") == 1 && value(area, "objects", 0, "cell") == 80);
    CHECK(!area.move(list_of("objects"), 0, {-1, 0, 0}));
}

void changing() {
    Area area = made_area();
    const Area disc = area;
    const auto apply = [&area, &disc](std::string_view json) { return apply_changes(area, {disc, {}}, {}, json); };
    Changed made = apply(R"({"format": 1,
        "changed": {"creatures": {"0": {"position": [266250, 262144, 262144], "facing": 1024, "drop_items": [1, 2, 65535]}},
                    "item_types": {"5": {"bonus_kind_0": 3, "bonus_amount_0": 9, "weight": 500}}},
        "added": {"objects": [{"copy_of": 0, "position": [262144, 262144, 262200], "behaviour": "a.gd"}]}})");
    CHECK(made.read && made.problems.empty());
    CHECK(made.behaviours.size() == 1 && made.behaviours[0].list == "objects" && made.behaviours[0].number == 240 &&
          made.behaviours[0].script == "a.gd"); // (the place the new one was given)
    CHECK(value(area, "creatures", 0, "block") == 2 && value(area, "creatures", 0, "drop_items", 1) == 2);
    CHECK(value(area, "item_types", 5, "bonus_kind_0") == 3 && value(area, "item_types", 5, "bonus_amount_0") == 9);
    CHECK(value(area, "objects", 240, "type") == 38 && value(area, "objects", 240, "offset", 2) == 56);
    CHECK(area.is_free(list_of("objects"), 1)); // (the disc's places are not given: its own scenes use them)

    made = apply(R"({"format": 1, "removed": {"objects": [0]}, "added": {"objects": [{"copy_of": 0}]}})");
    CHECK(made.read && made.problems.empty() && area.is_free(list_of("objects"), 0));
    CHECK(value(area, "objects", 241, "type") == 38); // (a copy of the one taken away)

    // each of these is left out and said, and the rest is still made
    made = apply(R"({"format": 1,
        "changed": {"creatures": {"99": {}, "0x": {}, "0": {"facing": 70000, "nothing": 1, "position": [1, 2], "type": 1.5,
                                  "drop_items": [1], "spawn_cost": 7}}, "nowhere": {}, "blocks": {"1": {"behaviour": "a.gd"}}},
        "removed": {"blocks": [512], "creatures": [64, "a"]},
        "added": {"creatures": [{"copy_of": 70}], "items": [{}], "blocks": [{"copy_of": 512}]}})");
    CHECK(made.read && made.problems.size() == 15 && made.behaviours.empty() && value(area, "creatures", 0, "spawn_cost") == 7);
    for (const char *wrong : {"", "[]", "{}", "{\"format\": 2}", "{\"format\": 1"}) {
        CHECK(!apply(wrong).read);
    }
    CHECK(apply(R"({"format": 1, "changed": 5, "removed": {"items": {"a": 1}}, "added": {"items": 7}})").read);

    // more than there is room for
    std::string many = R"({"format": 1, "added": {"creatures": [{"copy_of": 0})";
    for (int i = 0; i < 200; i++) {
        many += R"(,{"copy_of": 0})";
    }
    made = apply(many + "]}}");
    CHECK(made.problems.size() == 1 && made.placed.size() == 192 && made.placed[5].number == 69 && made.placed[5].id == "#5");
    CHECK(area.count(list_of("creatures")) == 256 && !area.is_free(list_of("creatures"), 255) && area.is_free(list_of("creatures"), 1));
    CHECK(value(area, "objects", 240, "type") == 38 && value(area, "objects", 241, "type") == 38); // (what comes after it is as it was)

    // Items go on after those that are dropped in play, whose places the list then has too, empty
    many = R"({"format": 1, "added": {"items": [{"item": 5, "position": [262144, 262144, 262144]})";
    for (int i = 0; i < 180; i++) {
        many += R"(,{"item": 6, "position": [262144, 262144, 262200]})";
    }
    made = apply(many + "]}}");
    CHECK(made.problems.size() == 1 && made.placed.size() == 176 && made.placed[0].number == 64 && made.placed[175].number == 239);
    CHECK(area.count(list_of("items")) == 240 && area.is_free(list_of("items"), 40) && value(area, "items", 239, "item") == 6);
    CHECK(value(area, "items", 239, "offset", 2) == 56 && value(area, "objects", 241, "type") == 38);
    CHECK(area.count(list_of("objects")) == 351); // (as many as the disc's bytes had room for)
}

// New kinds of item: they are made in the order they are written, and every place that holds an item's number takes a name
void new_items() {
    constexpr std::string_view kJson = R"({"format": 1,
        "new": {"item_types": {"moon_blade": {"copy_of": 3, "price": 7, "model": 130, "icon": 900, "name": "Moon Blade"},
                               "sun_blade": {"copy_of": "moon_blade", "weight": 9}}},
        "changed": {"creatures": {"0": {"drop_items": ["sun_blade", 5, 65535]}}},
        "names": {"descriptions": {"moon_blade": "Cold."}}})";
    const std::vector<NewKind> kinds = new_kinds(kJson, "item_types");
    CHECK(kinds.size() == 2 && kinds[0].key == "moon_blade" && kinds[0].copy_of == "3" && kinds[1].copy_of == "moon_blade");
    CHECK(new_kinds("[]", "item_types").empty() && new_kinds(R"({"format": 1, "new": {"item_types": 4}})", "item_types").empty());

    Area area = made_area();
    const Area disc = area;
    area.grow(list_of("item_types"), 322);
    CHECK(area.count(list_of("item_types")) == 322);
    const NewKinds named = {[](std::string_view list, std::string_view name) {
                                return list != "item_types" ? -1 : name == "moon_blade" || name == "320" ? 320 : name == "sun_blade" || name == "321" ? 321 : -1;
                            },
                            [](int item) { return item < 320 ? item : 3; }};
    const Changed made = apply_changes(area, {disc, {}}, named, kJson);
    CHECK(made.read && made.problems.empty());
    CHECK(value(area, "item_types", 320, "price") == 7 && value(area, "item_types", 321, "price") == 7);
    CHECK(value(area, "item_types", 321, "weight") == 9);
    CHECK(value(area, "item_types", 320, "model") == value(disc, "item_types", 3, "model")); // (too large for the record)
    CHECK(made.picked.size() == 2 && made.picked[0].item == 320);
    CHECK(value(area, "creatures", 0, "drop_items", 0) == 321 && value(area, "creatures", 0, "drop_items", 1) == 5);
    CHECK(made.texts.size() == 2);

    // a name nobody gave, and a number that is no item's
    const Changed wrong = apply_changes(area, {disc, {}}, named, R"({"format": 1, "changed": {"creatures": {
        "0": {"drop_items": ["none", 5, 65535]}}, "item_types": {"none": {"price": 1}, "322": {"price": 1}}}})");
    CHECK(wrong.problems.size() == 3 && value(area, "creatures", 0, "drop_items", 0) == 321);
}

// "leads_to" of an object that is a warp, to an area by name or by number
void leading() {
    Area area = made_area();
    const Area disc = area;
    int kind = 237;
    area.set(list_of("objects"), 0, *find_field(list_of("objects"), "type"), 0, 2);
    NewKinds named;
    named.object_kind = [&kind](int type) { return type == 2 ? kind : 0; };
    named.area = [](std::string_view name) -> std::optional<Entrance> {
        if (name == "a/hall") {
            return Entrance{251, NewArea::Start{{262155, 262144, 262127}, 3000}};
        }
        return name == "17" ? std::optional(Entrance{17, std::nullopt}) : std::nullopt;
    };
    const auto apply = [&](const std::string &to) {
        return apply_changes(area, {disc, {}}, named, R"({"format": 1, "changed": {"objects": {"0": {"leads_to": )" + to + "}}}}").problems.size();
    };
    const auto params_are = [&area](const std::array<long long, 8> &wanted) {
        for (int i = 0; i < 8; i++) {
            if (value(area, "objects", 0, "params", i) != wanted[static_cast<std::size_t>(i)]) {
                return false;
            }
        }
        return true;
    };
    CHECK(apply(R"({"area": "a/hall"})") == 0 && params_are({251, 0, 0, 0, 0, 0, 0, 3})); // (its start)
    CHECK(apply(R"({"area": 17, "position": [4096, 269439, 524287], "heading": -1024})") == 0);
    CHECK(params_are({17, 193, 1, 63, 0, 24, 31, 3})); // (a height is never rounded to under the floor)
    CHECK(apply(R"({"area": "a/hall", "position": [0, 0, 0], "heading": 511})") == 0 && params_are({251, 192, 192, 192, 0, 0, 0, 0}));
    for (const char *wrong : {R"({"area": 17})", R"({"area": "a/none"})", R"({})", "5", R"({"area": "a/hall", "position": [0, -1, 0]})",
                              R"({"area": "a/hall", "position": [0, 0]})", R"({"area": 17, "position": [524288, 0, 0]})"}) {
        CHECK(apply(wrong) == 1);
    }
    CHECK(params_are({251, 192, 192, 192, 0, 0, 0, 0}));
    kind = 239;
    CHECK(apply(R"({"area": "a/hall"})") == 0);
    kind = 14;
    CHECK(apply(R"({"area": "a/hall"})") == 1); // (no warp any more)
    CHECK(apply_changes(area, {disc, {}}, {}, R"({"format": 1, "changed": {"objects": {"0": {"leads_to": {"area": 17}}}}})").problems.size() == 1);
}

// The weapon in the hand stays the original's when the item is given another model, unless the mod says otherwise
void held(Area &area, const Area &disc) {
    const auto original = static_cast<int>(disc.get(*find_list("item_types"), 3, *find_field(*find_list("item_types"), "model")));
    Changed made = apply_changes(area, {disc, {}}, {}, R"({"format": 1, "changed": {"item_types": {
        "3": {"price": 9}, "70": {"copy_of": 3, "model": 35}, "71": {"copy_of": 3, "model": 35, "held_model": 12}}}})");
    CHECK(made.problems.empty() && made.held.size() == 2);
    for (const Held &one : made.held) {
        CHECK(one.model == (one.item == 71 ? 12 : original));
    }
    made = apply_changes(area, {disc, {}}, {}, R"({"format": 1, "changed": {"item_types": {
        "3": {"held_model": 64}, "4": {"held_model": -1}, "5": {"held_model": "a"}}}})");
    CHECK(made.problems.size() == 3 && made.held.empty());
}

void spells() {
    Area shared = made_area();
    const Area disc = shared;
    const Changed made = apply_changes(shared, {disc, {}}, {}, R"({"format": 1, "changed": {"item_types": {
        "196": {"spells": [0, 4, 18]}, "231": {"spells": []}, "3": {"spells": [1]}},
        "magic": {"4": {"mp_cost": 7, "element_damage": [1, 2, 3, 4, 5, 6], "behaviour": "ice.gd"}}}})");
    CHECK(made.rings.size() == 2 && made.rings[0].item == 196 && made.rings[0].spells == 0x11 && made.rings[1].spells == 0);
    CHECK(made.problems.size() == 2 && made.behaviours.size() == 1 && made.behaviours[0].list == "magic");
    const List &magic = *find_list("magic");
    CHECK(shared.get(magic, 4, *find_field(magic, "mp_cost")) == 7 && shared.get(magic, 4, *find_field(magic, "element_damage"), 5) == 6);
}

// A mod's own, past the disc's kinds of effect, and a ring that gives it beside the disc's
void new_magic() {
    Area shared = made_area();
    const Area disc = shared;
    const List &magic = *find_list("magic");
    const Field &cost = *find_field(magic, "mp_cost");
    CHECK(shared.set(magic, 1, cost, 0, 70));
    const Area first = shared;
    shared.grow(magic, 258);
    CHECK(shared.count(magic) == 258 && shared.get(magic, 1, cost) == 70 && shared.get(magic, 257, cost) == 0);
    CHECK(shared.count(*find_list("item_types")) == disc.count(*find_list("item_types")));
    NewKinds kinds;
    kinds.number_of = [](std::string_view list, std::string_view name) {
        return list != "magic" ? -1 : name == "frost" || name == "256" ? 256 : name == "rime" || name == "257" ? 257 : -1;
    };
    const Changed made = apply_changes(shared, {first, {}}, kinds, R"({"format": 1, "new": {"magic": {
        "frost": {"copy_of": 1, "name": "Frost", "tint": "#40c0ff", "glow": false, "behaviour": "frost.gd"},
        "rime": {"copy_of": "frost", "mp_cost": 5, "description": "Cold.", "model": 3}, "lost": {"copy_of": 1}}},
        "changed": {"item_types": {"196": {"spells": [0, "frost", 257, "frost"]}, "197": {"spells": ["none", 300]},
                                   "198": {"spells": [0, 1, 3, 4, 6, 7, 9, 10, 12, 13, 15, 16, "frost"]}}}})");
    CHECK(shared.get(magic, 256, cost) == 70 && shared.get(magic, 257, cost) == 5);
    CHECK(made.copied.size() == 2 && made.copied[1].list == "magic" && made.copied[1].from == 256 && made.copied[1].to == 257);
    CHECK(made.tinted.size() == 1 && made.tinted[0].magic == 256 && made.tinted[0].colour == "#40c0ff");
    CHECK(made.glowing.size() == 1 && made.glowing[0].magic == 256 && !made.glowing[0].glows);
    CHECK(made.texts.size() == 2 && made.texts[0].kind == "magic" && made.texts[1].kind == "magic_descriptions" && made.texts[1].number == 257);
    CHECK(made.behaviours.size() == 1 && made.behaviours[0].number == 256);
    CHECK(made.rings.size() == 3 && made.rings[0].spells == 1 && made.rings[0].added == std::vector<int>({256, 257}));
    CHECK(made.rings[1].spells == 0 && made.rings[1].added.empty() && made.rings[2].added.empty());
    CHECK(made.problems.size() == 4); // (a magic has no "model", two wrong spells, and one too many)
}

void switching_off() {
    Area area = made_area();
    const Area disc = area;
    const Changed made = apply_changes(area, {disc, {}}, {}, R"({"format": 1, "events_off": ["frame", "creatures", "nothing", 3]})");
    CHECK(made.events_off == (PORT_AREA_FRAME | PORT_AREA_CREATURES) && made.problems.size() == 2);
    CHECK(apply_changes(area, {disc, {}}, {}, R"({"format": 1, "events_off": true})").events_off == 0);
}

// Things that are a copy of none, as in an area with nothing in it
void beginning() {
    Area area = made_area();
    const Area disc = area;
    const Changed made = apply_changes(area, {disc, {}}, {}, R"({"format": 1,
        "changed": {"creatures": {"7": {"type": 3, "position": [262144, 262144, 262144]}, "8": {"facing": 5}},
                    "items": {"2": {"item": 70, "position": [262144, 262144, 262144]}}},
        "added": {"objects": [{"type": 5, "position": [266240, 262144, 262144]}], "creatures": [{"type": 3}]}})");
    CHECK(made.read && made.problems.size() == 1); // (the last: it stands nowhere)
    CHECK(value(area, "creatures", 7, "spawn_chance") == 100 && value(area, "creatures", 7, "spawn_cost") == 0);
    CHECK(value(area, "creatures", 7, "block") == 1 && value(area, "creatures", 7, "drop_items", 2) == 0xFFFF);
    CHECK(area.is_free(list_of("creatures"), 8));
    CHECK(value(area, "items", 2, "item") == 70 && value(area, "items", 2, "rotation", 1) == 0);
    CHECK(value(area, "objects", 240, "type") == 5 && value(area, "objects", 240, "params", 7) == 0 && value(area, "objects", 240, "block") == 2);
}

void copying() {
    Area area = made_area();
    const Area disc = area;
    Area elsewhere = made_area();
    elsewhere.set(list_of("creature_types"), 4, *find_field(list_of("creature_types"), "max_hp"), 0, 321);
    const auto other = [&elsewhere](int number) { return number == 2 ? std::optional(elsewhere) : std::nullopt; };
    area.set(list_of("item_types"), 3, *find_field(list_of("item_types"), "weight"), 0, 44); // (another mod's: not copied)
    Changed made = apply_changes(area, {disc, other}, {}, R"({"format": 1,
        "changed": {"item_types": {"70": {"copy_of": 3, "price": 9}}, "creature_types": {"7": {"from_area": 2, "copy_of": 4, "kind": 5}}},
        "names": {"items": {"70": "Moon Blade"}, "creatures": {"5": "Imp"}}})");
    CHECK(made.read && made.problems.empty());
    CHECK(value(area, "item_types", 70, "price") == 9 && value(area, "item_types", 70, "weight") == 0);
    CHECK(value(area, "creature_types", 7, "max_hp") == 321 && value(area, "creature_types", 7, "kind") == 5);
    CHECK(made.borrowed.size() == 1 && made.borrowed[0].type == 7 && made.borrowed[0].area == 2 && made.borrowed[0].from == 4);
    CHECK(made.texts.size() == 2 && made.texts[0].kind == "items" && made.texts[0].number == 70 && made.texts[0].text == "Moon Blade");

    // a kind of this area's: its files are wanted too
    made = apply_changes(area, {disc, other}, {}, R"({"format": 1, "changed": {"creature_types": {"8": {"copy_of": 4}}}})");
    CHECK(made.problems.empty() && made.borrowed.size() == 1 && made.borrowed[0].area == -1 && made.borrowed[0].from == 4);

    made = apply_changes(area, {disc, other}, {}, R"({"format": 1,
        "changed": {"creatures": {"0": {"copy_of": 0}}, "item_types": {"1": {"copy_of": 314}, "2": {"copy_of": 1, "from_area": 2}},
                    "creature_types": {"1": {"copy_of": 1, "from_area": 3}, "2": {"copy_of": 1, "from_area": -1}}},
        "names": {"items": {"x": "a", "4": 5}}})");
    CHECK(made.problems.size() == 7 && made.borrowed.empty() && made.texts.empty());
    CHECK(apply_changes(area, {disc, {}}, {}, R"({"format": 1, "names": 5})").read);
    held(area, disc);
}

// Kinds' records with scripts: 4 bytes to a section's size, 16 records of 192, then the scripts
std::uint32_t script_start(const Area &area, std::size_t kind, std::size_t which) {
    const Bytes &file = area.bytes(File::tables);
    const std::size_t added = kind < 16 ? 0 : 8192 + 4; // (the mods' kinds come after the disc's and their scripts)
    const std::size_t at = 4 + added + kind * 192 + 0x60 + which * 4;
    return file[at] | file[at + 1] << 8 | file[at + 2] << 16 | static_cast<std::uint32_t>(file[at + 3]) << 24;
}

// Every kind has scripts at `starts`, and script `start` is filled with start / 4
Area with_scripts(const std::vector<std::uint32_t> &starts) {
    Bytes tables = made_tables();
    for (std::size_t kind = 0; kind < 16; kind++) {
        for (std::size_t which = 0; which < 24; which++) {
            const std::uint32_t start = which < starts.size() ? starts[which] : 0xFFFFFFFF;
            for (std::size_t i = 0; i < 4; i++) {
                tables[4 + kind * 192 + 0x60 + which * 4 + i] = static_cast<std::uint8_t>(start >> (8 * i));
            }
        }
    }
    for (std::size_t i = 0; i < 8192; i++) {
        const auto script = std::ranges::upper_bound(starts, i);
        tables[4 + std::size_t{16} * 192 + i] = script == starts.begin() ? 0 : static_cast<std::uint8_t>(*(script - 1) / 4);
    }
    auto area = Area::open(Bytes(kBlockListBytes), tables, made_shared());
    if (!area) {
        std::printf("FAIL: the made-up area cannot be read\n");
        std::exit(1);
    }
    return std::move(*area);
}

void scripts() {
    const Area theirs = with_scripts({0, 20, 100});
    Area ours = with_scripts({0, 40});
    CHECK(ours.copy_creature_type(theirs, 3, 7));
    // ours end at 40 + 48; theirs are 20, 48 and 48 long
    CHECK(script_start(ours, 7, 0) == 88 && script_start(ours, 7, 1) == 108 && script_start(ours, 7, 2) == 156);
    CHECK(script_start(ours, 7, 3) == 0xFFFFFFFF && script_start(ours, 6, 1) == 40);
    const std::span<const std::uint8_t> block = std::span(ours.bytes(File::tables)).subspan(4 + 16 * 192, 8192);
    CHECK(block[40] == 10 && block[87] == 10 && block[88] == 0 && block[108] == 5 && block[155] == 5 && block[156] == 25 && block[203] == 25);
    Area full = with_scripts({0, 8100});
    const Bytes before = full.bytes(File::tables);
    CHECK(full.copy_creature_type(theirs, 3, 7)); // (they go after the disc's, and all that was there is as it was)
    CHECK(script_start(full, 7, 0) == 8192 && script_start(full, 7, 2) == 8192 + 68 && script_start(full, 6, 1) == 8100);
    CHECK(full.bytes(File::tables).size() == before.size() + 4 + 116 && full.bytes(File::tables).back() == before.back());
    CHECK(full.count(list_of("creature_types")) == 16);
    Area wild = with_scripts({8190}); // (a script cut off by the block's end)
    CHECK(wild.copy_creature_type(theirs, 0, 1) && ours.copy_creature_type(wild, 0, 2));
}

// More kinds than the disc's, each by name and only in an area that has one of it
void more_kinds() {
    const List &types = list_of("creature_types");
    std::vector<std::uint32_t> starts;
    for (std::uint32_t i = 0; i < 24; i++) {
        starts.push_back(i * 340);
    }
    Area source = with_scripts(starts);
    source.set(types, 3, *find_field(types, "max_hp"), 0, 321);
    Area area = made_area();
    const Area disc = area;
    const auto other = [&source](int number) { return number == 2 ? std::optional(source) : std::nullopt; };
    int maid = -1; // (its number, once the area has it)
    const NewKinds named = {[&maid](std::string_view list, std::string_view name) { return list == "creature_types" && name == "maid" ? maid : -1; },
                            {},
                            [](std::string_view name) {
                                return name != "maid" ? std::nullopt
                                                      : std::optional(NewType{"a/maid", R"({"copy_of": 3, "from_area": 2, "kind": 9, "behaviour": "m.gd"})"});
                            }};
    constexpr std::string_view kTwo = R"({"format": 1, "added": {"creatures": [{"copy_of": 0, "type": "maid", "id": "first"},
        {"copy_of": 0, "type": "maid"}, {"copy_of": 0, "type": "nobody"}]}})";
    Changed made = apply_changes(area, {disc, other}, named, kTwo);
    CHECK(made.problems.size() == 1 && made.behaviours.empty() && made.made_types.size() == 1);
    CHECK(made.made_types[0].key == "a/maid" && made.made_types[0].number == 16 && made.made_types[0].area == 2 &&
          made.made_types[0].from == 3 && made.made_types[0].script == "m.gd");
    CHECK(area.count(types) == 17 && value(area, "creature_types", 16, "max_hp") == 321 && value(area, "creature_types", 16, "kind") == 9);
    CHECK(value(area, "creatures", 64, "type") == 16 && value(area, "creatures", 65, "type") == 16);
    CHECK(made.placed.size() == 3 && made.placed[0].id == "first" && made.placed[1].number == 65);
    maid = 16; // (another mod's file: it is there)
    made = apply_changes(area, {disc, other}, named, R"({"format": 1, "changed": {"creatures": {"0": {"type": "maid"}}}})");
    CHECK(made.problems.empty() && made.made_types.empty() && value(area, "creatures", 0, "type") == 16);

    // Until there is no room; what they can do goes on after the disc's 8192 bytes, and stays theirs
    int added = 1;
    while (area.add_creature_type(source, 3) >= 0) {
        added++;
    }
    CHECK(added == 48 && area.count(types) == 64);
    for (const int kind : {16, 40, 63}) {
        CHECK(value(area, "creature_types", kind, "max_hp") == 321);
    }
    const std::uint32_t last = script_start(area, 63, 23);
    const std::span<const std::uint8_t> tables = area.bytes(File::tables);
    const std::size_t added_scripts = 4 + 11264 + 4 + 48 * 192;
    CHECK(last > 8192 && tables[added_scripts + last - 8192] == static_cast<std::uint8_t>(23 * 340 / 4));
    CHECK(value(area, "creatures", 64, "type") == 16 && value(area, "objects", 0, "type") == 38);
    CHECK(new_kinds(R"({"new": {"creature_types": {"a": {"copy_of": 1, "from_area": 0}}}})", "creature_types")[0].from_area);
}

void damaged() {
    const Bytes tables = made_tables(), shared = made_shared();
    CHECK(Area::open({}, {}, shared).has_value());
    CHECK(!Area::open(Bytes(100), tables, shared) && !Area::open(Bytes(kBlockListBytes), {}, shared) && !Area::open({}, {}, Bytes(3)));
    for (std::size_t size = 1; size < 11264 + 4800 + 7200 + 8400 + 768; size += 97) {
        CHECK(!Area::open(Bytes(kBlockListBytes), Bytes(tables.begin(), tables.begin() + static_cast<std::ptrdiff_t>(size)), shared));
    }
    Bytes wrong = tables;
    wrong[3] = 0xFF; // a section longer than the file
    CHECK(!Area::open(Bytes(kBlockListBytes), wrong, shared));
    CHECK(export_json(made_area(), 17, {}).find("\"position\":[262154,262144,262124]") != std::string::npos);
}

Bytes member(File file, int area) {
    std::size_t size = 0;
    unsigned char *bytes = port_disc_read_member("COM/FDAT.T", member_of(file, area), &size);
    Bytes out(bytes, bytes + size);
    std::free(bytes);
    return out;
}

void disc(const char *path) {
    CHECK(port_disc_open(path) == 0);
    int areas = 0, placed = 0;
    for (int number = 0; number < kAreas; number++) {
        Bytes tables = member(File::tables, number);
        if (tables.empty()) {
            continue;
        }
        auto area = Area::open(member(File::blocks, number), std::move(tables), member(File::shared, 0));
        CHECK(area.has_value());
        if (!area) {
            continue;
        }
        areas++;
        for (const List &list : lists()) {
            for (int i = 0; i < list.count && list.placing != Placing::none; i++) {
                const auto at = area->is_free(list, i) ? std::nullopt : area->position(list, i);
                if (!at) {
                    continue;
                }
                placed++;
                CHECK(area->move(list, i, *at) || list.placing == Placing::home);
                CHECK(area->position(list, i) == at);
            }
        }
    }
    std::printf("%d areas, %d things\n", areas, placed);
    CHECK(areas == 36 && placed > 2000);
}

} // namespace

int main(int argc, char **argv) {
    moving();
    changing();
    new_items();
    leading();
    beginning();
    spells();
    new_magic();
    switching_off();
    copying();
    scripts();
    more_kinds();
    damaged();
    if (argc > 1) {
        disc(argv[1]);
    }
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
