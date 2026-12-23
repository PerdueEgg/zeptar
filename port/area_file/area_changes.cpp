#include "area_changes.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <memory>
#include <optional>
#include <utility>

#include <port/areas.h>
#include <port/magic.h>
#include <port/names.h>

#include "cJSON.h"

namespace port::area {

namespace {

struct JsonGone {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};
using Json = std::unique_ptr<cJSON, JsonGone>;

const cJSON *member(const cJSON *object, const char *name) { return cJSON_GetObjectItemCaseSensitive(object, name); }

// A whole number; nullopt for anything else
std::optional<long long> whole(const cJSON *value) {
    constexpr double kMost = 1e10;
    if (!cJSON_IsNumber(value) || !(std::fabs(value->valuedouble) < kMost) || std::trunc(value->valuedouble) != value->valuedouble) {
        return std::nullopt;
    }
    return static_cast<long long>(value->valuedouble);
}

// `value`'s number `element`: the value itself for a field of one
const cJSON *element_of(const cJSON *value, int element, int count) {
    return count == 1 && !cJSON_IsArray(value) ? value : cJSON_GetArrayItem(value, element);
}

class Changes {
public:
    Changes(Area &area, const Disc &disc, const NewKinds &kinds, Changed &out) : area_(area), disc_(disc), kinds_(kinds), out_(out) {}

    void change(const List &list, const cJSON *records) {
        const cJSON *record = nullptr;
        cJSON_ArrayForEach(record, records) {
            const std::string_view name = record->string != nullptr ? record->string : "";
            const int index = number_named(list.name, name);
            if (index < 0 || index >= area_.count(list)) {
                say(list, -1, "there is no " + std::string(name));
                continue;
            }
            if (member(record, "copy_of") != nullptr) {
                start_from(list, index, record);
            } else if (is_whole(list, record) && area_.is_free(list, index)) {
                area_.begin(list, index);
            }
            fill(list, index, record);
            if (list.name == std::string_view("item_types")) {
                hold(list, index, record);
                teach(list, index, member(record, "spells"));
            }
        }
    }

    // Kinds of the mod's own. Those that could not be given a number were said to be left out by whoever gives them.
    void make(const List &list, const cJSON *records) {
        const cJSON *record = nullptr;
        cJSON_ArrayForEach(record, records) {
            const std::string_view name = record->string != nullptr ? record->string : "";
            const int index = number_named(list.name, name);
            if (index < list.count || index >= area_.count(list)) {
                continue;
            }
            start_from(list, index, record);
            fill(list, index, record);
            if (list.name == std::string_view("item_types")) {
                hold(list, index, record);
                teach(list, index, member(record, "spells"));
            }
            const bool is_magic = list.name == std::string_view("magic");
            if (const cJSON *colour = member(record, "tint"); is_magic && cJSON_IsString(colour)) {
                out_.tinted.push_back({index, colour->valuestring});
            }
            if (const cJSON *glow = member(record, "glow"); is_magic && cJSON_IsBool(glow)) {
                out_.glowing.push_back({index, cJSON_IsTrue(glow) != 0});
            }
            for (const auto &[field, kind] : {std::pair("name", is_magic ? "magic" : "items"),
                                              std::pair("description", is_magic ? "magic_descriptions" : "descriptions")}) {
                if (const cJSON *text = member(record, field); cJSON_IsString(text)) {
                    out_.texts.push_back({kind, index, text->valuestring});
                }
            }
        }
    }

    void remove(const List &list, const cJSON *numbers) {
        const cJSON *number = nullptr;
        cJSON_ArrayForEach(number, numbers) {
            const auto index = whole(number);
            if (!index || *index < 0 || *index >= list.count || list.placing == Placing::none) {
                say(list, -1, "one that cannot be removed");
                continue;
            }
            area_.remove(list, static_cast<int>(*index));
        }
    }

    void add(const List &list, const cJSON *records) {
        const cJSON *record = nullptr;
        int place = 0;
        cJSON_ArrayForEach(record, records) {
            const std::string other_name = "#" + std::to_string(place++);
            if (list.placing == Placing::block && member(record, "from_area") != nullptr) {
                bring_block(list, record);
                continue;
            }
            const auto from = whole(member(record, "copy_of")).value_or(-1);
            const bool can_copy = from >= 0 && from < list.count && !disc_.here.is_free(list, static_cast<int>(from));
            const bool is_plain = member(record, "copy_of") == nullptr && is_whole(list, record);
            if (!can_copy && !is_plain) {
                say(list, -1, "a new one is a copy of none");
                continue;
            }
            const int index = free_place(list);
            if (index < 0) {
                say(list, -1, "there is no room for another");
                return;
            }
            if (can_copy) {
                area_.copy(list, disc_.here, static_cast<int>(from), index);
            } else {
                area_.begin(list, index);
            }
            fill(list, index, record);
            const cJSON *id = member(record, "id");
            out_.placed.push_back({list.name, index, cJSON_IsString(id) ? id->valuestring : other_name});
        }
    }

    // Maps of the mod's own: all their blocks, moved so that their middle is at "position"
    void add_pieces(const List &blocks, const cJSON *pieces) {
        constexpr int kMiddle = 64 * kUnitsPerCell; // (where a map's own file has its origin)
        const Field &part = *find_field(blocks, "part");
        const cJSON *given = nullptr;
        cJSON_ArrayForEach(given, pieces) {
            const cJSON *files = member(given, "files");
            const std::string name = cJSON_IsString(files) ? files->valuestring : "";
            const auto at = position_in(member(given, "position"));
            const auto piece = at && disc_.piece ? disc_.piece(name) : std::nullopt;
            if (!piece) {
                out_.problems.push_back("pieces: \"" + name + "\" is left out: " + (at ? "it has no map that can be read" : "it has no position"));
                continue;
            }
            for (int block = 0; block < blocks.count; block++) {
                if (piece->is_free(blocks, block)) {
                    continue;
                }
                const int index = free_place(blocks);
                if (index < 0) {
                    out_.problems.push_back("pieces: \"" + name + "\" is not all there: the area has no room for more blocks");
                    break;
                }
                area_.copy(blocks, *piece, block, index);
                const Position from = piece->position(blocks, block).value_or(Position{});
                if (!area_.move(blocks, index, {from[0] + (*at)[0] - kMiddle, from[1] + (*at)[1] - kMiddle, from[2] + (*at)[2] - kMiddle})) {
                    area_.remove(blocks, index);
                    out_.problems.push_back("pieces: \"" + name + "\" reaches out of the world");
                    break;
                }
                out_.brought.push_back({index, -1, name, static_cast<int>(piece->get(blocks, block, part))});
            }
        }
    }

    // The parts of the area's own code to switch off, by name
    void take_events_off(const cJSON *names) {
        constexpr std::array<std::pair<std::string_view, unsigned>, 7> kParts = {{{"arrival", PORT_AREA_ARRIVAL},
                                                                                  {"frame", PORT_AREA_FRAME},
                                                                                  {"examine", PORT_AREA_EXAMINE},
                                                                                  {"items", PORT_AREA_ITEMS},
                                                                                  {"objects", PORT_AREA_OBJECTS},
                                                                                  {"death", PORT_AREA_DEATH},
                                                                                  {"creatures", PORT_AREA_CREATURES}}};
        const cJSON *entry = nullptr;
        cJSON_ArrayForEach(entry, names) {
            const std::string_view name = cJSON_IsString(entry) ? entry->valuestring : "";
            const auto *part = std::ranges::find(kParts, name, &std::pair<std::string_view, unsigned>::first);
            if (part == kParts.end()) {
                out_.problems.push_back("events_off: an area has no \"" + std::string(name) + "\"");
            } else {
                out_.events_off |= part->second;
            }
        }
    }

    void take_texts(const cJSON *kinds) {
        const cJSON *kind = nullptr;
        cJSON_ArrayForEach(kind, kinds) {
            const cJSON *text = nullptr;
            cJSON_ArrayForEach(text, kind) {
                const std::string_view name = text->string != nullptr ? text->string : "";
                const std::string_view of = kind->string != nullptr ? kind->string : "";
                const int number = number_named(of == "items" || of == "descriptions" ? "item_types" : of == "magic_descriptions" ? "magic" : of, name);
                if (number < 0 || !cJSON_IsString(text)) {
                    out_.problems.push_back("names: " + std::string(name) + " is not a number or a name with a text");
                    continue;
                }
                out_.texts.push_back({kind->string, number, text->valuestring});
            }
        }
    }

private:
    static std::optional<Position> position_in(const cJSON *value) {
        Position out{};
        for (int axis = 0; axis < 3; axis++) {
            const auto one = whole(cJSON_GetArrayItem(value, axis));
            constexpr long long kWorld = 256LL * kUnitsPerCell;
            if (!one || *one < 0 || *one >= kWorld) {
                return std::nullopt;
            }
            out[static_cast<std::size_t>(axis)] = static_cast<int>(*one);
        }
        return cJSON_GetArraySize(value) == 3 ? std::optional(out) : std::nullopt;
    }

    // A block of another of the disc's areas
    void bring_block(const List &blocks, const cJSON *record) {
        const auto number = whole(member(record, "from_area")), from = whole(member(record, "copy_of"));
        const bool can_be = number && *number >= 0 && *number < kAreas && from && *from >= 0 && *from < blocks.count && disc_.other;
        const auto other = can_be ? disc_.other(static_cast<int>(*number)) : std::nullopt;
        if (!other || other->is_free(blocks, static_cast<int>(*from))) {
            say(blocks, -1, "a new one is a copy of none");
            return;
        }
        const int index = free_place(blocks);
        if (index < 0) {
            say(blocks, -1, "there is no room for another");
            return;
        }
        area_.copy(blocks, *other, static_cast<int>(*from), index);
        const Field &part = *find_field(blocks, "part");
        const int theirs = static_cast<int>(area_.get(blocks, index, part));
        fill(blocks, index, record);
        out_.brought.push_back({index, static_cast<int>(*number), "", theirs});
    }

    // For one more, -1: none. In a list that can grow it is after all the disc's, whose numbers mean something to the game
    int free_place(const List &list) {
        const bool grows = list.disc_bytes != 0;
        int index = grows ? list.added_from : 0;
        const int end = grows ? std::min(area_.count(list), list.room) : list.room;
        while (index < end && !area_.is_free(list, index)) {
            index++;
        }
        if (index >= list.room) {
            return -1;
        }
        area_.grow(list, index + 1);
        return index;
    }

    // The number here of a new kind of creature, which the area is given if it has none of it yet; -1: it cannot be
    int bring_type(std::string_view name) {
        const auto wanted = kinds_.creature ? kinds_.creature(name) : std::nullopt;
        if (!wanted) {
            return -1;
        }
        const Json record(cJSON_ParseWithLength(wanted->record.data(), wanted->record.size()));
        const List &list = *find_list("creature_types");
        const auto from = whole(member(record.get(), "copy_of")), number = whole(member(record.get(), "from_area"));
        const auto source = from && number && disc_.other ? disc_.other(static_cast<int>(*number)) : std::nullopt;
        if (!source || *from < 0 || *from >= list.count) {
            return -1;
        }
        const int index = area_.add_creature_type(*source, static_cast<int>(*from));
        if (index < 0) {
            say(list, -1, "the area has no room for " + wanted->key);
            return -1;
        }
        const std::size_t before = out_.behaviours.size();
        fill(list, index, record.get());
        std::string script;
        if (out_.behaviours.size() > before) {
            script = out_.behaviours.back().script;
            out_.behaviours.resize(before);
        }
        out_.made_types.push_back({wanted->key, index, static_cast<int>(*number), static_cast<int>(*from), script});
        return index;
    }

    // A number, or the name of a new one; -1: neither
    int number_named(std::string_view list, std::string_view name) const {
        int number = -1;
        const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), number);
        if (error == std::errc() && end == name.data() + name.size()) {
            return number;
        }
        return kinds_.number_of ? kinds_.number_of(list, name) : -1;
    }
    std::optional<long long> number_in(const char *list, const cJSON *value) {
        if (list == nullptr || !cJSON_IsString(value)) {
            return whole(value);
        }
        int number = made_before(list, value->valuestring);
        number = number >= 0 ? number : number_named(list, value->valuestring);
        if (number < 0 && list == std::string_view("creature_types")) {
            number = bring_type(value->valuestring);
        }
        return number >= 0 ? std::optional<long long>(number) : std::nullopt;
    }

    // A kind this file itself has brought
    int made_before(std::string_view list, std::string_view name) const {
        const auto wanted = list == "creature_types" && kinds_.creature ? kinds_.creature(name) : std::nullopt;
        const auto made = std::ranges::find_if(out_.made_types, [&](const MadeType &one) { return wanted && one.key == wanted->key; });
        return made != out_.made_types.end() ? made->number : -1;
    }

    // Whether a number is of a record there is, or none (0xFFFF). `list`: null for a field that is no such number.
    bool is_there(const char *list, long long number) const {
        constexpr long long kNone = 0xFFFF;
        return list == nullptr || number == kNone || number < find_list(list)->count ||
               (list == std::string_view("creature_types") && number < area_.count(*find_list(list))) ||
               (kinds_.number_of && kinds_.number_of(list, std::to_string(number)) >= 0);
    }

    // Whether it says all a placed thing needs: what it is, and where
    static bool is_whole(const List &list, const cJSON *record) {
        const bool is_thing = list.placing == Placing::home || list.placing == Placing::cell;
        return is_thing && member(record, "position") != nullptr &&
               (member(record, "type") != nullptr || member(record, "item") != nullptr);
    }

    // A kind that begins as a copy of another: of this area's or, a creature's, of another's ("from_area")
    void start_from(const List &list, int index, const cJSON *record) {
        const auto from = number_in(list.name, member(record, "copy_of"));
        if (list.placing != Placing::none || !from || *from < 0 || *from >= area_.count(list)) {
            say(list, index, "it cannot be a copy of that");
            return;
        }
        const cJSON *from_area = member(record, "from_area");
        if (from_area == nullptr) {
            // (one of the mods' is as it is now: the disc has none)
            area_.copy(list, *from < list.count ? disc_.here : area_, static_cast<int>(*from), index);
            if (index >= list.count) {
                out_.copied.push_back({list.name, static_cast<int>(*from), index});
            }
            if (list.name == std::string_view("creature_types")) {
                out_.borrowed.push_back({index, -1, static_cast<int>(*from)});
            }
            return;
        }
        const auto number = whole(from_area);
        const bool can_be = list.name == std::string_view("creature_types") && number && *number >= 0 && *number < kAreas && disc_.other;
        const auto other = can_be ? disc_.other(static_cast<int>(*number)) : std::nullopt;
        if (!other) {
            say(list, index, "there is no such area to copy from");
            return;
        }
        if (!area_.copy_creature_type(*other, static_cast<int>(*from), index)) {
            say(list, index, "the area has no room for what it can do");
            return;
        }
        out_.borrowed.push_back({index, static_cast<int>(*number), static_cast<int>(*from)});
    }

    void fill(const List &list, int index, const cJSON *record) {
        // (those ending in "_file" are the editor's own notes)
        constexpr std::array<std::string_view, 14> kNotFields = {"id", "copy_of",    "from_area", "held_model",  "spells", "model_file",
                                                                  "held_file", "icon_file", "name", "description", "leads_to", "tint", "glow", "book"};
        const cJSON *value = nullptr;
        cJSON_ArrayForEach(value, record) {
            const std::string_view name = value->string != nullptr ? value->string : "";
            if (std::ranges::find(kNotFields, name) != kNotFields.end()) {
                continue;
            }
            if (name == "behaviour" && cJSON_IsString(value)) {
                give(list, index, value->valuestring);
                continue;
            }
            if (list.name == std::string_view("item_types") && index >= list.count && (name == "model" || name == "icon")) {
                pick(list, index, name == "icon", value);
            } else if (name == "position" && list.placing != Placing::none) {
                move(list, index, value);
            } else if (const Field *field = find_field(list, name)) {
                set(list, index, *field, value);
            } else {
                say(list, index, "it has no " + std::string(name));
            }
        }
        lead(list, index, member(record, "leads_to")); // (its "type" is known now)
    }

    void pick(const List &list, int item, bool is_icon, const cJSON *value) {
        constexpr int kMostNumber = 0xFFFF;
        const auto number = whole(value);
        if (!number || *number < 0 || *number > kMostNumber) {
            say(list, item, std::string(is_icon ? "icon" : "model") + " cannot be that");
            return;
        }
        out_.picked.push_back({item, is_icon, static_cast<int>(*number)});
    }

    void hold(const List &list, int item, const cJSON *record) {
        constexpr int kHeldModels = 64;
        const cJSON *given = member(record, "held_model");
        // (the byte in a new item's record stays its like's, whatever its model on the floor)
        if (given == nullptr && (member(record, "model") == nullptr || item >= list.count)) {
            return;
        }
        const int like = static_cast<int>(whole(member(record, "copy_of")).value_or(item));
        if (given == nullptr && like >= 0 && like < list.count) {
            out_.held.push_back({item, static_cast<int>(disc_.here.get(list, like, *find_field(list, "model")))});
            return;
        }
        const auto number = whole(given);
        if (!number || *number < 0 || *number >= kHeldModels) {
            say(list, item, "held_model cannot be that");
            return;
        }
        out_.held.push_back({item, static_cast<int>(*number)});
    }

    // "spells": [0, "frost"], the magic a ring gives
    void teach(const List &list, int item, const cJSON *numbers) {
        if (numbers == nullptr) {
            return;
        }
        const int like = kinds_.like ? kinds_.like(item) : item;
        const bool is_ring = like >= ST_NAMES_FIRST_RING && like < ST_NAMES_FIRST_RING + ST_NAMES_RINGS;
        if (!is_ring || !cJSON_IsArray(numbers)) {
            say(list, item, "only a ring has spells, a list of numbers and names");
            return;
        }
        RingSpells out{item, 0, {}};
        const cJSON *entry = nullptr;
        cJSON_ArrayForEach(entry, numbers) {
            const auto number = cJSON_IsString(entry) ? number_named("magic", entry->valuestring) : whole(entry).value_or(-1);
            const bool is_new = number >= PORT_MAGIC_FIRST && kinds_.number_of && kinds_.number_of("magic", std::to_string(number)) >= 0;
            if (!is_new && (number < 0 || number >= ST_NAMES_SPELLS)) {
                say(list, item, "one of its spells is not a number from 0 to 17 or the name of a new one");
            } else if (std::popcount(out.spells) + static_cast<int>(out.added.size()) >= PORT_MAGIC_OF_RING) {
                say(list, item, "a ring has at most 12 spells");
                break;
            } else if (!is_new) {
                out.spells |= 1U << static_cast<unsigned>(number);
            } else if (std::ranges::find(out.added, static_cast<int>(number)) == out.added.end()) {
                out.added.push_back(static_cast<int>(number));
            }
        }
        out_.rings.push_back(std::move(out));
    }

    // "leads_to": {"area": "my-mod/hall", "position": [x, y, z], "heading": 1024}, of an object that is a warp: its params say it
    // in steps of 128 units and of a quarter turn
    void lead(const List &list, int index, const cJSON *to) {
        constexpr int kStep = 128, kStepsACell = 32, kCells = 128, kQuarter = 1024;
        constexpr long long kTurn = 4096;
        if (to == nullptr) {
            return;
        }
        if (!is_warp(list, index)) {
            say(list, index, "leads_to is for an object that is a warp");
            return;
        }
        const cJSON *name = member(to, "area");
        const auto number = whole(name);
        const std::string called = cJSON_IsString(name) ? name->valuestring : number ? std::to_string(*number) : "";
        const auto entrance = kinds_.area ? kinds_.area(called) : std::nullopt;
        if (!entrance) {
            say(list, index, "leads_to: there is no such area");
            return;
        }
        std::optional<Position> feet = position_of(member(to, "position"));
        if (!feet && member(to, "position") == nullptr && entrance->start) {
            feet = entrance->start->feet;
        }
        if (!feet || std::ranges::any_of(*feet, [](int at) { return at < 0 || at >= kCells * kStepsACell * kStep; })) {
            say(list, index, "leads_to: position is three numbers in the area, needed where it has no start");
            return;
        }
        const Field &params = *find_field(list, "params");
        const auto put = [&](int which, int value) { area_.set(list, index, params, which, static_cast<unsigned>(value) & 0xFFU); };
        put(0, entrance->area);
        for (int axis = 0; axis < 3; axis++) {
            const int at = (*feet)[static_cast<std::size_t>(axis)];
            const int steps = std::min((axis == 1 ? at : at + kStep / 2) / kStep, kCells * kStepsACell - 1); // (never under the floor)
            put(1 + axis, steps / kStepsACell - kCells / 2);
            put(4 + axis, steps % kStepsACell);
        }
        const long long heading = whole(member(to, "heading")).value_or(entrance->start ? entrance->start->heading : 0);
        put(7, static_cast<int>((heading % kTurn + kTurn + kQuarter / 2) / kQuarter % 4));
    }

    bool is_warp(const List &list, int index) const {
        constexpr int kWarp = 237, kWalkInWarp = 239; // OBJECT_KIND_WARP, entered with the button, and OBJECT_KIND_WALK_IN_WARP
        if (list.name != std::string_view("objects") || !kinds_.object_kind) {
            return false;
        }
        const int kind = kinds_.object_kind(static_cast<int>(area_.get(list, index, *find_field(list, "type"))));
        return kind == kWarp || kind == kWalkInWarp;
    }

    void give(const List &list, int index, const char *script) {
        constexpr std::array<std::string_view, 5> kScripted = {"creatures", "objects", "creature_types", "item_types", "magic"};
        if (std::find(kScripted.begin(), kScripted.end(), list.name) == kScripted.end()) {
            say(list, index, "it cannot have a behaviour");
            return;
        }
        out_.behaviours.push_back({list.name, index, script});
    }

    void set(const List &list, int index, const Field &field, const cJSON *value) {
        for (int i = 0; i < field.count; i++) {
            const auto number = number_in(field.of, element_of(value, i, field.count));
            if (!number || !is_there(field.of, *number) || !area_.set(list, index, field, i, *number)) {
                say(list, index, std::string(field.name) + " cannot be that");
                return;
            }
        }
    }

    static std::optional<Position> position_of(const cJSON *value) {
        Position out{};
        for (int axis = 0; axis < 3; axis++) {
            const cJSON *number = cJSON_GetArrayItem(value, axis);
            if (!cJSON_IsNumber(number) || !(std::fabs(number->valuedouble) < 1e8)) {
                return std::nullopt;
            }
            out[static_cast<std::size_t>(axis)] = static_cast<int>(std::lround(number->valuedouble));
        }
        return out;
    }

    void move(const List &list, int index, const cJSON *value) {
        const auto to = position_of(value);
        if (!to) {
            say(list, index, "position is three numbers");
        } else if (!area_.move(list, index, *to)) {
            say(list, index, "it cannot stand there: no part of the map is near");
        }
    }

    void say(const List &list, int index, const std::string &what) {
        out_.problems.push_back(std::string(list.name) + (index >= 0 ? " " + std::to_string(index) : "") + ": " + what);
    }

    Area &area_;
    const Disc &disc_;
    const NewKinds &kinds_;
    Changed &out_;
};

const char *type_name(Type type) {
    switch (type) {
    case Type::u8:
        return "u8";
    case Type::s8:
        return "s8";
    case Type::u16:
        return "u16";
    case Type::s16:
        return "s16";
    case Type::u32:
        return "u32";
    case Type::low4:
    case Type::high4:
        break;
    }
    return "u4";
}

cJSON *fields_json(const List &list) {
    cJSON *out = cJSON_CreateObject();
    for (const Field &field : list.fields) {
        cJSON *entry = cJSON_AddObjectToObject(out, field.name);
        cJSON_AddStringToObject(entry, "type", type_name(field.type));
        cJSON_AddNumberToObject(entry, "count", field.count);
    }
    return out;
}

cJSON *record_json(const Area &area, const List &list, int index) {
    if (area.is_free(list, index)) {
        return cJSON_CreateNull();
    }
    cJSON *out = cJSON_CreateObject();
    if (const auto at = area.position(list, index)) {
        cJSON_AddItemToObject(out, "position", cJSON_CreateIntArray(at->data(), 3));
    }
    for (const Field &field : list.fields) {
        if (field.count == 1) {
            cJSON_AddNumberToObject(out, field.name, static_cast<double>(area.get(list, index, field)));
            continue;
        }
        cJSON *values = cJSON_AddArrayToObject(out, field.name);
        for (int i = 0; i < field.count; i++) {
            cJSON_AddItemToArray(values, cJSON_CreateNumber(static_cast<double>(area.get(list, index, field, i))));
        }
    }
    return out;
}

void add_names(cJSON *to, const char *key, int count, const std::function<std::string(int)> &name) {
    cJSON *out = cJSON_AddObjectToObject(to, key);
    for (int i = 0; name && i < count; i++) {
        if (const std::string text = name(i); !text.empty()) {
            cJSON_AddStringToObject(out, std::to_string(i).c_str(), text.c_str());
        }
    }
}

// The rings' numbers with the numbers of their spells
void add_rings(cJSON *to, const std::function<int(int)> &ring_spells) {
    cJSON *out = cJSON_AddObjectToObject(to, "rings");
    for (int item = ST_NAMES_FIRST_RING; ring_spells && item < ST_NAMES_FIRST_RING + ST_NAMES_RINGS; item++) {
        const int spells = ring_spells(item);
        if (spells < 0) {
            continue;
        }
        cJSON *numbers = cJSON_AddArrayToObject(out, std::to_string(item).c_str());
        for (int i = 0; i < ST_NAMES_SPELLS; i++) {
            if ((static_cast<unsigned>(spells) >> static_cast<unsigned>(i) & 1U) != 0) {
                cJSON_AddItemToArray(numbers, cJSON_CreateNumber(i));
            }
        }
    }
}

} // namespace

std::string merged(std::string_view base, std::string_view over) {
    const Json out(cJSON_ParseWithLength(base.data(), base.size())), changes(cJSON_ParseWithLength(over.data(), over.size()));
    const cJSON *value = nullptr;
    cJSON_ArrayForEach(value, changes.get()) {
        if (value->string != nullptr && value->string != std::string_view("copy_of")) {
            cJSON_DeleteItemFromObjectCaseSensitive(out.get(), value->string);
            cJSON_AddItemToObject(out.get(), value->string, cJSON_Duplicate(value, 1));
        }
    }
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(out.get()), cJSON_free);
    return text ? text.get() : "";
}

std::vector<NewKind> new_kinds(std::string_view json, std::string_view list) {
    std::vector<NewKind> out;
    const Json root(cJSON_ParseWithLength(json.data(), json.size()));
    const cJSON *record = nullptr;
    cJSON_ArrayForEach(record, member(member(root.get(), "new"), std::string(list).c_str())) {
        const cJSON *copy_of = member(record, "copy_of"), *name = member(record, "name");
        const auto number = whole(copy_of);
        const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(record), cJSON_free);
        out.push_back({record->string != nullptr ? record->string : "",
                       number ? std::to_string(*number) : cJSON_IsString(copy_of) ? copy_of->valuestring : "", whole(member(record, "from_area")).has_value(),
                       text ? text.get() : "", cJSON_IsString(name) ? name->valuestring : ""});
    }
    return out;
}

// Kinds a mod gives a name and has in the lists all areas share
static bool can_be_new(const List &list) { return list.name == std::string_view("item_types") || list.name == std::string_view("magic"); }

std::vector<int> settle(Area &area, const Area &before) {
    std::vector<int> out;
    const List &blocks = *find_list("blocks");
    for (const List &list : lists()) {
        const Field *block = find_field(list, "block");
        for (int i = 0; block != nullptr && area.has(list) && i < area.count(list) && i < before.count(list); i++) {
            const auto now = area.get(list, i, *block);
            if (area.is_free(list, i) || before.is_free(list, i) || now >= blocks.count || !area.is_free(blocks, static_cast<int>(now)) ||
                before.is_free(blocks, static_cast<int>(now))) {
                continue;
            }
            const auto stood = before.position(list, i);
            if (!(stood && area.move(list, i, *stood)) && list.placing == Placing::home) {
                area.remove(list, i);
                out.push_back(i);
            }
        }
    }
    return out;
}

Changed apply_changes(Area &area, const Disc &disc, const NewKinds &kinds, std::string_view json) {
    Changed out;
    const Json root(cJSON_ParseWithLength(json.data(), json.size()));
    if (whole(member(root.get(), "format")) != 1) {
        return out;
    }
    out.read = true;
    Changes changes(area, disc, kinds, out);
    // (blocks first, so that what stands on them finds them; things taken out before others come in their places; new kinds
    // before what is changed of any)
    const std::pair<const char *, void (Changes::*)(const List &, const cJSON *)> steps[] = {
        {"new", &Changes::make}, {"changed", &Changes::change}, {"removed", &Changes::remove}, {"added", &Changes::add}};
    const List &blocks = *find_list("blocks");
    if (area.has(blocks)) {
        const Area before = area;
        for (const auto &[name, make] : steps) {
            (changes.*make)(blocks, name == std::string_view("new") ? nullptr : member(member(root.get(), name), blocks.name));
        }
        changes.add_pieces(blocks, member(root.get(), "pieces"));
        for (const int creature : settle(area, before)) {
            out.problems.push_back("creatures " + std::to_string(creature) + " is taken away: nothing is left under it");
        }
    }
    for (const auto &[name, make] : steps) {
        const cJSON *given = nullptr;
        cJSON_ArrayForEach(given, member(root.get(), name)) {
            const std::string_view wanted = given->string != nullptr ? given->string : "";
            const List *list = find_list(wanted);
            const bool is_new = name == std::string_view("new");
            if (is_new && wanted == "creature_types" && !area.has(*list)) {
                continue; // (shared.json's: an area gets those it has a creature of)
            }
            if (list == nullptr || !area.has(*list) || (is_new && !can_be_new(*list))) {
                out.problems.push_back("there is no list " + std::string(wanted) + " here");
            }
        }
        for (const List &list : lists()) {
            const bool can_be = name != std::string_view("new") || can_be_new(list);
            if (area.has(list) && can_be && list.placing != Placing::block) {
                (changes.*make)(list, member(member(root.get(), name), list.name));
            }
        }
    }
    changes.take_events_off(member(root.get(), "events_off"));
    changes.take_texts(member(root.get(), "names"));
    return out;
}

std::string export_json(const Area &area, int number, const Names &names) {
    const Json root(cJSON_CreateObject());
    cJSON_AddNumberToObject(root.get(), "format", 1);
    cJSON_AddNumberToObject(root.get(), "area", number);
    cJSON_AddStringToObject(root.get(), "title", names.title.c_str());
    cJSON *all = cJSON_AddObjectToObject(root.get(), "lists");
    for (const List &list : lists()) {
        if (!area.has(list)) {
            continue;
        }
        cJSON *out = cJSON_AddObjectToObject(all, list.name);
        cJSON_AddNumberToObject(out, "room", list.room - (list.added_from - list.count)); // (as if there were no gap)
        cJSON_AddBoolToObject(out, "placed", list.placing != Placing::none);
        cJSON_AddItemToObject(out, "fields", fields_json(list));
        cJSON *records = cJSON_AddArrayToObject(out, "records");
        for (int i = 0; i < list.count; i++) {
            cJSON_AddItemToArray(records, record_json(area, list, i));
        }
    }
    cJSON *named = cJSON_AddObjectToObject(root.get(), "names");
    constexpr int kCreatureKinds = 151;
    add_names(named, "creatures", kCreatureKinds, names.creature);
    add_names(named, "items", find_list("item_types")->count, names.item);
    add_names(named, "magic", ST_NAMES_SPELLS, names.magic);
    add_rings(root.get(), names.ring_spells);
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(root.get()), cJSON_free);
    return text ? text.get() : "";
}

} // namespace port::area
