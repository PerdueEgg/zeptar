#include "area_map.hpp"

#include "area_file.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace port::area {

namespace {

using Bytes = std::span<const std::uint8_t>;

constexpr std::size_t kBlocks = 512, kBlockBytes = 12, kMaskBytes = 64, kAxisCells = 128;
constexpr std::size_t kSeenAt = kBlocks * kBlockBytes, kMetAt = kSeenAt + kBlocks * kMaskBytes;
constexpr std::size_t kBlocksBytes = kMetAt + 3 * kAxisCells * kMaskBytes;
constexpr std::size_t kMostParts = 256;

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


struct Part {
    std::size_t header, points, point_count, normals, normal_count, faces, faces_bytes; // (from the file's start)
};

// nullopt when a face, or a point or normal one names, is not in the file
std::optional<Part> read_part(Reader &file, std::size_t number) {
    const std::size_t header = kModelHeader + number * kPartHeader;
    Part out{header, kModelHeader + file.number(header, 4), file.number(header + 4, 4), kModelHeader + file.number(header + 8, 4),
             file.number(header + 12, 4), kModelHeader + file.number(header + 16, 4), 0};
    if (file.outside || !file.has(out.points, out.point_count * kPointBytes) || !file.has(out.normals, out.normal_count * kPointBytes)) {
        return std::nullopt;
    }
    std::size_t at = out.faces;
    for (const FaceKind &kind : kFaceKinds) {
        const std::uint32_t count = file.number(header + kind.count_at, 2);
        for (std::uint32_t face = 0; face < count; face++, at += kind.bytes) {
            for (std::size_t i = 0; i < kind.normals; i++) {
                const std::uint32_t normal = file.number(at + kind.first_normal + i * kind.normal_step, 2);
                if (normal % kPointBytes != 0 || normal / kPointBytes >= out.normal_count) {
                    return std::nullopt;
                }
            }
            for (std::size_t i = 0; i < kind.points; i++) {
                const std::uint32_t point = file.number(at + kind.first_point + i * kind.point_step, 2);
                if (point % kPointBytes != 0 || point / kPointBytes >= out.point_count) {
                    return std::nullopt;
                }
            }
            if (file.outside || !file.has(at, kind.bytes)) {
                return std::nullopt;
            }
        }
    }
    out.faces_bytes = at - out.faces;
    return file.outside ? std::nullopt : std::optional(out);
}

std::optional<std::vector<Part>> read_parts(Bytes model) {
    Reader file(model);
    const std::uint32_t count = file.number(8, 4);
    if (file.outside || count == 0 || count > kMostParts) {
        return std::nullopt;
    }
    std::vector<Part> out;
    for (std::uint32_t number = 0; number < count; number++) {
        const auto part = read_part(file, number);
        if (!part) {
            return std::nullopt;
        }
        out.push_back(*part);
    }
    return out;
}

void put_word(std::vector<std::uint8_t> &to, std::size_t at, std::size_t value) {
    for (std::size_t i = 0; i < 4; i++) {
        to[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
}

// Makes room in a model for as many parts as a block can name. (A part says where its own lie from the end of the file's header.)
void make_full(std::vector<std::uint8_t> &model) {
    Reader file(model);
    const std::size_t count = file.number(8, 4), added = (kMostParts - count) * kPartHeader;
    std::vector<std::uint8_t> out(model.begin(), model.end());
    for (std::size_t part = 0; part < count; part++) {
        for (const std::size_t offset : {std::size_t{0}, std::size_t{8}, std::size_t{16}}) {
            const std::size_t at = kModelHeader + part * kPartHeader + offset;
            put_word(out, at, file.number(at, 4) + added);
        }
    }
    out.insert(out.begin() + static_cast<std::ptrdiff_t>(kModelHeader + count * kPartHeader), added, std::uint8_t{0});
    put_word(out, 8, kMostParts);
    model = std::move(out);
}

std::size_t append(std::vector<std::uint8_t> &to, Bytes bytes) {
    to.resize((to.size() + 3) / 4 * 4); // (the game reads whole words)
    const std::size_t at = to.size();
    to.insert(to.end(), bytes.begin(), bytes.end());
    return at - kModelHeader;
}

// `from`'s part as `number` of `to`, whose own checksum's place is again at the end
void copy_part(std::vector<std::uint8_t> &to, std::size_t number, Bytes from, const Part &part) {
    constexpr std::size_t kCounts = 20; // (and what follows them in a part's header)
    const std::size_t header = kModelHeader + number * kPartHeader;
    std::ranges::copy(from.subspan(part.header + kCounts, kPartHeader - kCounts), to.begin() + static_cast<std::ptrdiff_t>(header + kCounts));
    put_word(to, header + 16, append(to, from.subspan(part.faces, part.faces_bytes)));
    put_word(to, header, append(to, from.subspan(part.points, part.point_count * kPointBytes)));
    put_word(to, header + 4, part.point_count);
    put_word(to, header + 8, append(to, from.subspan(part.normals, part.normal_count * kPointBytes)));
    put_word(to, header + 12, part.normal_count);
    to.insert(to.end(), 4, std::uint8_t{0});
}

std::size_t bytes_of(const Part &part) { return part.faces_bytes + (part.point_count + part.normal_count) * kPointBytes + 16; }

// ---- Where blocks are met and seen ----------------------------------------------------------------------------------

using Cell = std::array<int, 3>;
using Mask = std::bitset<kBlocks>;

struct Block {
    std::size_t part;
    int turn; // quarters
    Cell cell;
    int up; // of a cell, in 32nds, 128: none
    bool operator==(const Block &) const = default;
};

std::optional<Block> block_of(Bytes blocks, std::size_t number) {
    constexpr int kNoCell = 0xFF;
    const Bytes record = blocks.subspan(number * kBlockBytes, kBlockBytes);
    if (record[8] == kNoCell || std::ranges::all_of(record, [](std::uint8_t byte) { return byte == 0; })) {
        return std::nullopt;
    }
    return Block{record[0], record[3] & 3, {record[8], record[9], record[10]}, record[11]};
}

struct Bounds {
    std::array<double, 3> low = {1e9, 1e9, 1e9}, high = {-1e9, -1e9, -1e9};
    bool has_floor = false;
    void take(const std::array<double, 3> &point, double aside, double over, double under) {
        const std::array<double, 3> less = {aside, over, aside}, more = {aside, under, aside};
        for (std::size_t axis = 0; axis < 3; axis++) {
            low[axis] = std::min(low[axis], point[axis] - less[axis]);
            high[axis] = std::max(high[axis], point[axis] + more[axis]);
        }
    }
};

// Where eyes can be for which the game has to know of the part: it is walked on, bumped into or stood in there
void take_part(Bounds &bounds, Bytes model, std::size_t number, int turn) {
    constexpr double kBeside = 600;  // further than anyone's side reaches
    constexpr double kOver = 2048;   // a floor is stood on by eyes this much over it
    constexpr double kUnder = 300;   // a ceiling is met by eyes this much under it
    constexpr std::size_t kFirstWalked = 4, kFlagsAt = 2;
    constexpr std::uint32_t kFloor = 1;
    Reader file(model);
    const auto part = read_part(file, number);
    std::size_t at = part ? part->faces : 0;
    for (std::size_t kind = 0; part && kind < kFaceKinds.size(); kind++) {
        const FaceKind &shape = kFaceKinds[kind];
        for (std::uint32_t left = file.number(part->header + shape.count_at, 2); left > 0; left--, at += shape.bytes) {
            const bool is_floor = kind >= kFirstWalked && (file.number(at + kFlagsAt, 2) & kFloor) != 0;
            bounds.has_floor |= is_floor;
            for (std::size_t i = 0; i < shape.points; i++) {
                const std::size_t point = part->points + file.number(at + shape.first_point + i * shape.point_step, 2);
                std::array<double, 3> place{};
                for (std::size_t axis = 0; axis < 3; axis++) {
                    place[axis] = static_cast<std::int16_t>(file.number(point + axis * 2, 2));
                }
                for (int quarter = 0; quarter < turn; quarter++) { // (as the game's quarter_turn_matrices)
                    place = {-place[2], place[1], place[0]};
                }
                bounds.take(place, kBeside, is_floor ? kOver : 0, is_floor ? 0 : kUnder);
            }
        }
    }
}

struct Range {
    Cell first, last;
};

int distance(const Cell &a, const Cell &b) {
    return std::max({std::abs(a[0] - b[0]), std::abs(a[1] - b[1]), std::abs(a[2] - b[2])});
}

// The blocks of a map with its masks, which are written into it
class Sight {
public:
    explicit Sight(std::vector<std::uint8_t> &blocks) : bytes_(blocks) {
        for (std::size_t block = 0; block < kBlocks; block++) {
            blocks_[block] = block_of(bytes_, block);
            seen_[block] = mask_at(kSeenAt + block * kMaskBytes);
        }
        for (std::size_t axis = 0; axis < 3; axis++) {
            for (std::size_t cell = 0; cell < kAxisCells; cell++) {
                met_[axis][cell] = mask_at(kMetAt + (axis * kAxisCells + cell) * kMaskBytes);
            }
        }
    }
    void write() const {
        for (std::size_t block = 0; block < kBlocks; block++) {
            put_mask(kSeenAt + block * kMaskBytes, seen_[block]);
        }
        for (std::size_t axis = 0; axis < 3; axis++) {
            for (std::size_t cell = 0; cell < kAxisCells; cell++) {
                put_mask(kMetAt + (axis * kAxisCells + cell) * kMaskBytes, met_[axis][cell]);
            }
        }
    }

    const std::optional<Block> &block(std::size_t number) const { return blocks_[number]; }

    void take_out(std::size_t number) {
        blocks_[number].reset();
        forget(number);
    }

    // As if the block were not there; it is in its place still
    void forget(std::size_t number) {
        seen_[number].reset();
        for (Mask &mask : seen_) {
            mask.reset(number);
        }
        for (auto &axis : met_) {
            for (Mask &mask : axis) {
                mask.reset(number);
            }
        }
    }

    // The cells of the places from which the game has to know of a block
    Range range_of(const Block &here, const Bounds &bounds) const {
        constexpr double kEdge = 1, kUnits = 4096, kSteps = 32;
        constexpr int kLevel = 128;
        static constexpr int kLast = static_cast<int>(kAxisCells) - 1;
        constexpr int kHighest = 12; // cells a fall may begin over a floor
        Range out{};
        for (std::size_t axis = 0; axis < 3; axis++) {
            const double middle = here.cell[axis] * kUnits + (axis == 1 ? (here.up - kLevel) * (kUnits / kSteps) : 0);
            const auto cell = [middle](double units) { return std::clamp(static_cast<int>(std::floor((middle + units) / kUnits)), 0, kLast); };
            out.first[axis] = cell(bounds.low[axis] + kEdge);
            out.last[axis] = std::max(out.first[axis], cell(bounds.high[axis] - kEdge));
        }
        if (bounds.has_floor) { // nothing else is over it: who falls or looks from there is still in the map
            int top = here.cell[1] - 1;
            while (here.cell[1] - top < kHighest && top > 0 && !is_block_at({here.cell[0], top, here.cell[2]})) {
                top--;
            }
            out.first[1] = std::clamp(std::min(out.first[1], top), 0, out.last[1]);
        }
        return out;
    }

    void put(std::size_t number, const Block &here, const Range &range) {
        constexpr int kSeenCells = 5; // as far as nearly all of the disc's are
        for (std::size_t axis = 0; axis < 3; axis++) {
            for (int cell = range.first[axis]; cell <= range.last[axis]; cell++) {
                met_[axis][static_cast<std::size_t>(cell)].set(number);
            }
        }
        for (std::size_t other = 0; other < kBlocks; other++) {
            const std::optional<Block> &seen = blocks_[other];
            if (seen && distance(seen->cell, here.cell) <= kSeenCells) {
                seen_[number].set(other);
                seen_[other].set(number);
            }
        }
    }

    // The blocks that are met at a place in the cell
    Mask met_at(const Cell &cell) const {
        if (std::ranges::any_of(cell, [](int c) { return c < 0 || c >= static_cast<int>(kAxisCells); })) {
            return {};
        }
        return met_[0][static_cast<std::size_t>(cell[0])] & met_[1][static_cast<std::size_t>(cell[1])] & met_[2][static_cast<std::size_t>(cell[2])];
    }

    // The game has room for 256 blocks to be seen at a time: the furthest from a place with more are not seen there
    void leave_out_far() {
        constexpr std::size_t kMostSeen = 250;
        for (const Cell &cell : lived_in()) {
            const Mask met = met_at(cell);
            Mask together;
            for_each(met, [&](std::size_t block) { together |= seen_[block]; });
            if (together.count() <= kMostSeen) {
                continue;
            }
            std::vector<std::pair<int, std::size_t>> by_way;
            for_each(together, [&](std::size_t block) { by_way.emplace_back(blocks_[block] ? distance(blocks_[block]->cell, cell) : 0, block); });
            std::ranges::sort(by_way);
            Mask kept;
            for (std::size_t i = 0; i < kMostSeen; i++) {
                kept.set(by_way[i].second);
            }
            for_each(met, [&](std::size_t block) { seen_[block] &= kept; });
        }
    }

    template <typename Do> static void for_each(const Mask &mask, const Do &what) {
        for (std::size_t bit = 0; bit < kBlocks; bit++) {
            if (mask.test(bit)) {
                what(bit);
            }
        }
    }

private:
    bool is_block_at(const Cell &cell) const {
        return std::ranges::any_of(blocks_, [&cell](const std::optional<Block> &block) { return block && block->cell == cell; });
    }

    // The cells round the blocks: a place in any other has nothing under it
    std::set<Cell> lived_in() const {
        std::set<Cell> out;
        for (const std::optional<Block> &block : blocks_) {
            if (!block) {
                continue;
            }
            const auto [x, y, z] = block->cell;
            for (int i = 0; i < 27; i++) {
                out.insert({x - 1 + i % 3, y - 2 + i / 3 % 3, z - 1 + i / 9});
            }
        }
        return out;
    }

    Mask mask_at(std::size_t at) const {
        Mask out;
        for (std::size_t bit = 0; bit < kBlocks; bit++) {
            out.set(bit, (bytes_[at + bit / 8] >> (bit % 8) & 1) != 0);
        }
        return out;
    }
    void put_mask(std::size_t at, const Mask &mask) const {
        for (std::size_t byte = 0; byte < kMaskBytes; byte++) {
            unsigned value = 0;
            for (std::size_t bit = 0; bit < 8; bit++) {
                value |= mask.test(byte * 8 + bit) ? 1U << bit : 0U;
            }
            bytes_[at + byte] = static_cast<std::uint8_t>(value);
        }
    }

    std::vector<std::uint8_t> &bytes_;
    std::array<std::optional<Block>, kBlocks> blocks_;
    std::array<Mask, kBlocks> seen_;
    std::array<std::array<Mask, kAxisCells>, 3> met_;
};

// Whether the game has room for the points of all that is met where a block is, also while a step leads into the next cell
bool has_room_round(const Sight &sight, const Range &range, const std::vector<Part> &walked) {
    constexpr std::size_t kMostPoints = 271;
    constexpr std::array<Cell, 4> kSteps = {{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    for (int x = range.first[0] - 1; x <= range.last[0]; x++) {
        for (int y = range.first[1] - 1; y <= range.last[1]; y++) {
            for (int z = range.first[2] - 1; z <= range.last[2]; z++) {
                for (const Cell &step : kSteps) {
                    std::size_t points = 0;
                    Sight::for_each(sight.met_at({x, y, z}) | sight.met_at({x + step[0], y + step[1], z + step[2]}), [&](std::size_t block) {
                        const auto &met = sight.block(block);
                        points += met && met->part < walked.size() ? walked[met->part].point_count : 0;
                    });
                    if (points > kMostPoints) {
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

} // namespace

std::string map_problem(const MapFiles &map) {
    if (map.blocks.size() < kBlocksBytes) {
        return "its blocks are too short";
    }
    if (map.drawn.size() > kMostDrawnBytes || map.walked.size() > kMostWalkedBytes) {
        return "its models are too large";
    }
    const auto drawn = read_parts(map.drawn), walked = read_parts(map.walked);
    if (!drawn || !walked) {
        return "its models are damaged";
    }
    for (std::size_t block = 0; block < kBlocks; block++) {
        const std::uint8_t part = map.blocks[block * kBlockBytes];
        if (part >= drawn->size() || part >= walked->size()) { // (of the unused ones too: a mask may name them)
            return "a block is of a part that is not in its models";
        }
    }
    return "";
}

std::optional<AreaMap> AreaMap::open(const MapFiles &files) {
    if (!map_problem(files).empty()) {
        return std::nullopt;
    }
    AreaMap out;
    out.blocks_.assign(files.blocks.begin(), files.blocks.end());
    out.drawn_.assign(files.drawn.begin(), files.drawn.end());
    out.walked_.assign(files.walked.begin(), files.walked.end());
    return out;
}

int AreaMap::add_part(const AreaMap &from, int part) {
    const auto wanted = static_cast<std::size_t>(part);
    const auto their_drawn = read_parts(from.drawn_), their_walked = read_parts(from.walked_);
    if (part < 0 || !their_drawn || !their_walked || wanted >= their_drawn->size() || wanted >= their_walked->size()) {
        return -1;
    }
    std::vector<std::uint8_t> drawn = drawn_, walked = walked_;
    make_full(drawn);
    make_full(walked);
    const auto our_drawn = read_parts(drawn), our_walked = read_parts(walked);
    std::bitset<kMostParts> taken;
    for (std::size_t block = 0; block < kBlocks; block++) {
        taken.set(blocks_[block * kBlockBytes]);
    }
    std::size_t number = 0;
    const auto is_free = [&](std::size_t one) { return !taken.test(one) && (*our_drawn)[one].faces_bytes == 0 && (*our_walked)[one].faces_bytes == 0; };
    while (number < kMostParts && !is_free(number)) {
        number++;
    }
    if (number == kMostParts || drawn.size() + bytes_of((*their_drawn)[wanted]) > kMostDrawnBytes ||
        walked.size() + bytes_of((*their_walked)[wanted]) > kMostWalkedBytes) {
        return -1;
    }
    copy_part(drawn, number, from.drawn_, (*their_drawn)[wanted]);
    copy_part(walked, number, from.walked_, (*their_walked)[wanted]);
    drawn_ = std::move(drawn);
    walked_ = std::move(walked);
    return static_cast<int>(number);
}

std::vector<AreaMap::Face> AreaMap::drawn_faces(int number) const {
    constexpr std::size_t kDrawnKinds = 4;
    std::vector<Face> out;
    Reader file(drawn_);
    const auto part = number >= 0 && static_cast<std::uint32_t>(number) < file.number(8, 4) ? read_part(file, static_cast<std::size_t>(number)) : std::nullopt;
    std::size_t at = part ? part->faces : 0;
    for (std::size_t kind = 0; part && kind < kDrawnKinds; kind++) {
        for (std::uint32_t left = file.number(part->header + kFaceKinds[kind].count_at, 2); left > 0; left--, at += kFaceKinds[kind].bytes) {
            out.push_back({at, static_cast<int>(kFaceKinds[kind].points)});
        }
    }
    return out;
}

void AreaMap::put_blocks(Bytes blocks) { std::ranges::copy(blocks.first(std::min(blocks.size(), blocks_.size())), blocks_.begin()); }

std::vector<int> AreaMap::connect(Bytes before) {
    std::vector<int> out;
    const auto walked = read_parts(walked_);
    if (before.size() < kSeenAt || !walked) {
        return out;
    }
    Sight sight(blocks_);
    std::vector<std::size_t> changed;
    for (std::size_t block = 0; block < kBlocks; block++) {
        if (sight.block(block) != block_of(before, block)) {
            sight.forget(block);
            changed.push_back(block);
        }
    }
    if (changed.empty()) {
        return out;
    }
    std::map<std::size_t, Range> ranges;
    for (const std::size_t block : changed) {
        if (const auto &here = sight.block(block)) {
            Bounds bounds;
            take_part(bounds, walked_, here->part, here->turn);
            take_part(bounds, drawn_, here->part, here->turn);
            if (bounds.low[0] > bounds.high[0]) { // (the disc has blocks of nothing: other blocks are seen from there)
                constexpr double kHalf = 2048;
                bounds.take({-kHalf, 0, -kHalf}, 0, kHalf, 0);
                bounds.take({kHalf, 0, kHalf}, 0, kHalf, 0);
            }
            ranges.emplace(block, sight.range_of(*here, bounds));
            sight.put(block, *here, ranges.at(block));
        }
    }
    for (const auto &[block, range] : ranges) {
        if (!has_room_round(sight, range, *walked)) {
            sight.take_out(block);
            const auto at = blocks_.begin() + static_cast<std::ptrdiff_t>(block * kBlockBytes);
            std::ranges::copy(kNoBlock, at);
            out.push_back(static_cast<int>(block));
        }
    }
    sight.leave_out_far();
    sight.write();
    return out;
}

} // namespace port::area
