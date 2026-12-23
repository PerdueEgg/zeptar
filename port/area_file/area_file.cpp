#include "area_file.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace port::area {

namespace {

// (names as the decompiled structures have them: decomp/include/game/world/vis.h)
constexpr Field kBlockFields[] = {
    {"part", 0, Type::u8},          {"region", 1, Type::u8},         {"turn", 3, Type::u8},
    {"draw_flags", 4, Type::u8},    {"heading_bias", 5, Type::s8, 2}, {"zone", 7, Type::u8},
    {"cell", 8, Type::u8, 3},       {"y_offset", 11, Type::u8},
};
constexpr Field kCreatureTypeFields[] = {
    {"alert_range", 0x01, Type::u8},  {"aggression", 0x02, Type::u8},   {"move_mode", 0x05, Type::u8},
    {"talk_id", 0x09, Type::u8},      {"gravity", 0x0E, Type::s16},     {"kind", 0x10, Type::u16},
    {"vram_tag_count", 0x04, Type::u8}, // columns of 128 pixels its textures take
    {"near_range", 0x14, Type::u16},  {"radius", 0x16, Type::u16},      {"height", 0x18, Type::u16},
    {"shadow_size", 0x1A, Type::u16}, {"actions", 0x1C, Type::u32},     {"flags", 0x20, Type::u32},
    {"kill_bonus", 0x24, Type::s8, 14}, {"max_hp", 0x32, Type::u16},    {"resistances", 0x4A, Type::u16, 9},
};
constexpr Field kCreatureFields[] = {
    {"spawn_chance", 0x00, Type::u8}, {"type", 0x01, Type::u8},          {"block", 0x02, Type::u16},
    {"drop_items", 0x04, Type::u16, 3, "item_types"}, {"spawn_cost", 0x0A, Type::u8},  {"drop_chances", 0x0B, Type::u8, 3},
    {"facing", 0x10, Type::u16},      {"offset", 0x12, Type::s16, 3},
};
constexpr Field kObjectFields[] = {
    {"cell", 0x00, Type::u8, 3}, {"type", 0x04, Type::u16},  {"facing", 0x06, Type::u16},
    {"offset", 0x08, Type::s16, 3}, {"block", 0x0E, Type::u16}, {"params", 0x10, Type::u8, 8},
};
constexpr Field kItemFields[] = {
    {"item", 0x00, Type::u16, 1, "item_types"},      {"cell", 0x04, Type::u8, 3},      {"offset", 0x08, Type::s16, 3},
    {"rotation", 0x0E, Type::u16, 3}, {"block", 0x16, Type::u16},
};
constexpr Field kObjectTypeFields[] = {
    {"kind", 0x00, Type::u8},        {"flags", 0x03, Type::u8},      {"radius", 0x04, Type::u16},
    {"use_radius", 0x06, Type::u16}, {"height", 0x08, Type::u16},    {"depth_bias", 0x0A, Type::s16},
    {"shadow", 0x0C, Type::u16, 2},  {"push_side", 0x12, Type::u16},
};
constexpr Field kItemTypeFields[] = {
    {"pickup_radius", 0x01, Type::u8},  {"price", 0x02, Type::u8},          {"repair_price", 0x03, Type::u8},
    {"model", 0x04, Type::u8},          {"icon", 0x05, Type::u8},           {"pickup_pose", 0x07, Type::u8},
    {"hold_offset", 0x08, Type::s16, 3}, {"fall_radius", 0x0E, Type::u16},  {"attributes", 0x10, Type::u8, 14},
    {"flags", 0x1E, Type::u16},         {"bonus_kind_0", 0x20, Type::low4}, {"bonus_amount_0", 0x20, Type::high4},
    {"bonus_kind_1", 0x21, Type::low4}, {"bonus_amount_1", 0x21, Type::high4}, {"bonus_kind_2", 0x22, Type::u8},
    {"bonus_amount_2", 0x23, Type::u8}, {"weight", 0x24, Type::u16},        {"category", 0x26, Type::u8},
    {"max_durability", 0x27, Type::u8}, {"durability", 0x28, Type::u8},
};

constexpr Field kMagicFields[] = {
    {"mp_cost", 0x02, Type::u16}, {"physical_damage", 0x04, Type::u16, 3}, {"element_damage", 0x0A, Type::u16, 6},
    {"hit_effect", 0x16, Type::u16},
};

// Room: creatures 56 to 63 are the doors a passage opens; the game keeps items 28 to 31 for its scenes
constexpr List kLists[] = {
    {"blocks", File::blocks, 0, 12, 512, 0, Placing::block, kBlockFields},
    {"creature_types", File::tables, 0, 192, 16, 0, Placing::none, kCreatureTypeFields},
    {"creatures", File::tables, 1, 24, 64, 56, Placing::home, kCreatureFields},
    {"objects", File::tables, 3, 24, 240, 240, Placing::cell, kObjectFields},
    {"items", File::tables, 4, 24, 32, 28, Placing::cell, kItemFields},
    {"object_types", File::shared, 0, 24, 300, 0, Placing::none, kObjectTypeFields},
    {"item_types", File::shared, 7, 44, 314, 0, Placing::none, kItemTypeFields, true},
    {"magic", File::shared, 3, 24, 170, 0, Placing::none, kMagicFields}, // the player's, bows' shots, creatures' attacks
};

constexpr const List &kBlocks = kLists[0];
constexpr int kHalfCell = kUnitsPerCell / 2;
constexpr int kStepsPerCell = 32; // of a block's y_offset
constexpr int kBelowFloor = 300;  // a thing may stand this much under its block's floor
constexpr int kNoBlockCell = 255;

int size_of(Type type) {
    switch (type) {
    case Type::u16:
    case Type::s16:
        return 2;
    case Type::u32:
        return 4;
    case Type::u8:
    case Type::s8:
    case Type::low4:
    case Type::high4:
        break;
    }
    return 1;
}

std::uint32_t load(std::span<const std::uint8_t> from, int at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; i++) {
        value |= std::uint32_t{from[static_cast<std::size_t>(at) + static_cast<std::size_t>(i)]} << (8 * i);
    }
    return value;
}

// Where section `number` of a file starts: each is a length and that many bytes; -1 when the file has none, or a shorter one
int section_start(std::span<const std::uint8_t> file, int number, std::size_t needed) {
    std::size_t at = 0;
    for (int i = 0;; i++) {
        if (file.size() < 4 || at > file.size() - 4) {
            return -1;
        }
        const std::size_t length = load(file, static_cast<int>(at), 4);
        if (length > file.size() - at - 4) {
            return -1;
        }
        if (i == number) {
            return length >= needed ? static_cast<int>(at + 4) : -1;
        }
        at += 4 + length;
    }
}

int start_of(const List &list, std::span<const std::uint8_t> file) {
    const std::size_t needed = static_cast<std::size_t>(list.record_size) * static_cast<std::size_t>(list.count);
    if (list.file == File::blocks) {
        return file.size() >= needed ? 0 : -1;
    }
    return section_start(file, list.section, needed);
}

const Field &field_of(const List &list, std::string_view name) { return *find_field(list, name); }

// The cell whose middle is nearest
int nearest_cell(int units) { return (units + kHalfCell) / kUnitsPerCell; }

} // namespace

int member_of(File file, int area) {
    switch (file) {
    case File::blocks:
        return area * 10 + 1;
    case File::tables:
        return area * 10 + 3;
    case File::shared:
        break;
    }
    return 480;
}

std::span<const List> lists() { return kLists; }

const List *find_list(std::string_view name) {
    const auto found = std::find_if(std::begin(kLists), std::end(kLists), [name](const List &list) { return name == list.name; });
    return found != std::end(kLists) ? found : nullptr;
}

const Field *find_field(const List &list, std::string_view name) {
    const auto found = std::find_if(list.fields.begin(), list.fields.end(), [name](const Field &field) { return name == field.name; });
    return found != list.fields.end() ? &*found : nullptr;
}

std::optional<Area> Area::open(std::vector<std::uint8_t> blocks, std::vector<std::uint8_t> tables,
                               std::vector<std::uint8_t> shared) {
    Area area;
    area.files_ = {std::move(blocks), std::move(tables), std::move(shared)};
    if (area.files_[0].empty() != area.files_[1].empty()) {
        return std::nullopt;
    }
    for (const List &list : kLists) {
        if (area.has(list) && start_of(list, area.bytes(list.file)) < 0) {
            return std::nullopt;
        }
    }
    return area;
}

int Area::count(const List &list) const {
    if (!list.grows) {
        return list.count;
    }
    const std::span<const std::uint8_t> file = bytes(list.file);
    const std::size_t length = load(file, start_of(list, file) - 4, 4);
    return static_cast<int>(length / static_cast<std::size_t>(list.record_size));
}

void Area::grow(const List &list, int count) {
    if (!list.grows || count <= this->count(list)) {
        return;
    }
    std::vector<std::uint8_t> &file = files_[static_cast<std::size_t>(list.file)];
    const auto start = static_cast<std::size_t>(start_of(list, file));
    const std::size_t before = load(file, static_cast<int>(start) - 4, 4);
    const std::size_t used = static_cast<std::size_t>(this->count(list)) * static_cast<std::size_t>(list.record_size);
    const std::size_t after = static_cast<std::size_t>(count) * static_cast<std::size_t>(list.record_size);
    const auto records_end = file.begin() + static_cast<std::ptrdiff_t>(start + used);
    // (the disc's list has some bytes behind its last record, which are none)
    std::fill(records_end, file.begin() + static_cast<std::ptrdiff_t>(start + before), std::uint8_t{0});
    file.insert(records_end, after - before, std::uint8_t{0});
    for (std::size_t byte = 0; byte < 4; byte++) {
        file[start - 4 + byte] = static_cast<std::uint8_t>(after >> (8 * byte));
    }
}

std::span<const std::uint8_t> Area::record(const List &list, int index) const {
    const std::span<const std::uint8_t> file = bytes(list.file);
    const int at = start_of(list, file) + index * list.record_size;
    return file.subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(list.record_size));
}

std::span<std::uint8_t> Area::record(const List &list, int index) {
    std::vector<std::uint8_t> &file = files_[static_cast<std::size_t>(list.file)];
    const int at = start_of(list, file) + index * list.record_size;
    return std::span(file).subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(list.record_size));
}

long long Area::get(const List &list, int index, const Field &field, int element) const {
    const std::uint32_t raw = load(record(list, index), field.offset + element * size_of(field.type), size_of(field.type));
    switch (field.type) {
    case Type::s8:
        return static_cast<std::int8_t>(raw);
    case Type::s16:
        return static_cast<std::int16_t>(raw);
    case Type::low4:
        return raw & 0xF;
    case Type::high4:
        return raw >> 4;
    case Type::u8:
    case Type::u16:
    case Type::u32:
        break;
    }
    return raw;
}

bool Area::set(const List &list, int index, const Field &field, int element, long long value) {
    const int bytes = size_of(field.type), at = field.offset + element * bytes;
    const std::span<std::uint8_t> to = record(list, index);
    const bool half = field.type == Type::low4 || field.type == Type::high4;
    const bool is_signed = field.type == Type::s8 || field.type == Type::s16;
    const long long over = 1LL << (half ? 4 : 8 * bytes);
    if (value < (is_signed ? -over / 2 : 0) || value >= (is_signed ? over / 2 : over)) {
        return false;
    }
    auto raw = static_cast<std::uint32_t>(value);
    if (half) {
        const std::uint32_t now = to[static_cast<std::size_t>(at)];
        raw = field.type == Type::low4 ? (now & 0xF0U) | raw : (now & 0x0FU) | raw << 4;
    }
    for (int i = 0; i < bytes; i++) {
        to[static_cast<std::size_t>(at) + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(raw >> (8 * i));
    }
    return true;
}

bool Area::is_free(const List &list, int index) const {
    const auto from = record(list, index);
    switch (list.placing) {
    case Placing::block:
        return from[8] == kNoBlockCell || std::all_of(from.begin(), from.end(), [](std::uint8_t byte) { return byte == 0; });
    case Placing::home:
        return from[0] == 0xFF;
    case Placing::cell: // (its type or item: 0xFFFF none)
        return get(list, index, *(find_field(list, "type") != nullptr ? find_field(list, "type") : find_field(list, "item"))) == 0xFFFF;
    case Placing::none:
        break;
    }
    return false;
}

void Area::remove(const List &list, int index) {
    if (list.placing != Placing::none) {
        std::ranges::fill(record(list, index), std::uint8_t{0xFF});
    }
}

void Area::begin(const List &list, int index) {
    constexpr int kAlways = 100, kNothing = 0xFFFF;
    std::ranges::fill(record(list, index), std::uint8_t{0});
    if (list.placing != Placing::home) {
        return;
    }
    set(list, index, field_of(list, "spawn_chance"), 0, kAlways);
    const Field &drops = field_of(list, "drop_items");
    for (int i = 0; i < drops.count; i++) {
        set(list, index, drops, i, kNothing);
    }
}

void Area::copy(const List &list, const Area &source, int from, int to) {
    std::ranges::copy(source.record(list, from), record(list, to).begin());
}

namespace {

// Behind the kinds' records: scripts of up to 48 bytes, one after another. A record has 24 offsets into them.
constexpr std::size_t kScriptBytes = 8192, kLongestScript = 48, kScriptsEach = 24, kScriptsAt = 0x60;
constexpr std::uint32_t kNoScript = 0xFFFFFFFF;

struct Scripts {
    std::span<const std::uint8_t> bytes; // the block; empty when the file ends before it
    std::vector<std::uint32_t> starts;   // of all kinds', in order

    std::size_t length_at(std::uint32_t start) const {
        const auto next = std::ranges::upper_bound(starts, start);
        const std::size_t end = next != starts.end() ? *next : bytes.size();
        return std::min(end - start, kLongestScript);
    }
    std::size_t end() const { return starts.empty() ? 0 : starts.back() + length_at(starts.back()); }
};

Scripts scripts_of(std::span<const std::uint8_t> file, const List &kinds) {
    const auto records = static_cast<std::size_t>(start_of(kinds, file));
    const auto record_bytes = static_cast<std::size_t>(kinds.record_size);
    const std::size_t at = records + record_bytes * static_cast<std::size_t>(kinds.count);
    Scripts out;
    if (at > file.size() || file.size() - at < kScriptBytes) {
        return out;
    }
    out.bytes = file.subspan(at, kScriptBytes);
    for (std::size_t kind = 0; kind < static_cast<std::size_t>(kinds.count); kind++) {
        for (std::size_t i = 0; i < kScriptsEach; i++) {
            const std::uint32_t start = load(file, static_cast<int>(records + kind * record_bytes + kScriptsAt + i * 4), 4);
            if (start < kScriptBytes) {
                out.starts.push_back(start);
            }
        }
    }
    std::ranges::sort(out.starts);
    return out;
}

} // namespace

bool Area::copy_creature_type(const Area &source, int from, int to) {
    const List &kinds = *find_list("creature_types");
    const Scripts theirs = scripts_of(source.bytes(File::tables), kinds);
    const Scripts ours = scripts_of(bytes(File::tables), kinds);
    if (theirs.bytes.empty() || ours.bytes.empty()) {
        return false;
    }
    const auto copied = source.record(kinds, from);
    std::vector<std::uint8_t> kind(copied.begin(), copied.end());
    std::vector<std::uint8_t> added;
    const std::size_t end = (ours.end() + 3) / 4 * 4;
    for (std::size_t i = 0; i < kScriptsEach; i++) {
        const std::uint32_t start = load(kind, static_cast<int>(kScriptsAt + i * 4), 4);
        std::uint32_t now = kNoScript;
        if (start < kScriptBytes) {
            now = static_cast<std::uint32_t>(end + added.size());
            const auto script = theirs.bytes.subspan(start, theirs.length_at(start));
            added.insert(added.end(), script.begin(), script.end());
            added.resize((added.size() + 3) / 4 * 4);
        }
        for (std::size_t byte = 0; byte < 4; byte++) {
            kind[kScriptsAt + i * 4 + byte] = static_cast<std::uint8_t>(now >> (8 * byte));
        }
    }
    if (end + added.size() > kScriptBytes) {
        return false;
    }
    std::vector<std::uint8_t> &file = files_[static_cast<std::size_t>(File::tables)];
    const std::ptrdiff_t block = ours.bytes.data() - file.data();
    std::ranges::copy(added, file.begin() + block + static_cast<std::ptrdiff_t>(end));
    std::ranges::copy(kind, record(kinds, to).begin());
    return true;
}

std::optional<Position> Area::position(const List &list, int index) const {
    Position at{};
    int cells_of = index;
    const List *cells = &list;
    if (list.placing == Placing::none) {
        return std::nullopt;
    }
    if (list.placing == Placing::home) {
        cells = &kBlocks;
        cells_of = static_cast<int>(get(list, index, field_of(list, "block")));
        if (cells_of >= kBlocks.count) {
            return std::nullopt;
        }
    }
    for (int axis = 0; axis < 3; axis++) {
        at[static_cast<std::size_t>(axis)] = static_cast<int>(get(*cells, cells_of, field_of(*cells, "cell"), axis)) * kUnitsPerCell;
        if (list.placing != Placing::block) {
            at[static_cast<std::size_t>(axis)] += static_cast<int>(get(list, index, field_of(list, "offset"), axis));
        }
    }
    if (list.placing == Placing::block) {
        at[1] += (static_cast<int>(get(list, index, field_of(list, "y_offset"))) - 128) * (kUnitsPerCell / kStepsPerCell);
    }
    return at;
}

int Area::block_at(const Position &at, int now) const {
    int best = -1;
    int best_away = std::numeric_limits<int>::max();
    for (int i = 0; i < kBlocks.count; i++) {
        const auto place = is_free(kBlocks, i) ? std::nullopt : position(kBlocks, i);
        if (!place) {
            continue;
        }
        const Position &block = *place;
        const int up = block[1] - at[1]; // (a block's faces go up a cell from its floor)
        if (std::abs(block[0] - at[0]) > kHalfCell || std::abs(block[2] - at[2]) > kHalfCell) {
            continue;
        }
        if (i == now && up >= -kBelowFloor && up <= kUnitsPerCell) {
            return i;
        }
        const int away = std::abs(up) + (up < -kBelowFloor ? kUnitsPerCell : 0); // (rather a floor under it than one over it)
        if (away < best_away) {
            best = i;
            best_away = away;
        }
    }
    return best;
}

bool Area::move(const List &list, int index, const Position &to) {
    constexpr int kWorld = 256 * kUnitsPerCell;
    if (list.placing == Placing::none || std::ranges::any_of(to, [](int v) { return v < 0 || v >= kWorld; })) {
        return false;
    }
    if (list.placing == Placing::block) {
        // (a block stands on the cells' corners, its height in steps)
        const int steps = (to[1] + kUnitsPerCell / kStepsPerCell / 2) / (kUnitsPerCell / kStepsPerCell);
        const int cell_y = nearest_cell(to[1]);
        const Position cell = {nearest_cell(to[0]), cell_y, nearest_cell(to[2])};
        bool fits = set(list, index, field_of(list, "y_offset"), 0, steps - cell_y * kStepsPerCell + 128);
        for (int axis = 0; axis < 3; axis++) {
            fits = set(list, index, field_of(list, "cell"), axis, cell[static_cast<std::size_t>(axis)]) && fits;
        }
        return fits;
    }
    const Field &block_field = field_of(list, "block");
    const int now = static_cast<int>(get(list, index, block_field));
    const int block = block_at(to, now);
    if (list.placing == Placing::home && block < 0) {
        return false; // (a creature is where its block is)
    }
    for (int axis = 0; axis < 3; axis++) {
        const auto a = static_cast<std::size_t>(axis);
        int cell = nearest_cell(to[a]);
        if (list.placing == Placing::home) {
            cell = static_cast<int>(get(kBlocks, block, field_of(kBlocks, "cell"), axis));
        } else if (!set(list, index, field_of(list, "cell"), axis, cell)) {
            return false;
        }
        if (!set(list, index, field_of(list, "offset"), axis, to[a] - cell * kUnitsPerCell)) {
            return false;
        }
    }
    return block < 0 || set(list, index, block_field, 0, block);
}

} // namespace port::area
