// port/mods/added_textures.hpp with made-up models: each face's corners are looked up the way the renderer does, and
// show the picture's own colours; damaged files, corners past the picture, and more pictures than there is room for.
#include "../added_textures.hpp"

#include <cstdio>

namespace {

using namespace port::mods;
using Bytes = std::vector<std::uint8_t>;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void put16(Bytes &to, unsigned value) {
    to.push_back(static_cast<std::uint8_t>(value));
    to.push_back(static_cast<std::uint8_t>(value >> 8));
}
void put32(Bytes &to, unsigned value) {
    put16(to, value & 0xFFFF);
    put16(to, value >> 16);
}
unsigned half(const Bytes &from, std::size_t at) { return from[at] | static_cast<unsigned>(from[at + 1]) << 8; }

// `width` by `height` pixels: pixel (x, y) is colour (x + y * 3 + seed) % 256, and colour c is c * 7 + seed
Bytes picture(int width, int height, int seed, unsigned y = 512) {
    Bytes out;
    put32(out, 0x10);
    put32(out, 9);
    put32(out, 12 + 512);
    for (const unsigned value : {0U, y, 256U, 1U}) {
        put16(out, value);
    }
    for (int c = 0; c < 256; c++) {
        put16(out, static_cast<unsigned>(c * 7 + seed));
    }
    put32(out, static_cast<unsigned>(12 + width * height));
    for (const unsigned value : {0U, y, static_cast<unsigned>(width / 2), static_cast<unsigned>(height)}) {
        put16(out, value);
    }
    for (int row = 0; row < height; row++) {
        for (int x = 0; x < width; x++) {
            out.push_back(static_cast<std::uint8_t>(x + row * 3 + seed));
        }
    }
    return out;
}

constexpr std::size_t kFaces = 12 + 12 + 40; // (file, model and part headers)

// One triangle of the kind with a normal a corner
Bytes triangle(const std::array<std::array<int, 2>, 3> &corners) {
    Bytes out;
    for (const unsigned value : {0U, 0U, 12U, 65U, 0U, 1U, 64U, 0U, 64U, 0U, 40U, 1U}) {
        put32(out, value);
    }
    for (const unsigned count : {0U, 1U, 0U, 0U, 0U, 0U, 0U, 0U}) {
        put16(out, count);
    }
    for (const auto &[u, v] : corners) {
        out.push_back(static_cast<std::uint8_t>(u));
        out.push_back(static_cast<std::uint8_t>(v));
        put16(out, 0x60); // (in the second: how it is mixed)
    }
    out.resize(kFaces + 24);
    return out;
}

// The colour of a corner, as the renderer's texel() finds it
unsigned colour_at(const AddedTextures &textures, const Bytes &model, std::size_t corner) {
    const unsigned clut = half(model, kFaces + 2), page = half(model, kFaces + 6);
    const unsigned u = model[kFaces + corner * 4], v = model[kFaces + corner * 4 + 1];
    CHECK((clut & 0x8000) != 0 && (page & 0x800) != 0 && ((page >> 7) & 3) == 1);
    const auto at = [&textures](unsigned x, unsigned y) { return textures.memory()[std::size_t{y} * 1024 + (x & 1023)]; };
    const unsigned both = at((page & 15) * 64 + u / 2, (page >> 12) * 512 + ((page >> 4) & 1) * 256 + v);
    return at((clut & 63) * 16 + ((both >> (u % 2 * 8)) & 255), (clut >> 6) & 511);
}

void shows_its_picture() {
    AddedTextures textures;
    constexpr std::array<std::array<int, 2>, 3> kCorners = {{{0, 0}, {127, 5}, {64, 127}}};
    std::vector<Bytes> models;
    constexpr int kFit = 495;
    for (int i = 0; i < kFit; i++) {
        models.push_back(triangle(kCorners));
        CHECK(textures.add(models.back(), picture(128, 128, i)).empty());
    }
    for (int i = 0; i < kFit; i++) { // (none is over another)
        for (std::size_t corner = 0; corner < 3; corner++) {
            const int pixel = (kCorners[corner][0] + kCorners[corner][1] * 3 + i) & 255;
            CHECK(colour_at(textures, models[static_cast<std::size_t>(i)], corner) == static_cast<unsigned>(pixel * 7 + i));
        }
        CHECK((half(models[static_cast<std::size_t>(i)], kFaces + 6) & 0x60) == 0x60);
    }
    Bytes small = triangle({{{0, 0}, {63, 5}, {4, 63}}});
    CHECK(textures.add(small, picture(64, 64, 9)).empty()); // (in what is left)
    Bytes last = triangle(kCorners);
    const Bytes before = last;
    CHECK(!textures.add(last, picture(128, 128, kFit)).empty() && last == before);
    CHECK(textures.add(last, picture(128, 128, 0)).empty() && last == models.front()); // (one that is there: the same place)
    CHECK(colour_at(textures, small, 1) == ((63 + 15 + 9) & 255) * 7 + 9);
}

// Pictures as the disc's items have them: 128x32, wherever they say they lie
void many_small() {
    AddedTextures textures;
    constexpr int kFit = 1820;
    for (int i = 0; i < kFit; i++) {
        Bytes model = triangle({{{0, 0}, {127, 5}, {64, 31}}});
        Bytes disc_style = picture(128, 32, i);
        disc_style[8 + 6] = disc_style[8 + 7] = 0;
        CHECK(!AddedTextures::asks(disc_style) && AddedTextures::make_ask(disc_style) && AddedTextures::asks(disc_style));
        CHECK(textures.add(model, disc_style).empty());
        CHECK(colour_at(textures, model, 1) == static_cast<unsigned>(((127 + 15 + i) & 255) * 7 + i));
    }
    Bytes last = triangle({{{0, 0}, {127, 5}, {64, 31}}});
    CHECK(!textures.add(last, picture(128, 32, kFit)).empty());
    Bytes damaged = picture(128, 32, 0);
    damaged.resize(damaged.size() - 1);
    const Bytes before = damaged;
    CHECK(!AddedTextures::make_ask(damaged) && damaged == before && !AddedTextures::make_ask({}));
}

void large_ones() {
    AddedTextures textures;
    constexpr int kFit = 120;
    for (int i = 0; i < kFit; i++) {
        Bytes model = triangle({{{255, 255}, {0, 255}, {255, 0}}});
        CHECK(textures.add(model, picture(256, 256, i)).empty());
        CHECK(colour_at(textures, model, 0) == static_cast<unsigned>(((255 + 255 * 3 + i) & 255) * 7 + i));
    }
    Bytes model = triangle({{{0, 0}, {1, 0}, {0, 1}}});
    CHECK(!textures.add(model, picture(256, 256, kFit)).empty());
    CHECK(textures.add(model, picture(256, 256, 0)).empty()); // (the first of them again)
}

// Two pictures as a creature of the disc's has them: one of 256 colours, and one of 16 at the next page's left
Bytes creature_pictures() {
    Bytes out = picture(128, 224, 5);
    const auto lie = [&out](std::size_t block, unsigned x, unsigned y) {
        out[block + 4] = static_cast<std::uint8_t>(x);
        out[block + 5] = static_cast<std::uint8_t>(x >> 8);
        out[block + 6] = static_cast<std::uint8_t>(y);
        out[block + 7] = static_cast<std::uint8_t>(y >> 8);
    };
    lie(8, 256, 480);
    lie(8 + 12 + 512, 320, 256);
    put32(out, 0x10);
    put32(out, 8);
    put32(out, 12 + 32);
    for (const unsigned value : {16U, 483U, 16U, 1U}) {
        put16(out, value);
    }
    for (unsigned c = 0; c < 16; c++) {
        put16(out, 0x4000 + c);
    }
    put32(out, 12 + 8);
    for (const unsigned value : {384U, 256U, 4U, 1U}) {
        put16(out, value);
    }
    for (const unsigned four : {0x3210U, 0x7654U, 0xBA98U, 0xFEDCU}) {
        put16(out, four);
    }
    return out;
}

void set_half(Bytes &to, std::size_t at, unsigned value) {
    to[at] = static_cast<std::uint8_t>(value);
    to[at + 1] = static_cast<std::uint8_t>(value >> 8);
}

void creatures_of_the_disc() {
    const Bytes pictures = creature_pictures();
    Bytes first = triangle({{{0, 0}, {127, 5}, {64, 200}}}), second = triangle({{{0, 0}, {13, 0}, {15, 0}}});
    set_half(first, kFaces + 2, 480 << 6 | 256 / 16);
    set_half(first, kFaces + 6, 0x80 | 0x20 | 1 << 4 | 320 / 64);
    set_half(second, kFaces + 2, 483 << 6 | 16 / 16);
    set_half(second, kFaces + 6, 1 << 4 | 384 / 64);
    const Bytes first_was = first, second_was = second;

    AddedTextures textures;
    std::array<std::span<std::uint8_t>, 2> models = {first, second};
    CHECK(textures.add_creature(models, pictures).empty());
    CHECK(colour_at(textures, first, 1) == ((127 + 15 + 5) & 255) * 7 + 5 && colour_at(textures, first, 2) == ((64 + 600 + 5) & 255) * 7 + 5);
    CHECK((half(first, kFaces + 6) & 0x60) == 0x20);
    const unsigned page = half(second, kFaces + 6), palette = half(second, kFaces + 2);
    const std::size_t row = std::size_t{page >> 12} * 512 + (page >> 4 & 1) * 256 + second[kFaces + 5];
    const unsigned four = textures.memory()[row * 1024 + (page & 15) * 64 + second[kFaces + 4] / 4];
    CHECK((page & 0x880) == 0x800 && four == 0xFEDC);
    CHECK(textures.memory()[std::size_t{palette >> 6 & 511} * 1024 + (palette & 63) * 16 + 13] == 0x400D);

    Bytes again = first_was;
    std::array<std::span<std::uint8_t>, 2> one = {again, {}};
    CHECK(textures.add_creature(one, pictures).empty() && again == first); // (its pictures are there: the same place)
    Bytes past = second_was;
    past[kFaces + 5] = 230; // (under the pictures)
    const Bytes past_was = past;
    one[0] = past;
    CHECK(!textures.add_creature(one, pictures).empty() && past == past_was);
    for (std::size_t size = 0; size < pictures.size(); size += 13) {
        Bytes whole = second_was;
        one[0] = whole;
        (void)textures.add_creature(one, std::span(pictures).first(size));
    }
}

void refuses() {
    const Bytes good = picture(128, 128, 0);
    CHECK(AddedTextures::asks(good) && !AddedTextures::asks(picture(128, 128, 0, 256)) && !AddedTextures::asks({}));
    AddedTextures textures;
    Bytes past = triangle({{{0, 0}, {128, 0}, {0, 0}}});
    CHECK(!textures.add(past, good).empty());
    const Bytes whole = triangle({{{0, 0}, {1, 0}, {0, 1}}});
    for (std::size_t size = 0; size < whole.size(); size++) {
        Bytes cut(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size));
        CHECK(!textures.add(cut, good).empty());
    }
    for (std::size_t size = 0; size < good.size(); size += 7) {
        CHECK(!AddedTextures::asks(std::span(good).first(size)));
    }
    for (std::size_t at = 0; at < kFaces; at++) { // (whatever a header says, nothing outside is touched)
        Bytes wild = whole;
        wild[at] = 0xFF;
        (void)textures.add(wild, good);
    }
}

} // namespace

int main() {
    many_small();
    shows_its_picture();
    large_ones();
    creatures_of_the_disc();
    refuses();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
