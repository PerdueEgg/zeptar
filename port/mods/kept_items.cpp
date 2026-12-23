#include "kept_items.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <memory>
#include <string_view>
#include <vector>

#include <port/items.h>
#include <port/magic.h>

#include "cJSON.h"
#include "new_areas.hpp"
#include "new_items.hpp"
#include "new_magic.hpp"

namespace port::mods {

namespace {

constexpr const char *kPart = "/items";
// (as they are written in saves: a name stays what it is)
constexpr std::array<std::string_view, PORT_KEPT_KINDS> kKinds = {"carried", "worn", "ground", "shop", "magic"};
constexpr std::array<int, PORT_KEPT_KINDS> kNumbers = {5, 1, 10, 2, 1};
constexpr int kArea = 9; // which of those on the ground is the area

struct Kept {
    std::string key;
    PortKeptItem item; // (its number is found when it is asked for)
    std::string area;  // where one lies, when that is an area with a name
};

std::vector<Kept> &kept() {
    static std::vector<Kept> all;
    return all;
}

struct JsonGone {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};
using Json = std::unique_ptr<cJSON, JsonGone>;

// ["my-mod/moon_blade", "carried", 1, 0, 50, 1, 0]
cJSON *to_json(const Kept &one) {
    cJSON *out = cJSON_CreateArray();
    const auto kind = static_cast<std::size_t>(one.item.kind);
    cJSON_AddItemToArray(out, cJSON_CreateString(one.key.c_str()));
    cJSON_AddItemToArray(out, cJSON_CreateString(std::string(kKinds[kind]).c_str()));
    for (int i = 0; i < kNumbers[kind]; i++) {
        const bool is_name = i == kArea && !one.area.empty();
        cJSON_AddItemToArray(out, is_name ? cJSON_CreateString(one.area.c_str()) : cJSON_CreateNumber(one.item.numbers[i]));
    }
    return out;
}

// false: it is not such an entry
bool from_json(const cJSON *entry, Kept &out) {
    constexpr double kMost = 2e9;
    const cJSON *key = cJSON_GetArrayItem(entry, 0);
    const cJSON *kind = cJSON_GetArrayItem(entry, 1);
    const auto found = std::ranges::find(kKinds, std::string_view(cJSON_IsString(kind) ? kind->valuestring : ""));
    if (!cJSON_IsString(key) || found == kKinds.end()) {
        return false;
    }
    const std::ptrdiff_t at = found - kKinds.begin();
    out = {key->valuestring, {static_cast<PortKeptKind>(at), -1, {}}, ""};
    for (int i = 0; i < kNumbers[static_cast<std::size_t>(at)]; i++) {
        const cJSON *number = cJSON_GetArrayItem(entry, 2 + i);
        if (i == kArea && cJSON_IsString(number)) {
            out.area = number->valuestring;
            continue;
        }
        if (!cJSON_IsNumber(number) || !(std::fabs(number->valuedouble) < kMost)) {
            return false;
        }
        out.item.numbers[i] = static_cast<int>(number->valuedouble);
    }
    return true;
}

// Its number at this start, -1 when its mod is not here
int number_now(const Kept &one) {
    return one.item.kind == PORT_KEPT_MAGIC ? new_magic().number_of("", one.key) : new_items().number_of("", one.key);
}

// The name of a mod's; nullptr for the disc's
const char *key_of(const PortKeptItem &item) {
    return item.kind == PORT_KEPT_MAGIC ? port_magic_key(item.item) : port_item_key(item.item);
}

} // namespace

std::string with_items(const std::string &all) {
    Json json(cJSON_ParseWithLength(all.data(), all.size()));
    if (kept().empty() && cJSON_GetObjectItemCaseSensitive(json.get(), kPart) == nullptr) {
        return all;
    }
    if (!cJSON_IsObject(json.get())) {
        json.reset(cJSON_CreateObject());
    }
    cJSON_DeleteItemFromObjectCaseSensitive(json.get(), kPart);
    if (!kept().empty()) {
        cJSON *items = cJSON_AddArrayToObject(json.get(), kPart);
        for (const Kept &one : kept()) {
            cJSON_AddItemToArray(items, to_json(one));
        }
    }
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(json.get()), cJSON_free);
    return text && cJSON_GetArraySize(json.get()) > 0 ? text.get() : "";
}

void take_items(const std::string &all) {
    kept().clear();
    const Json json(cJSON_ParseWithLength(all.data(), all.size()));
    const cJSON *entry = nullptr;
    cJSON_ArrayForEach(entry, cJSON_GetObjectItemCaseSensitive(json.get(), kPart)) {
        if (Kept one; from_json(entry, one)) {
            kept().push_back(std::move(one));
        }
    }
}

} // namespace port::mods

using port::mods::kept;

extern "C" void port_items_keep_none(void) {
    std::erase_if(kept(), [](const port::mods::Kept &one) { return port::mods::number_now(one) >= 0; });
}

extern "C" void port_items_keep(const PortKeptItem *item) {
    if (const char *key = port::mods::key_of(*item)) {
        const bool lies = item->kind == PORT_KEPT_GROUND;
        kept().push_back({key, *item, lies ? port_area_key(item->numbers[port::mods::kArea]) : ""});
    }
}

extern "C" int port_items_kept(int index, PortKeptItem *out) {
    for (const port::mods::Kept &one : kept()) {
        const int number = port::mods::number_now(one);
        if (number >= 0 && index-- == 0) {
            *out = one.item;
            out->item = number;
            if (!one.area.empty()) {
                out->numbers[port::mods::kArea] = port_area_number(one.area.c_str());
            }
            return 1;
        }
    }
    return 0;
}
