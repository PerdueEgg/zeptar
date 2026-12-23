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
    const auto at = [&textures](unsigned x, unsigned y) { return textures.memory()[std::size_t{y & 511} * 1024 + (x & 1023)]; };
    const unsigned both = at((page & 15) * 64 + u / 2, ((page >> 4) & 1) * 256 + v);
    return at((clut & 63) * 16 + ((both >> (u % 2 * 8)) & 255), (clut >> 6) & 511);
}

void shows_its_picture() {
    AddedTextures textures;
    constexpr std::array<std::array<int, 2>, 3> kCorners = {{{0, 0}, {127, 5}, {64, 127}}};
    std::vector<Bytes> models;
    constexpr int kFit = 48;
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
    Bytes last = triangle(kCorners);
    const Bytes before = last;
    CHECK(!textures.add(last, picture(128, 128, kFit)).empty() && last == before);
    CHECK(textures.add(last, picture(128, 128, 0)).empty() && last == models.front()); // (one that is there: the same place)
    Bytes small = triangle({{{0, 0}, {63, 5}, {4, 63}}});
    CHECK(textures.add(small, picture(64, 64, 9)).empty()); // (under them is a row of small ones)
    CHECK(colour_at(textures, small, 1) == ((63 + 15 + 9) & 255) * 7 + 9);
}

// Pictures as the disc's items have them: 128x32, wherever they say they lie
void many_small() {
    AddedTextures textures;
    constexpr int kFit = 224;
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
    for (int i = 0; i < 8; i++) {
        Bytes model = triangle({{{255, 255}, {0, 255}, {255, 0}}});
        CHECK(textures.add(model, picture(256, 256, i)).empty());
        CHECK(colour_at(textures, model, 0) == static_cast<unsigned>(((255 + 255 * 3 + i) & 255) * 7 + i));
    }
    Bytes model = triangle({{{0, 0}, {1, 0}, {0, 1}}});
    CHECK(!textures.add(model, picture(256, 256, 8)).empty());
    CHECK(textures.add(model, picture(256, 256, 0)).empty()); // (the first of them again)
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
    refuses();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
