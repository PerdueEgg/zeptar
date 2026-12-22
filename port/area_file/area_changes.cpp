#include "area_changes.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <memory>
#include <optional>
#include <utility>

#include <port/areas.h>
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
    Changes(Area &area, const Disc &disc, Changed &out) : area_(area), disc_(disc), out_(out) {}

    void change(const List &list, const cJSON *records) {
        const cJSON *record = nullptr;
        cJSON_ArrayForEach(record, records) {
            const std::string_view name = record->string != nullptr ? record->string : "";
            int index = -1;
            const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), index);
            if (error != std::errc() || end != name.data() + name.size() || index < 0 || index >= list.count) {
                say(list, -1, "there is no number " + std::string(name));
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

    void remove(const List &list, const cJSON *numbers) {
        const cJSON *number = nullptr;
        cJSON_ArrayForEach(number, numbers) {
            const auto index = whole(number);
            if (!index || *index < 0 || *index >= list.count || list.placing == Placing::none || list.placing == Placing::block) {
                say(list, -1, "one that cannot be removed");
                continue;
            }
            area_.remove(list, static_cast<int>(*index));
        }
    }

    void add(const List &list, const cJSON *records) {
        const cJSON *record = nullptr;
        cJSON_ArrayForEach(record, records) {
            const auto from = whole(member(record, "copy_of")).value_or(-1);
                        const bool can_copy = from >= 0 && from < list.count && !disc_.here.is_free(list, static_cast<int>(from));
            const bool is_plain = member(record, "copy_of") == nullptr && is_whole(list, record);
            if (!can_copy && !is_plain) {
                say(list, -1, "a new one is a copy of none");
                continue;
            }
            int index = 0;
            while (index < list.room && !area_.is_free(list, index)) {
                index++;
            }
            if (index >= list.room) {
                say(list, -1, "there is no room for another");
                return;
            }
            if (can_copy) {
                area_.copy(list, disc_.here, static_cast<int>(from), index);
            } else {
                area_.begin(list, index);
            }
            fill(list, index, record);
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
                int number = -1;
                const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), number);
                if (error != std::errc() || end != name.data() + name.size() || !cJSON_IsString(text) || kind->string == nullptr) {
                    out_.problems.push_back("names: " + std::string(name) + " is not a number with a text");
                    continue;
                }
                out_.texts.push_back({kind->string, number, text->valuestring});
            }
        }
    }

private:
    // Whether it says all a placed thing needs: what it is, and where
    static bool is_whole(const List &list, const cJSON *record) {
        const bool is_thing = list.placing == Placing::home || list.placing == Placing::cell;
        return is_thing && member(record, "position") != nullptr &&
               (member(record, "type") != nullptr || member(record, "item") != nullptr);
    }

    // A kind that begins as a copy of another: of this area's or, a creature's, of another's ("from_area")
    void start_from(const List &list, int index, const cJSON *record) {
        const auto from = whole(member(record, "copy_of"));
        if (list.placing != Placing::none || !from || *from < 0 || *from >= list.count) {
            say(list, index, "it cannot be a copy of that");
            return;
        }
        const cJSON *from_area = member(record, "from_area");
        if (from_area == nullptr) {
            area_.copy(list, disc_.here, static_cast<int>(*from), index);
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
        constexpr std::array<std::string_view, 7> kNotFields = {"copy_of", "from_area", "held_model", "spells", "model_file", "held_file", "icon_file"};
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
            if (name == "position" && list.placing != Placing::none) {
                move(list, index, value);
            } else if (const Field *field = find_field(list, name)) {
                set(list, index, *field, value);
            } else {
                say(list, index, "it has no " + std::string(name));
            }
        }
    }

    void hold(const List &list, int item, const cJSON *record) {
        constexpr int kHeldModels = 64;
        const cJSON *given = member(record, "held_model");
        if (given == nullptr && member(record, "model") == nullptr) {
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

    // "spells": [0, 3], the magic a ring gives
    void teach(const List &list, int item, const cJSON *numbers) {
        if (numbers == nullptr) {
            return;
        }
        const bool is_ring = item >= ST_NAMES_FIRST_RING && item < ST_NAMES_FIRST_RING + ST_NAMES_RINGS;
        if (!is_ring || !cJSON_IsArray(numbers)) {
            say(list, item, "only a ring has spells, a list of numbers");
            return;
        }
        unsigned spells = 0;
        const cJSON *entry = nullptr;
        cJSON_ArrayForEach(entry, numbers) {
            const auto number = whole(entry);
            if (!number || *number < 0 || *number >= ST_NAMES_SPELLS) {
                say(list, item, "one of its spells is not a number from 0 to 17");
                continue;
            }
            spells |= 1U << static_cast<unsigned>(*number);
        }
        out_.rings.push_back({item, spells});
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
            const auto number = whole(element_of(value, i, field.count));
            if (!number || !area_.set(list, index, field, i, *number)) {
                say(list, index, std::string(field.name) + " cannot be that");
                return;
            }
        }
    }

    void move(const List &list, int index, const cJSON *value) {
        Position to{};
        for (int axis = 0; axis < 3; axis++) {
            const cJSON *number = cJSON_GetArrayItem(value, axis);
            if (!cJSON_IsNumber(number) || !(std::fabs(number->valuedouble) < 1e8)) {
                say(list, index, "position is three numbers");
                return;
            }
            to[static_cast<std::size_t>(axis)] = static_cast<int>(std::lround(number->valuedouble));
        }
        if (!area_.move(list, index, to)) {
            say(list, index, "it cannot stand there: no part of the map is near");
        }
    }

    void say(const List &list, int index, const std::string &what) {
        out_.problems.push_back(std::string(list.name) + (index >= 0 ? " " + std::to_string(index) : "") + ": " + what);
    }

    Area &area_;
    const Disc &disc_;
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

Changed apply_changes(Area &area, const Disc &disc, std::string_view json) {
    Changed out;
    const Json root(cJSON_ParseWithLength(json.data(), json.size()));
    if (whole(member(root.get(), "format")) != 1) {
        return out;
    }
    out.read = true;
    Changes changes(area, disc, out);
    // (blocks first, so that what stands on them finds them; things taken out before others come in their places)
    const std::pair<const char *, void (Changes::*)(const List &, const cJSON *)> steps[] = {
        {"changed", &Changes::change}, {"removed", &Changes::remove}, {"added", &Changes::add}};
    for (const auto &[name, make] : steps) {
        const cJSON *given = nullptr;
        cJSON_ArrayForEach(given, member(root.get(), name)) {
            const std::string_view wanted = given->string != nullptr ? given->string : "";
            const List *list = find_list(wanted);
            if (list == nullptr || !area.has(*list)) {
                out.problems.push_back("there is no list " + std::string(wanted) + " here");
            }
        }
        for (const List &list : lists()) {
            if (area.has(list)) {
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
        cJSON_AddNumberToObject(out, "room", list.room);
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
