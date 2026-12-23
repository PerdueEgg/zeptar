#include "new_area.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "area_file.hpp"
#include "cJSON.h"

namespace port::area {

namespace {

void put32(std::vector<std::uint8_t> &to, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        to.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void put_section(std::vector<std::uint8_t> &to, std::size_t bytes, std::uint8_t fill) {
    put32(to, static_cast<std::uint32_t>(bytes));
    to.insert(to.end(), bytes, fill);
}

std::optional<int> whole(const cJSON *value, int least, int most) {
    if (!cJSON_IsNumber(value) || std::trunc(value->valuedouble) != value->valuedouble || value->valuedouble < least ||
        value->valuedouble > most) {
        return std::nullopt;
    }
    return static_cast<int>(value->valuedouble);
}

struct Light {
    std::string_view name;
    int mode;
};
// (what the disc's areas have: the tower's own, the earth's and water's caves, the fire's)
constexpr std::array<Light, 3> kLights = {{{"tower", 0x11}, {"cave", 0x41}, {"fire", 0x22}}};

std::optional<NewArea::Start> read_start(const cJSON *from) {
    constexpr int kWorld = kUnitsPerCell * 128, kTurn = 4096;
    const cJSON *place = cJSON_GetObjectItemCaseSensitive(from, "position");
    const auto heading = whole(cJSON_GetObjectItemCaseSensitive(from, "heading"), 0, kTurn - 1);
    if (!heading || cJSON_GetArraySize(place) != 3) {
        return std::nullopt;
    }
    NewArea::Start out{{}, *heading};
    for (int axis = 0; axis < 3; axis++) {
        const auto value = whole(cJSON_GetArrayItem(place, axis), 0, kWorld - 1);
        if (!value) {
            return std::nullopt;
        }
        out.feet[static_cast<std::size_t>(axis)] = *value;
    }
    return out;
}

} // namespace

NewArea read_new_area(std::string_view json, std::vector<std::string> &problems) {
    NewArea out;
    const std::unique_ptr<cJSON, void (*)(cJSON *)> root(cJSON_ParseWithLength(json.data(), json.size()), cJSON_Delete);
    const cJSON *given = cJSON_GetObjectItemCaseSensitive(root.get(), "new_area");
    for (const auto &[name, to] : {std::pair{"sounds", &out.sounds}, std::pair{"music", &out.music}}) {
        if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, name); value != nullptr) {
            if (const auto area = whole(value, 0, kAreas - 1)) {
                *to = *area;
            } else {
                problems.push_back(std::string("new_area: \"") + name + "\" is an area's number");
            }
        }
    }
    if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, "name"); cJSON_IsString(value)) {
        out.name = value->valuestring;
    }
    if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, "light"); value != nullptr) {
        const std::string_view name = cJSON_IsString(value) ? value->valuestring : "";
        const auto light = std::ranges::find(kLights, name, &Light::name);
        if (light != kLights.end()) {
            out.light = light->mode;
        } else {
            problems.emplace_back("new_area: \"light\" is \"tower\", \"cave\" or \"fire\"");
        }
    }
    if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, "start"); value != nullptr) {
        out.start = read_start(value);
        if (!out.start) {
            problems.emplace_back("new_area: \"start\" has a position of three numbers in the world and a heading of 0 to 4095");
        }
    }
    return out;
}

std::vector<std::uint8_t> empty_tables() {
    constexpr std::uint8_t kFree = 0xFF;
    // (as long as the disc's: 16 kinds of creature and their scripts, creatures, object types, objects, items, placements)
    constexpr std::size_t kTypes = 11264, kCreatures = 4800, kObjectTypes = 7200, kObjects = 8400, kItems = 768, kPlacements = 2048;
    constexpr std::size_t kTypeBytes = 192, kTypeCount = 16, kKindAt = 0x10, kScriptsAt = 0x60, kScriptBytes = 96;
    std::vector<std::uint8_t> out;
    put_section(out, kTypes, 0);
    for (std::size_t type = 0; type < kTypeCount; type++) { // (none has a name or a script)
        const auto record = out.begin() + static_cast<std::ptrdiff_t>(4 + type * kTypeBytes);
        std::fill_n(record + kKindAt, 2, kFree);
        std::fill_n(record + kScriptsAt, kScriptBytes, kFree);
    }
    put_section(out, kCreatures, kFree);
    put_section(out, kObjectTypes, 0);
    put_section(out, kObjects, kFree);
    put_section(out, kItems, kFree);
    put_section(out, kPlacements, kFree);
    put32(out, 0); // (room for the checksum)
    return out;
}

std::array<std::vector<std::uint8_t>, 4> empty_map() {
    constexpr std::size_t kBlocks = 512, kMasks = kBlocks + 384, kMaskBytes = 64, kPartHeader = 40;
    constexpr std::uint32_t kModelMark = 65;
    std::vector<std::uint8_t> blocks;
    for (std::size_t block = 0; block < kBlocks; block++) {
        blocks.insert(blocks.end(), kNoBlock.begin(), kNoBlock.end());
    }
    blocks.resize(blocks.size() + kMasks * kMaskBytes + 4);
    std::vector<std::uint8_t> model; // of one part, with nothing in it
    for (const std::uint32_t word : {kModelMark, std::uint32_t{0}, std::uint32_t{1}}) {
        put32(model, word);
    }
    model.resize(model.size() + kPartHeader + 4);
    return {blocks, model, model, std::vector<std::uint8_t>(20, 0xFF)};
}

std::vector<std::uint8_t> empty_title() {
    // The places on the PlayStation the game shows a title from: its 16 colours and its pixels
    constexpr std::array<std::array<int, 4>, 2> kPlaces = {{{560, 495, 16, 1}, {960, 256, 64, 256}}};
    constexpr int kEnd = 0xFFFF;
    std::vector<std::uint8_t> out;
    const auto put_header = [&out](const std::array<int, 4> &place) { // (a place, twice)
        for (int i = 0; i < 8; i++) {
            const int value = place[static_cast<std::size_t>(i % 4)];
            out.push_back(static_cast<std::uint8_t>(value));
            out.push_back(static_cast<std::uint8_t>(value >> 8));
        }
    };
    for (const auto &place : kPlaces) {
        put_header(place);
        out.insert(out.end(), static_cast<std::size_t>(place[2]) * static_cast<std::size_t>(place[3]) * 2, std::uint8_t{0});
    }
    // (a row is cut off where the game's first run of reading ends: what is left of it is read again from here on)
    constexpr int kEnds = 8;
    for (int i = 0; i < kEnds; i++) {
        put_header({kEnd, kEnd, kEnd, kEnd});
    }
    return out;
}

} // namespace port::area
