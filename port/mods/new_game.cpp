#include "new_game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#include "cJSON.h"

namespace port::mods {

namespace {

constexpr std::array<std::string_view, PORT_START_ATTRIBUTES> kAttributes = {"strength", "speed",   "defense", "balance", "slash",
                                                                             "smash",    "pierce",  "spirit",  "focus",   "harmony",
                                                                             "purity",   "particle", "melting", "soul"};
constexpr int kMostAttribute = 999;
constexpr int kMostOfAnItem = 99;
constexpr int kPlaceEnd = 128 * 4096, kTurn = 4096, kFlags = 32;
constexpr int kEyes = 1600; // (above the feet: they are in the world too)

const cJSON *member(const cJSON *object, const char *name) { return cJSON_GetObjectItemCaseSensitive(object, name); }

std::optional<int> whole(const cJSON *value, int least, int most) {
    if (!cJSON_IsNumber(value) || value->valuedouble != std::floor(value->valuedouble) || value->valuedouble < least || value->valuedouble > most) {
        return std::nullopt;
    }
    return static_cast<int>(value->valuedouble);
}

// A name, or a number of the disc's written either way
int number_of(const cJSON *value, const std::function<int(std::string_view)> &names) {
    if (const char *text = cJSON_GetStringValue(value); text != nullptr) {
        return names(text);
    }
    const auto number = whole(value, 0, 0xFFFF);
    return number ? names(std::to_string(*number)) : -1;
}

class Reader {
public:
    Reader(const StartNames &names, NewGame &out, std::vector<std::string> &problems) : names_(names), out_(out), problems_(problems) {}

    void place(const cJSON *root) {
        const cJSON *area = member(root, "area");
        if (area == nullptr) {
            return;
        }
        const int number = number_of(area, names_.area);
        if (number < 0) {
            problems_.emplace_back("\"area\": there is no such area");
            return;
        }
        std::optional<StartPlace> at = names_.start_of(number);
        if (const cJSON *position = member(root, "position"); position != nullptr) {
            at = place_in(position);
        }
        if (!at) {
            problems_.emplace_back("\"position\" is three numbers in the area, needed where it has no start");
            return;
        }
        if (const cJSON *heading = member(root, "heading"); heading != nullptr) {
            const auto turned = whole(heading, -kTurn, kTurn);
            if (!turned) {
                problems_.emplace_back("\"heading\" is 0 to 4095");
            }
            at->heading = (turned.value_or(at->heading) + kTurn) % kTurn;
        }
        out_.told.area = number;
        std::ranges::copy(at->feet, out_.told.feet);
        out_.told.heading = at->heading;
    }

    void attributes(const cJSON *given) {
        const cJSON *value = nullptr;
        cJSON_ArrayForEach(value, given) {
            const std::string_view name = value->string != nullptr ? value->string : "";
            const auto *const found = std::ranges::find(kAttributes, name);
            const auto points = whole(value, 0, kMostAttribute);
            if (found == kAttributes.end() || !points) {
                problems_.push_back("\"attributes\": " + std::string(name) + " is not one, or not 0 to 999");
                continue;
            }
            out_.told.attributes[found - kAttributes.begin()] = *points;
        }
    }

    void items(const cJSON *carried, const cJSON *worn) {
        out_.told.has_items = carried != nullptr || worn != nullptr ? 1 : 0;
        const cJSON *value = nullptr;
        cJSON_ArrayForEach(value, carried) {
            const std::string name = value->string != nullptr ? value->string : "";
            const int item = names_.item(name);
            const auto count = whole(value, 1, kMostOfAnItem);
            if (item < 0 || !count) {
                problems_.push_back("\"items\": there is no " + name + ", or it is not how many, 1 to 99");
                continue;
            }
            find_or_add(item).count = *count;
        }
        cJSON_ArrayForEach(value, worn) {
            const int item = number_of(value, names_.item);
            if (item < 0) {
                problems_.emplace_back("\"worn\": there is no such item");
                continue;
            }
            find_or_add(item).is_worn = 1;
        }
    }

    void magic(const cJSON *given) {
        int hand = 0;
        const cJSON *value = nullptr;
        cJSON_ArrayForEach(value, given) {
            const int number = number_of(value, names_.magic);
            if (hand == 2 || number < 0) {
                problems_.emplace_back("\"magic\": there is no such magic, or a third");
                continue;
            }
            out_.told.magic[hand++] = number;
        }
    }

    void flags(const cJSON *given) {
        const cJSON *value = nullptr;
        cJSON_ArrayForEach(value, given) {
            const auto flag = whole(value, 0, kFlags - 1);
            if (!flag) {
                problems_.emplace_back("\"flags\" are numbers, 0 to 31");
                continue;
            }
            out_.told.flags |= 1u << *flag;
        }
    }

private:
    static std::optional<StartPlace> place_in(const cJSON *position) {
        StartPlace at{};
        if (cJSON_GetArraySize(position) != 3) {
            return std::nullopt;
        }
        for (int i = 0; i < 3; i++) {
            const auto units = whole(cJSON_GetArrayItem(position, i), i == 1 ? kEyes : 0, kPlaceEnd - 1);
            if (!units) {
                return std::nullopt;
            }
            at.feet[i] = *units;
        }
        return at;
    }

    PortStartItem &find_or_add(int item) {
        const auto found = std::ranges::find(out_.items, item, &PortStartItem::item);
        return found != out_.items.end() ? *found : out_.items.emplace_back(PortStartItem{item, 1, 0});
    }

    const StartNames &names_;
    NewGame &out_;
    std::vector<std::string> &problems_;
};

} // namespace

ReadNewGame read_new_game(std::string_view json, const StartNames &names) {
    const std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_ParseWithLength(json.data(), json.size()), &cJSON_Delete);
    ReadNewGame out;
    if (!cJSON_IsObject(root.get())) {
        out.problems.emplace_back("it cannot be read");
        return out;
    }
    NewGame game;
    game.told.area = PORT_START_AS_IT_IS;
    std::ranges::fill(game.told.attributes, PORT_START_AS_IT_IS);
    std::ranges::fill(game.told.magic, PORT_START_AS_IT_IS);
    Reader reader(names, game, out.problems);
    reader.place(root.get());
    reader.attributes(member(root.get(), "attributes"));
    reader.items(member(root.get(), "items"), member(root.get(), "worn"));
    reader.magic(member(root.get(), "magic"));
    reader.flags(member(root.get(), "flags"));
    game.told.item_count = static_cast<int>(game.items.size());
    out.game = std::move(game);
    return out;
}

} // namespace port::mods
