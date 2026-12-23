#include "kept_things.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <string_view>
#include <tuple>
#include <vector>

#include "cJSON.h"
#include "new_areas.hpp"

namespace port::mods {

namespace {

constexpr const char *kPart = "/things";
// (as they are written in saves: a name stays what it is)
constexpr std::array<std::string_view, PORT_THING_KINDS> kKinds = {"creatures", "objects", "items", "pages"};

struct Name {
    PortThingKind kind;
    std::string area; // as area_in_words has it
    std::string mod, id;
    auto operator<=>(const Name &) const = default;
};
struct Kept {
    Name name;
    int state;
};
struct Things {
    std::map<Name, int> numbers;                                // of this start's mods
    std::map<std::tuple<PortThingKind, int, int>, Name> names; // the same by kind, area and number
    std::map<std::tuple<PortThingKind, int, int>, std::string> ids; // "my-mod/guard", for scripts
    std::vector<Kept> kept;
};

Things &things() {
    static Things all;
    return all;
}

struct JsonGone {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};
using Json = std::unique_ptr<cJSON, JsonGone>;

// ["my-mod", 17, "creatures", "guard", 1]; an area with a name has it in place of 17
cJSON *to_json(const Kept &one) {
    const bool is_named = one.name.area.find('/') != std::string::npos;
    cJSON *out = cJSON_CreateArray();
    cJSON_AddItemToArray(out, cJSON_CreateString(one.name.mod.c_str()));
    cJSON_AddItemToArray(out, is_named ? cJSON_CreateString(one.name.area.c_str()) : cJSON_CreateNumber(std::stoi(one.name.area)));
    cJSON_AddItemToArray(out, cJSON_CreateString(std::string(kKinds[one.name.kind]).c_str()));
    cJSON_AddItemToArray(out, cJSON_CreateString(one.name.id.c_str()));
    cJSON_AddItemToArray(out, cJSON_CreateNumber(one.state));
    return out;
}

// false: it is not such an entry
bool from_json(const cJSON *entry, Kept &out) {
    constexpr double kMost = 255;
    const cJSON *mod = cJSON_GetArrayItem(entry, 0), *area = cJSON_GetArrayItem(entry, 1), *kind = cJSON_GetArrayItem(entry, 2);
    const cJSON *id = cJSON_GetArrayItem(entry, 3), *state = cJSON_GetArrayItem(entry, 4);
    const auto found = std::ranges::find(kKinds, std::string_view(cJSON_IsString(kind) ? kind->valuestring : ""));
    const auto is_small = [](const cJSON *number) { return cJSON_IsNumber(number) && number->valuedouble >= 0 && number->valuedouble <= kMost; };
    const auto is_named = [](const cJSON *place) { return cJSON_IsString(place) && std::string_view(place->valuestring).find('/') != std::string_view::npos; };
    if (!cJSON_IsString(mod) || !cJSON_IsString(id) || !(is_small(area) || is_named(area)) || !is_small(state) || found == kKinds.end()) {
        return false;
    }
    out = {{static_cast<PortThingKind>(found - kKinds.begin()), is_named(area) ? area->valuestring : std::to_string(static_cast<int>(area->valuedouble)), mod->valuestring, id->valuestring},
           static_cast<int>(state->valuedouble)};
    return true;
}

} // namespace

void name_thing(PortThingKind kind, int area, int number, const std::string &mod, const std::string &id) {
    const Name name{kind, area_in_words(area), mod, id};
    things().numbers[name] = number;
    things().names[{kind, area, number}] = name;
    things().ids[{kind, area, number}] = std::string(mod).append("/").append(id);
}

std::string with_things(const std::string &all) {
    Json json(cJSON_ParseWithLength(all.data(), all.size()));
    if (things().kept.empty() && cJSON_GetObjectItemCaseSensitive(json.get(), kPart) == nullptr) {
        return all;
    }
    if (!cJSON_IsObject(json.get())) {
        json.reset(cJSON_CreateObject());
    }
    cJSON_DeleteItemFromObjectCaseSensitive(json.get(), kPart);
    if (!things().kept.empty()) {
        cJSON *list = cJSON_AddArrayToObject(json.get(), kPart);
        for (const Kept &one : things().kept) {
            cJSON_AddItemToArray(list, to_json(one));
        }
    }
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(json.get()), cJSON_free);
    return text && cJSON_GetArraySize(json.get()) > 0 ? text.get() : "";
}

void take_things(const std::string &all) {
    things().kept.clear();
    const Json json(cJSON_ParseWithLength(all.data(), all.size()));
    const cJSON *entry = nullptr;
    cJSON_ArrayForEach(entry, cJSON_GetObjectItemCaseSensitive(json.get(), kPart)) {
        if (Kept one; from_json(entry, one)) {
            things().kept.push_back(std::move(one));
        }
    }
}

} // namespace port::mods

using port::mods::things;

extern "C" void port_things_keep_none(void) {
    std::erase_if(things().kept, [](const port::mods::Kept &one) { return things().numbers.contains(one.name); });
}

extern "C" void port_things_keep(const PortKeptThing *thing) {
    const auto name = things().names.find({thing->kind, thing->area, thing->number});
    if (name != things().names.end() && thing->state != 0) {
        things().kept.push_back({name->second, thing->state});
    }
}

extern "C" const char *port_thing_id(PortThingKind kind, int area, int number) {
    const auto found = things().ids.find({kind, area, number});
    return found != things().ids.end() ? found->second.c_str() : "";
}

extern "C" int port_thing_number(PortThingKind kind, int area, const char *id) {
    const std::string_view name = id != nullptr ? id : "";
    const auto slash = name.find('/');
    if (slash == std::string_view::npos) {
        return -1;
    }
    const auto found = things().numbers.find({kind, port::mods::area_in_words(area), std::string(name.substr(0, slash)), std::string(name.substr(slash + 1))});
    return found != things().numbers.end() ? found->second : -1;
}

extern "C" int port_things_kept(int index, PortKeptThing *out) {
    for (const port::mods::Kept &one : things().kept) {
        const auto number = things().numbers.find(one.name);
        if (number != things().numbers.end() && index-- == 0) {
            *out = {one.name.kind, port::mods::area_from_words(one.name.area), number->second, one.state};
            return 1;
        }
    }
    return 0;
}
