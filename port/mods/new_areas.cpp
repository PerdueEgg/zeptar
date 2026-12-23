#include "new_areas.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <iterator>
#include <memory>
#include <optional>

#include "cJSON.h"
#include "keys.hpp"
#include "message_table.hpp"

namespace port::mods {

namespace {

constexpr const char *kPart = "/areas";

struct Kept {
    std::string key;
    int number; // its number in the save; -1: of a mod that is not on, in a save made since
    int visited;
    std::array<unsigned, PORT_AREA_BITS> bits;
};

std::vector<Kept> &kept() {
    static std::vector<Kept> all;
    return all;
}

struct JsonGone {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};
using Json = std::unique_ptr<cJSON, JsonGone>;

std::optional<int> whole_number(std::string_view text) {
    int number = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    return error == std::errc() && end == text.data() + text.size() ? std::optional(number) : std::nullopt;
}

std::string title_of(std::string_view name) {
    std::string out(name);
    std::ranges::transform(out, out.begin(), [](char c) { return c == '_' ? ' ' : c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
    return out;
}

// ["my-mod/sunken_hall", 100, 1, 0, 0, 3]: the bits up to the last that are not 0
cJSON *to_json(const Kept &one) {
    cJSON *out = cJSON_CreateArray();
    cJSON_AddItemToArray(out, cJSON_CreateString(one.key.c_str()));
    cJSON_AddItemToArray(out, cJSON_CreateNumber(one.number));
    cJSON_AddItemToArray(out, cJSON_CreateNumber(one.visited));
    const auto last = std::find_if(one.bits.rbegin(), one.bits.rend(), [](unsigned word) { return word != 0; }).base();
    for (auto word = one.bits.begin(); word != last; ++word) {
        cJSON_AddItemToArray(out, cJSON_CreateNumber(*word));
    }
    return out;
}

// nullopt: it is not a whole number of 0 (-1) to `most`
std::optional<double> number_in(const cJSON *entry, int index, double least, double most) {
    const cJSON *number = cJSON_GetArrayItem(entry, index);
    const double value = cJSON_IsNumber(number) ? number->valuedouble : least - 1;
    return value >= least && value <= most ? std::optional(value) : std::nullopt;
}

std::optional<Kept> from_json(const cJSON *entry) {
    constexpr int kFirstBits = 3;
    constexpr double kMostBits = 0xFFFFFFFFu;
    const cJSON *key = cJSON_GetArrayItem(entry, 0);
    const auto number = number_in(entry, 1, -1, PORT_AREAS_ROOM - 1);
    const auto visited = number_in(entry, 2, 0, 1);
    const int words = cJSON_GetArraySize(entry) - kFirstBits;
    if (!cJSON_IsString(key) || !number || !visited || words > PORT_AREA_BITS) {
        return std::nullopt;
    }
    Kept out{key->valuestring, static_cast<int>(*number), static_cast<int>(*visited), {}};
    for (int word = 0; word < words; word++) {
        const auto bits = number_in(entry, kFirstBits + word, 0, kMostBits);
        if (!bits) {
            return std::nullopt;
        }
        out.bits[static_cast<std::size_t>(word)] = static_cast<unsigned>(*bits);
    }
    return out;
}

std::vector<Kept> read_kept(const std::string &all) {
    std::vector<Kept> out;
    const Json json(cJSON_ParseWithLength(all.data(), all.size()));
    const cJSON *entry = nullptr;
    cJSON_ArrayForEach(entry, cJSON_GetObjectItemCaseSensitive(json.get(), kPart)) {
        if (auto one = from_json(entry)) {
            out.push_back(std::move(*one));
        }
    }
    return out;
}

int number_now(const std::vector<Kept> &save, int number) {
    if (number < PORT_AREAS_FIRST) {
        return number >= 0 && number < PORT_AREAS_DISC ? number : -1;
    }
    const auto found = std::ranges::find(save, number, &Kept::number);
    return found != save.end() ? new_areas().number_of("", found->key) : -1;
}

} // namespace

NewAreas &new_areas() {
    static NewAreas all;
    return all;
}

std::string NewAreas::add(std::string_view mod, std::string_view name) {
    if (!is_key(name)) {
        return kKeyRule;
    }
    if (areas_.size() >= PORT_AREAS_ROOM - PORT_AREAS_FIRST) {
        return "there is no room for another area";
    }
    areas_.push_back({full_key(mod, name), "", {}});
    // (a title too long for the menus is cut where they end)
    const int number = PORT_AREAS_FIRST + static_cast<int>(areas_.size()) - 1;
    return set_title(number, title_of(name).substr(0, name_tables("areas").front().longest));
}

std::string NewAreas::set_title(int number, const std::string &title) {
    if (find(number) == nullptr) {
        return "there is no such area";
    }
    std::string problem;
    std::vector<std::uint16_t> letters = text_codes(name_tables("areas").front(), title, problem);
    if (problem.empty()) {
        NamedArea &area = areas_[static_cast<std::size_t>(number - PORT_AREAS_FIRST)];
        area.title = title;
        area.letters = std::move(letters);
    }
    return problem;
}

int NewAreas::number_of(std::string_view mod, std::string_view name) const {
    if (const auto number = whole_number(name)) {
        return *number >= 0 && (*number < PORT_AREAS_DISC || find(*number) != nullptr) ? *number : -1;
    }
    const auto found = std::ranges::find(areas_, full_key(mod, name), &NamedArea::key);
    return found != areas_.end() ? PORT_AREAS_FIRST + static_cast<int>(found - areas_.begin()) : -1;
}

const NamedArea *NewAreas::find(int number) const {
    const int at = number - PORT_AREAS_FIRST;
    return at >= 0 && at < static_cast<int>(areas_.size()) ? &areas_[static_cast<std::size_t>(at)] : nullptr;
}

std::string area_in_words(int number) {
    const NamedArea *area = new_areas().find(number);
    return area != nullptr ? area->key : std::to_string(number);
}

int area_from_words(std::string_view words) { return new_areas().number_of("", words); }

std::string with_areas(const std::string &all) {
    Json json(cJSON_ParseWithLength(all.data(), all.size()));
    if (kept().empty() && cJSON_GetObjectItemCaseSensitive(json.get(), kPart) == nullptr) {
        return all;
    }
    if (!cJSON_IsObject(json.get())) {
        json.reset(cJSON_CreateObject());
    }
    cJSON_DeleteItemFromObjectCaseSensitive(json.get(), kPart);
    if (!kept().empty()) {
        cJSON *list = cJSON_AddArrayToObject(json.get(), kPart);
        for (const Kept &one : kept()) {
            cJSON_AddItemToArray(list, to_json(one));
        }
    }
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(json.get()), cJSON_free);
    return text && cJSON_GetArraySize(json.get()) > 0 ? text.get() : "";
}

void take_areas(const std::string &all) { kept() = read_kept(all); }

} // namespace port::mods

using port::mods::kept;
using port::mods::new_areas;

extern "C" const char *port_area_key(int area) {
    const auto *found = new_areas().find(area);
    return found != nullptr ? found->key.c_str() : "";
}

extern "C" int port_area_number(const char *name) { return name != nullptr ? new_areas().number_of("", name) : -1; }

extern "C" const unsigned short *port_area_letters(int area) {
    static_assert(sizeof(unsigned short) == sizeof(std::uint16_t));
    const auto *found = new_areas().find(area);
    return found != nullptr ? found->letters.data() : nullptr;
}

extern "C" void port_areas_keep_none(void) {
    std::erase_if(kept(), [](const auto &one) { return new_areas().number_of("", one.key) >= 0; });
    for (auto &one : kept()) { // (its number may be another area's in the save that is made now)
        one.number = -1;
    }
}

extern "C" void port_areas_keep(const PortKeptArea *area) {
    if (const auto *found = new_areas().find(area->area)) {
        port::mods::Kept one{found->key, area->area, area->visited, {}};
        std::ranges::copy(area->bits, one.bits.begin());
        kept().push_back(std::move(one));
    }
}

extern "C" int port_areas_kept(int index, PortKeptArea *out) {
    for (const auto &one : kept()) {
        const int number = new_areas().number_of("", one.key);
        if (number >= PORT_AREAS_FIRST && index-- == 0) {
            out->area = number;
            out->visited = one.visited;
            std::ranges::copy(one.bits, std::begin(out->bits));
            return 1;
        }
    }
    return 0;
}

extern "C" int port_area_from_save(int number) { return port::mods::number_now(kept(), number); }

extern "C" int port_area_in_text(const char *text, int number) {
    return port::mods::number_now(text != nullptr ? port::mods::read_kept(text) : std::vector<port::mods::Kept>(), number);
}
