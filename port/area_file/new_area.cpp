#include "new_area.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "area_file.hpp"
#include "cJSON.h"

namespace port::area {

namespace {

using Bytes = std::span<const std::uint8_t>;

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

void read_light_changes(const cJSON *given, NewArea &out, std::vector<std::string> &problems) {
    constexpr int kMostLight = 400, kLeastSight = 25, kMostSight = 400;
    if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, "light_percent"); value != nullptr) {
        std::array<int, 3> percent{};
        bool good = cJSON_GetArraySize(value) == static_cast<int>(percent.size());
        for (std::size_t i = 0; good && i < percent.size(); i++) {
            const auto part = whole(cJSON_GetArrayItem(value, static_cast<int>(i)), 0, kMostLight);
            good = part.has_value();
            percent[i] = part.value_or(0);
        }
        if (good) {
            out.light_percent = percent;
        } else {
            problems.emplace_back("new_area: \"light_percent\" is the red, green and blue, each 0 to 400");
        }
    }
    if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, "sight_percent"); value != nullptr) {
        if (const auto sight = whole(value, kLeastSight, kMostSight)) {
            out.sight_percent = *sight;
        } else {
            problems.emplace_back("new_area: \"sight_percent\" is 25 to 400");
        }
    }
}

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

// ---- What a map's files say of themselves --------------------------------------------------------------------------

constexpr std::size_t kModelHeader = 12, kPartHeader = 40, kPointBytes = 8;

// Every read is checked: outside the file it gives 0 and `outside` says so
class Reader {
public:
    explicit Reader(Bytes bytes) : bytes_(bytes) {}
    std::uint32_t number(std::size_t at, int bytes) {
        if (at > bytes_.size() || bytes_.size() - at < static_cast<std::size_t>(bytes)) {
            outside = true;
            return 0;
        }
        std::uint32_t value = 0;
        for (int i = 0; i < bytes; i++) {
            value |= std::uint32_t{bytes_[at + static_cast<std::size_t>(i)]} << (8 * i);
        }
        return value;
    }
    bool has(std::size_t at, std::size_t bytes) const { return at <= bytes_.size() && bytes_.size() - at >= bytes; }

    bool outside = false;

private:
    Bytes bytes_;
};

struct FaceKind {
    std::size_t bytes, count_at; // how many there are: in the part's header
    std::size_t first_normal, normal_step, normals;
    std::size_t first_point, point_step, points;
};
// In the order they lie: four that are drawn, two that are walked on
constexpr std::array<FaceKind, 6> kFaceKinds = {{{20, 0x18, 12, 0, 1, 14, 2, 3},
                                                {28, 0x1C, 16, 0, 1, 18, 2, 4},
                                                {24, 0x1A, 12, 4, 3, 14, 4, 3},
                                                {32, 0x1E, 16, 4, 4, 18, 4, 4},
                                                {12, 0x20, 4, 0, 1, 6, 2, 3},
                                                {16, 0x24, 4, 0, 1, 6, 2, 4}}};

// Whether a part's faces, and the points and normals they name, are all in the file
bool part_is_whole(Reader &file, std::uint32_t part) {
    const std::size_t header = kModelHeader + part * kPartHeader;
    const std::size_t points = kModelHeader + file.number(header, 4), point_count = file.number(header + 4, 4);
    const std::size_t normals = kModelHeader + file.number(header + 8, 4), normal_count = file.number(header + 12, 4);
    std::size_t at = kModelHeader + file.number(header + 16, 4);
    if (file.outside || !file.has(points, point_count * kPointBytes) || !file.has(normals, normal_count * kPointBytes)) {
        return false;
    }
    for (const FaceKind &kind : kFaceKinds) {
        const std::uint32_t count = file.number(header + kind.count_at, 2);
        for (std::uint32_t face = 0; face < count; face++, at += kind.bytes) {
            for (std::size_t i = 0; i < kind.normals; i++) {
                const std::uint32_t normal = file.number(at + kind.first_normal + i * kind.normal_step, 2);
                if (normal % kPointBytes != 0 || normal / kPointBytes >= normal_count) {
                    return false;
                }
            }
            for (std::size_t i = 0; i < kind.points; i++) {
                const std::uint32_t point = file.number(at + kind.first_point + i * kind.point_step, 2);
                if (point % kPointBytes != 0 || point / kPointBytes >= point_count) {
                    return false;
                }
            }
            if (file.outside) {
                return false;
            }
        }
    }
    return !file.outside;
}

// How many parts the model has; nullopt when one of them leads outside the file
std::optional<std::uint32_t> whole_parts(Bytes bytes) {
    constexpr std::uint32_t kMostParts = 256;
    Reader file(bytes);
    const std::uint32_t parts = file.number(8, 4);
    if (file.outside || parts == 0 || parts > kMostParts) {
        return std::nullopt;
    }
    for (std::uint32_t part = 0; part < parts; part++) {
        if (!part_is_whole(file, part)) {
            return std::nullopt;
        }
    }
    return parts;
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
    read_light_changes(given, out, problems);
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

std::string map_problem(const MapFiles &map) {
    constexpr std::size_t kBlocks = 512, kBlockBytes = 12, kMaskBytes = 64, kAxisCells = 384; // (128 for each of three axes)
    if (map.blocks.size() < kBlocks * (kBlockBytes + kMaskBytes) + kAxisCells * kMaskBytes) {
        return "its blocks are too short";
    }
    if (map.drawn.size() > kMostDrawnBytes || map.walked.size() > kMostWalkedBytes) {
        return "its models are too large";
    }
    const auto drawn = whole_parts(map.drawn), walked = whole_parts(map.walked);
    if (!drawn || !walked) {
        return "its models are damaged";
    }
    for (std::size_t block = 0; block < kBlocks; block++) {
        const std::uint8_t part = map.blocks[block * kBlockBytes];
        if (part >= *drawn || part >= *walked) { // (of the unused ones too: a mask may name them)
            return "a block is of a part that is not in its models";
        }
    }
    return "";
}

} // namespace port::area
