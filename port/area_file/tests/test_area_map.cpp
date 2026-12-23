// port/area_file/area_map.hpp: parts taken from another map, and blocks met and seen where they are put. With a disc (its cue
// sheet as the argument), what is worked out for the blocks of all its areas is held against what it has for them.
#include "../area_map.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include <port/disc.h>
#include <port/disc_files.h>
#include <port/host.h>

#include "../area_changes.hpp"
#include "../area_file.hpp"
#include "../new_area.hpp"

extern "C" void port_log(const char *, ...) {} // (the program's: port/platform/main.c)

namespace {

using namespace port::area;
using Bytes = std::vector<std::uint8_t>;

constexpr std::size_t kBlockBytes = 12, kSeenAt = 512 * kBlockBytes, kMetAt = kSeenAt + 512 * 64, kBlocksBytes = kMetAt + 384 * 64;
constexpr int kHalf = 2048;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void put(Bytes &to, unsigned value, int bytes) {
    for (int i = 0; i < bytes; i++) {
        to.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
}

// A model of one part, a square floor, with `spare` points no face uses
Bytes floor_model(bool is_walked, int spare = 0) {
    constexpr unsigned kHeader = 40;
    const unsigned face = is_walked ? 16 : 28, points = 4 + static_cast<unsigned>(spare);
    Bytes out;
    for (const unsigned word : {65U, 0U, 1U, kHeader + face, points, kHeader + face + points * 8, 1U, kHeader, 0U}) {
        put(out, word, 4);
    }
    for (int count = 0; count < 8; count++) { // (the second: drawn faces of four corners; the seventh: walked ones)
        put(out, count == (is_walked ? 6 : 2) ? 1 : 0, 2);
    }
    if (is_walked) {
        for (const unsigned half : {0U, 1U, 0U, 0U, 8U, 16U, 24U, 0U}) {
            put(out, half, 2);
        }
    } else {
        for (const unsigned half : {0U, 0x40U, 0U, 0x85U, 0U, 0U, 0U, 0U, 0U, 0U, 8U, 16U, 24U, 0U}) {
            put(out, half, 2);
        }
    }
    for (unsigned i = 0; i < points; i++) {
        put(out, static_cast<unsigned>(i % 2 == 0 ? -kHalf : kHalf), 2);
        put(out, 0, 2);
        put(out, static_cast<unsigned>(i % 4 < 2 ? -kHalf : kHalf), 2);
        put(out, 0, 2);
    }
    for (const unsigned half : {0U, 0xF000U, 0U, 0U}) {
        put(out, half, 2);
    }
    put(out, 0, 4);
    return out;
}

Bytes no_blocks() {
    Bytes out(kBlocksBytes, 0);
    for (std::size_t block = 0; block < 512; block++) {
        std::ranges::copy(kNoBlock, out.begin() + static_cast<std::ptrdiff_t>(block * kBlockBytes));
    }
    return out;
}

void put_block(Bytes &blocks, std::size_t block, int part, std::array<int, 3> cell) {
    const std::array<int, kBlockBytes> record = {part, 0, 0, 0, 0, 0, 0, 255, cell[0], cell[1], cell[2], 128};
    std::ranges::transform(record, blocks.begin() + static_cast<std::ptrdiff_t>(block * kBlockBytes), [](int one) { return static_cast<std::uint8_t>(one); });
}

bool sees(std::span<const std::uint8_t> blocks, std::size_t from, std::size_t to) { return (blocks[kSeenAt + from * 64 + to / 8] >> (to % 8) & 1) != 0; }
bool meets(std::span<const std::uint8_t> blocks, std::array<int, 3> cell, std::size_t block) {
    for (std::size_t axis = 0; axis < 3; axis++) {
        if ((blocks[kMetAt + (axis * 128 + static_cast<std::size_t>(cell[axis])) * 64 + block / 8] >> (block % 8) & 1) == 0) {
            return false;
        }
    }
    return true;
}

void connecting() {
    const Bytes drawn = floor_model(false), walked = floor_model(true), none = no_blocks();
    Bytes blocks = none;
    put_block(blocks, 0, 0, {64, 64, 64});
    put_block(blocks, 7, 0, {66, 64, 64});
    put_block(blocks, 511, 0, {100, 64, 64});
    CHECK(map_problem({blocks, drawn, walked}).empty());
    auto map = AreaMap::open({blocks, drawn, walked});
    CHECK(map && map->connect(none).empty());
    if (!map) {
        return;
    }
    auto now = map->files().blocks;
    CHECK(meets(now, {63, 63, 63}, 0) && meets(now, {64, 63, 64}, 0) && !meets(now, {65, 63, 64}, 0) && !meets(now, {62, 63, 64}, 0));
    CHECK(meets(now, {63, 60, 64}, 0) && !meets(now, {63, 65, 64}, 0)); // (who falls from high over it is still in the map)
    CHECK(sees(now, 0, 7) && sees(now, 7, 0) && sees(now, 0, 0) && !sees(now, 0, 511) && sees(now, 511, 511));
    const Bytes before(now.begin(), now.end());
    CHECK(map->connect(before).empty() && std::ranges::equal(map->files().blocks, before)); // (nothing is other: nothing changes)
    Bytes moved = before;
    put_block(moved, 0, 0, {99, 64, 64});
    std::ranges::copy(kNoBlock, moved.begin() + 7 * static_cast<std::ptrdiff_t>(kBlockBytes));
    map->put_blocks(moved);
    CHECK(map->connect(before).empty());
    now = map->files().blocks;
    CHECK(!meets(now, {64, 63, 64}, 0) && meets(now, {98, 63, 64}, 0) && sees(now, 0, 511) && !sees(now, 0, 7) && !meets(now, {66, 63, 64}, 7));
}

void empty() {
    const auto files = empty_map();
    CHECK(map_problem({files[0], files[1], files[2]}).empty());
    auto map = AreaMap::open({files[0], files[1], files[2]});
    const auto other = AreaMap::open({no_blocks(), floor_model(false), floor_model(true)});
    CHECK(map && other && map->add_part(*other, 0) == 1);
    CHECK(files[0].size() == kBlocksBytes + 4 && files[3].size() == 20);
}

void too_much() {
    const Bytes drawn = floor_model(false), walked = floor_model(true, 96), none = no_blocks();
    Bytes blocks = none;
    for (std::size_t block = 0; block < 4; block++) { // (of 100 points each, and there is room for 271)
        put_block(blocks, block, 0, {64, 64, 64 + 9 * (block == 3 ? 1 : 0)});
    }
    auto map = AreaMap::open({blocks, drawn, walked});
    CHECK(map && map->connect(none) == std::vector<int>{0} && map->files().blocks[8] == 0xFF && !meets(map->files().blocks, {64, 63, 64}, 0));
    blocks = none;
    for (std::size_t block = 0; block < 300; block++) {
        put_block(blocks, block, 0, {60 + static_cast<int>(block % 10), 64 + static_cast<int>(block / 100) * 3, 60 + static_cast<int>(block / 10 % 10)});
    }
    map = AreaMap::open({blocks, drawn, floor_model(true)});
    CHECK(map && map->connect(none).empty());
    for (std::size_t from = 0; map && from < 300; from++) {
        int seen = 0;
        for (std::size_t to = 0; to < 512; to++) {
            seen += sees(map->files().blocks, from, to) ? 1 : 0;
        }
        CHECK(seen > 20 && seen <= 250 && sees(map->files().blocks, from, from));
    }
}

void taking_parts() {
    const Bytes drawn = floor_model(false), walked = floor_model(true), blocks = no_blocks();
    const Bytes other_drawn = floor_model(false, 3), other_walked = floor_model(true, 5);
    auto map = AreaMap::open({blocks, drawn, walked});
    const auto other = AreaMap::open({blocks, other_drawn, other_walked});
    CHECK(map && other);
    if (!map || !other) {
        return;
    }
    CHECK(map->add_part(*other, 1) == -1 && map->add_part(*other, -1) == -1);
    int last = 0;
    for (int part = 1; part < 256; part++) {
        last = map->add_part(*other, 0);
        CHECK(last == part);
    }
    CHECK(map->add_part(*other, 0) == -1 && map_problem(map->files()).empty());
    CHECK(map->drawn_faces(0).size() == 1 && map->drawn_faces(last).size() == 1 && map->drawn_faces(256).empty() && map->drawn_faces(-1).empty());
    const auto ours = map->drawn_faces(last)[0], theirs = other->drawn_faces(0)[0];
    CHECK(ours.corners == 4 && ours.at > theirs.at && std::ranges::equal(map->files().drawn.subspan(ours.at, 28), other->files().drawn.subspan(theirs.at, 28)));
}

// What a mod's file says of blocks
void changing() {
    const List &list = *find_list("blocks"), &creatures = *find_list("creatures");
    Bytes blocks = no_blocks();
    put_block(blocks, 3, 0, {64, 64, 64});
    put_block(blocks, 4, 2, {65, 64, 64});
    const auto disc = Area::open(blocks, empty_tables(), {});
    CHECK(disc.has_value());
    if (!disc) {
        return;
    }
    const auto apply = [&disc](Area &area, std::string_view json) {
        const auto other = [&disc](int number) { return number == 5 ? disc : std::nullopt; };
        const auto piece = [&disc](std::string_view name) { return name == "pieces/hall" ? disc : std::nullopt; };
        return apply_changes(area, {*disc, other, piece}, {}, json);
    };
    Area area = *disc;
    Changed made = apply(area, R"({"format": 1, "removed": {"blocks": [3]}, "added": {
        "blocks": [{"copy_of": 4, "position": [270336, 262144, 262144], "turn": 3}, {"copy_of": 4, "from_area": 5, "position": [274432, 262272, 262144]}],
        "creatures": [{"type": 1, "position": [274432, 262272, 262144]}]},
        "pieces": [{"files": "pieces/hall", "position": [327680, 262144, 262144]}]})");
    CHECK(made.problems.empty() && made.brought.size() == 3);
    CHECK(made.brought.size() == 3 && made.brought[0].area == 5 && made.brought[0].part == 2 && made.brought[1].piece == "pieces/hall" && made.brought[2].part == 2);
    CHECK(area.position(list, 0) == (Position{270336, 262144, 262144}) && area.get(list, 0, *find_field(list, "turn")) == 3);
    CHECK(made.brought.size() == 3 && area.position(list, made.brought[2].block) == (Position{331776, 262144, 262144}));
    CHECK(!area.is_free(creatures, creatures.added_from) && area.position(creatures, creatures.added_from) == (Position{274432, 262272, 262144}));
    Area emptied = area;
    made = apply(emptied, R"({"format": 1, "removed": {"blocks": [0, 1, 2]}})"); // (the creature's floor with them)
    CHECK(made.problems.size() == 1 && emptied.is_free(creatures, creatures.added_from));
    area = *disc;
    made = apply(area, R"({"format": 1, "removed": {"blocks": [512, -1]}, "added": {"blocks": [{"position": [1, 1, 1]}, {"copy_of": 9},
        {"copy_of": 3, "from_area": 6}, {"copy_of": 9, "from_area": 5}]},
        "pieces": [{"files": "pieces/none", "position": [1, 1, 1]}, {"files": "pieces/hall"}, {"files": "pieces/hall", "position": [1000000, 0, 0]}, 7]})");
    CHECK(made.problems.size() == 10 && made.brought.empty() && area.bytes(File::blocks) == disc->bytes(File::blocks));
}

Bytes disc_file(int member) {
    std::size_t size = 0;
    const std::unique_ptr<unsigned char, void (*)(void *)> bytes(port_disc_read_member("COM/FDAT.T", member, &size), std::free);
    return {bytes.get(), bytes.get() + size};
}

void of_the_disc(const char *path) {
    CHECK(port_disc_open(path) == 0);
    int areas = 0, met = 0, met_too = 0, left_out = 0;
    for (int number = 0; number < kAreas; number++) {
        const Bytes blocks = disc_file(number * 10 + 1), drawn = disc_file(number * 10 + 4), walked = disc_file(number * 10 + 5);
        if (blocks.empty()) {
            continue;
        }
        areas++;
        auto map = AreaMap::open({blocks, drawn, walked});
        CHECK(map.has_value());
        left_out += map ? static_cast<int>(map->connect(no_blocks()).size()) : 0;
        for (std::size_t block = 0; map && block < 512; block++) {
            const std::uint8_t *record = &blocks[block * kBlockBytes];
            // (blocks of nothing, and those with a ceiling alone, are there to see others from, further than round them)
            const bool has_shape = record[8] != 0xFF && !map->drawn_faces(record[0]).empty();
            for (int i = 0; has_shape && i < 75; i++) {
                const std::array<int, 3> cell = {record[8] - 2 + i % 5, record[9] - 2 + i / 25, record[10] - 2 + i / 5 % 5};
                const bool is_met = std::ranges::all_of(cell, [](int one) { return one >= 0 && one < 128; }) && meets(blocks, cell, block);
                met += is_met ? 1 : 0;
                met_too += is_met && meets(map->files().blocks, cell, block) ? 1 : 0;
            }
        }
    }
    std::printf("%d areas: of %d cells where a block is met, %d are found; %d blocks left out\n", areas, met, met_too, left_out);
    // (the rest are a cell more over or under some, where nobody can be who stands on them; the two are where the disc's are
    // met in fewer cells than theirs would be)
    CHECK(areas == 36 && met_too >= met * 9 / 10 && left_out <= 2);
}

} // namespace

int main(int argc, char **argv) {
    connecting();
    empty();
    too_much();
    taking_parts();
    changing();
    if (argc > 1) {
        of_the_disc(argv[1]);
    }
    std::printf("%s\n", failures == 0 ? "area map: ok" : "area map: FAILED");
    return failures == 0 ? 0 : 1;
}
