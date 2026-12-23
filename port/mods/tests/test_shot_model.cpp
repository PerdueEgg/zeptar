// port/mods/shot_model.hpp with made-up models: the one that flies is changed for the mod's and the others stay, the glow is
// drawn nowhere, and files that are none are refused.
#include "../shot_model.hpp"

#include "../model_parts.hpp"

#include <array>
#include <cstdio>
#include <optional>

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

void put16(File &to, std::size_t value) {
    to.push_back(static_cast<std::uint8_t>(value));
    to.push_back(static_cast<std::uint8_t>(value >> 8));
}
void put32(File &to, std::size_t value) {
    put16(to, value & 0xFFFF);
    put16(to, value >> 16);
}

// A model file of `parts` parts without faces, whose points are all (value, value, value)
File model_of(std::size_t points, int value, std::size_t parts = 1) {
    File out;
    put32(out, 12 + kModelHeader + parts * (kPartHeader + points * kPointBytes));
    put32(out, 0);
    put32(out, 12);
    put32(out, 65);
    put32(out, 0);
    put32(out, parts);
    for (std::size_t part = 0; part < parts; part++) {
        const std::size_t at = parts * kPartHeader + part * points * kPointBytes;
        for (const std::size_t word : {at, points, at, std::size_t{0}, at, std::size_t{0}}) {
            put32(out, word);
        }
        out.resize(out.size() + 16);
    }
    for (std::size_t point = 0; point < parts * points; point++) {
        for (const int axis : {value, value, value, 0}) {
            put16(out, static_cast<std::size_t>(axis));
        }
    }
    return out;
}

File magic_of(const std::vector<File> &models) {
    File out;
    put32(out, models.size());
    for (const File &model : models) {
        out.insert(out.end(), model.begin(), model.end());
    }
    return out;
}

constexpr int kExplosive = 0, kFrozenHornet = 3;

void changes_what_flies() {
    const File mine = model_of(5, 9), one = model_of(2, 1), glow = model_of(4, 2, 3);
    CHECK(with_shot(magic_of({one, glow}), kFrozenHornet, mine) == magic_of({mine, glow}));
    CHECK(with_shot(magic_of({one, one, one, glow, one}), kExplosive, mine) == magic_of({one, one, one, glow, mine}));
}

void leaves_out_what_is_after() {
    const File one = model_of(2, 1), mine = model_of(5, 9);
    File filled = magic_of({one, one});
    filled.resize(2048);
    CHECK(with_shot(filled, kFrozenHornet, mine) == magic_of({mine, one}));
}

void ends_at_a_word() {
    File mine = model_of(5, 9), longer = mine;
    longer.resize(longer.size() + 2);
    mine.resize(mine.size() + 4);
    mine[0] = static_cast<std::uint8_t>(mine.size());
    const File next = model_of(2, 1);
    CHECK(with_shot(magic_of({next, next}), kFrozenHornet, longer) == magic_of({mine, next}));
}

void hides_the_glow() {
    const File one = model_of(2, 1), glow = model_of(4, 2, 3), none = model_of(4, 0, 3);
    CHECK(without_glow(magic_of({one, glow}), kFrozenHornet) == magic_of({one, none}));
    CHECK(without_glow(magic_of({one, one, one, glow, one}), kExplosive) == magic_of({one, one, one, none, one}));
    CHECK(without_glow(magic_of({one}), kFrozenHornet) == magic_of({one}));
}

void refuses() {
    const File one = model_of(2, 1), magic = magic_of({one, one});
    CHECK(with_shot(magic, kExplosive, one).empty()); // (it has five)
    CHECK(with_shot({}, kFrozenHornet, one).empty() && with_shot(magic, kFrozenHornet, {}).empty());
    CHECK(with_shot(magic, kFrozenHornet, model_of(0, 0, 0)).empty());
    for (std::size_t bytes = 0; bytes < one.size(); bytes++) { // (each cut short in turn: ASan sees what is read past it)
        const File cut(one.begin(), one.begin() + static_cast<std::ptrdiff_t>(bytes));
        CHECK(with_shot(magic, kFrozenHornet, cut).empty());
        const File less(magic.begin(), magic.begin() + static_cast<std::ptrdiff_t>(bytes));
        CHECK(with_shot(less, kFrozenHornet, one).empty());
        CHECK(without_glow(less, kFrozenHornet) == less);
    }
    File damaged = magic;
    damaged[4] = damaged[5] = damaged[6] = damaged[7] = 0xFF; // (the first's length)
    CHECK(with_shot(damaged, kFrozenHornet, one).empty() && without_glow(damaged, kFrozenHornet) == damaged);
}

} // namespace

int main() {
    changes_what_flies();
    leaves_out_what_is_after();
    ends_at_a_word();
    hides_the_glow();
    refuses();
    std::printf("shot model: %d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
