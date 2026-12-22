// port/mods/held_weapon.hpp with made-up models: the weapon's part is changed for the mod's, turned and put at the grip,
// the arm's parts are as they were, and damaged files are refused.
#include "../held_weapon.hpp"

#include "../model_parts.hpp"

#include <cstdio>

namespace {

using namespace port::mods;
using File = std::vector<std::uint8_t>;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void put16(File &to, int value) {
    to.push_back(static_cast<std::uint8_t>(value));
    to.push_back(static_cast<std::uint8_t>(value >> 8));
}
void put32(File &to, std::size_t value) {
    put16(to, static_cast<int>(value & 0xFFFF));
    put16(to, static_cast<int>(value >> 16));
}

struct Made {
    int triangles;
    std::vector<std::array<int, 3>> points, normals;
};

constexpr std::size_t kFaceBytes = 24;

// A file with a skeleton of `joints` (which is only bytes here) and these parts; part n's faces are bytes of n + 1
File file_of(int joints, const std::vector<Made> &parts) {
    constexpr std::size_t kSkeleton = 24 + 16;
    File out;
    put32(out, 0);
    put16(out, 1);
    put16(out, joints);
    put32(out, kSkeleton);
    out.resize(kSkeleton, 0x5A);
    put32(out, 65);
    put32(out, 0);
    put32(out, parts.size());
    std::size_t at = parts.size() * kPartHeader;
    for (const Made &part : parts) {
        const std::size_t faces = static_cast<std::size_t>(part.triangles) * kFaceBytes, points = part.points.size() * kPointBytes;
        for (const std::size_t word : {at + faces, part.points.size(), at + faces + points, part.normals.size(), at, static_cast<std::size_t>(part.triangles)}) {
            put32(out, word);
        }
        for (const int count : {0, part.triangles, 0, 0, 0, 0, 0, 0}) {
            put16(out, count);
        }
        at += faces + points + part.normals.size() * kPointBytes;
    }
    for (std::size_t number = 0; number < parts.size(); number++) {
        out.resize(out.size() + static_cast<std::size_t>(parts[number].triangles) * kFaceBytes, static_cast<std::uint8_t>(number + 1));
        for (const auto *list : {&parts[number].points, &parts[number].normals}) {
            for (const auto &[x, y, z] : *list) {
                for (const int value : {x, y, z, 0}) {
                    put16(out, value);
                }
            }
        }
    }
    return out;
}

// The first part, which a file made here always has
Part first_part(const File &file) {
    const auto model = read_model(file);
    CHECK(model && !model->parts.empty());
    return model && !model->parts.empty() ? model->parts[0] : Part{};
}

std::array<int, 3> triple(const File &file, std::size_t at) {
    const auto read = [&file](std::size_t from) { return static_cast<int>(static_cast<std::int16_t>(half_at(file, from))); };
    return {read(at), read(at + 2), read(at + 4)};
}

Made sword() { return {2, {{0, 0, 0}, {5, 5, 5}}, {{0, 0, 4096}}}; }
Made arm_part() { return {3, {{7, 8, 9}, {1, 2, 3}, {4, 5, 6}}, {{0, 4096, 0}, {1, 1, 1}}}; }
Made mine_part() { return {1, {{10, -1000, 30}, {0, 100, -20}, {1, 2, 3}, {4, 5, 6}}, {{4096, 0, 0}}}; }

void swaps() {
    const File hand = file_of(13, {sword(), arm_part(), arm_part()});
    const File made = with_weapon(hand, file_of(0, {mine_part()}));
    const auto model = read_model(made);
    CHECK(model && model->parts.size() == 3 && word_at(made, 0) == made.size());
    if (!model || model->parts.size() != 3) {
        return;
    }
    CHECK(std::equal(hand.begin() + 4, hand.begin() + 40, made.begin() + 4)); // (the skeleton)
    const Part &mine = model->parts[0];
    CHECK(mine.point_count == 4 && mine.normal_count == 1 && mine.faces_bytes == kFaceBytes && made[mine.faces] == 1);
    CHECK((triple(made, mine.points) == std::array{30, 727, -1000}) && (triple(made, mine.points + kPointBytes) == std::array{-20, 717, 100}));
    CHECK((triple(made, mine.normals) == std::array{0, 4096, 0})); // (turned, not moved)
    for (const std::size_t number : {1U, 2U}) {
        const Part &arm = model->parts[number];
        CHECK(arm.point_count == 3 && arm.normal_count == 2 && arm.faces_bytes == 3 * kFaceBytes && made[arm.faces] == number + 1);
        CHECK((triple(made, arm.points) == std::array{7, 8, 9}) && (triple(made, arm.normals + kPointBytes) == std::array{1, 1, 1}));
    }
    const File thrust = with_weapon(file_of(20, {sword(), arm_part()}), file_of(0, {mine_part()}));
    const File shield = with_weapon(file_of(12, {sword(), arm_part()}), file_of(0, {mine_part()})); // (mirrored)
    const Part held = first_part(shield);
    CHECK((triple(shield, held.points) == std::array{90, 667, -1000}) && (triple(shield, held.normals) == std::array{0, -4096, 0}));
    CHECK((triple(thrust, first_part(thrust).points) == std::array{-240, 719, -1000}));
}

void refuses() {
    const File hand = file_of(13, {sword(), arm_part()}), mine = file_of(0, {mine_part()});
    CHECK(with_weapon(file_of(0, {sword()}), mine).empty()); // (two-handed: the arms are in the one part)
    CHECK(with_weapon(hand, hand).empty() && with_weapon({}, mine).empty() && with_weapon(hand, {}).empty());
    for (std::size_t size = 0; size < mine.size(); size++) {
        CHECK(with_weapon(hand, std::span(mine).first(size)).empty());
    }
    for (std::size_t size = 0; size < hand.size(); size++) {
        CHECK(with_weapon(std::span(hand).first(size), mine).empty());
    }
    for (std::size_t at = 0; at < hand.size(); at++) { // (whatever a file says, nothing outside it is read)
        for (const std::uint8_t byte : {0xFF, 0x7F, 0x01}) {
            File wild = hand;
            wild[at] = byte;
            (void)with_weapon(wild, mine);
            wild = mine;
            wild[at % mine.size()] = byte;
            (void)with_weapon(hand, wild);
        }
    }
}

} // namespace

int main() {
    swaps();
    refuses();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
