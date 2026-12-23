// port/mods/new_magic.hpp, tim_colours.hpp and the magic in kept_items.hpp: numbers given by name, copies of copies, the
// files that can be used, what a ring gives, and what a save keeps when the numbers are others at the next start.
#include "../kept_items.hpp"
#include "../new_items.hpp"
#include "../new_magic.hpp"

#include <port/host.h>

#include <algorithm>
#include <cstdio>

void port_log(const char * /*format*/, ...) {}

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

void put_half(Bytes &out, unsigned value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
}

void put_word(Bytes &out, unsigned value) {
    put_half(out, value & 0xFFFF);
    put_half(out, value >> 16);
}

void put_block(Bytes &out, const std::array<unsigned, 4> &where, const std::vector<unsigned> &halves) {
    put_word(out, static_cast<unsigned>(12 + halves.size() * 2));
    for (const unsigned at : where) {
        put_half(out, at);
    }
    for (const unsigned half : halves) {
        put_half(out, half);
    }
}

// A picture of 8 by 1 dots with a palette of 16, at a hand's place unless told
Bytes picture(unsigned x = 768, unsigned y = 256, unsigned palette_y = 502) {
    Bytes out;
    put_word(out, 0x10);
    put_word(out, 8);
    std::vector<unsigned> colours(16, 0);
    colours[1] = 0x7FFF;
    colours[2] = 0x801F; // (red, blended)
    colours[3] = 0x0001;
    colours[4] = 0x8000;
    put_block(out, {256, palette_y, 16, 1}, colours);
    put_block(out, {x, y, 2, 1}, {0x4321, 0x0001});
    return out;
}

unsigned half_of(const Bytes &in, std::size_t at) { return in[at] | static_cast<unsigned>(in[at + 1]) << 8; }

void colours() {
    CHECK((colour_from("#40c0Ff") == Colour{0x40, 0xC0, 0xFF}));
    for (const char *wrong : {"", "#", "40c0ff", "#40c0f", "#40c0fff", "#40c0fg", "#-0c0ff", "blue"}) {
        CHECK(!colour_from(wrong));
    }
    constexpr std::size_t kPalette = 20;
    Bytes two = picture();
    const Bytes second = picture();
    two.insert(two.end(), second.begin(), second.end());
    const Bytes before = two;
    tint_pictures(two, {0, 0, 255});
    for (const std::size_t start : {std::size_t{0}, second.size()}) {
        CHECK(half_of(two, start + kPalette) == 0 && half_of(two, start + kPalette + 2) == 0x7C00);
        CHECK(half_of(two, start + kPalette + 4) == 0xFC00 && half_of(two, start + kPalette + 6) == 0x0400);
        CHECK(half_of(two, start + kPalette + 8) == 0x8000 && half_of(two, start + second.size() - 4) == 0x4321);
    }
    Bytes dark = picture();
    tint_pictures(dark, {1, 1, 1});
    CHECK(half_of(dark, kPalette + 2) == 0x0421); // (nearly black, not see-through)
    for (std::size_t size = 0; size < before.size(); size++) { // (cut short anywhere)
        Bytes cut(before.begin(), before.begin() + static_cast<std::ptrdiff_t>(size));
        tint_pictures(cut, {9, 9, 9});
        CHECK(cut.size() == size);
    }
}

void files() {
    NewMagics magics;
    CHECK(magics.add("a", "frost", "1").empty());
    CHECK(magics.set_file(256, PORT_MAGIC_PICTURES, picture()).empty() && !magics.set_file(257, PORT_MAGIC_PICTURES, picture()).empty());
    for (const Bytes &wrong : {Bytes{}, Bytes(40), picture(704), picture(831), picture(768, 512), picture(768, 256, 501), picture(768, 256, 506)}) {
        CHECK(!magics.set_file(256, PORT_MAGIC_PICTURES, wrong).empty());
    }
    Bytes model;
    put_word(model, 2);
    put_word(model, 8);
    put_word(model, 0);
    put_word(model, 4);
    CHECK(magics.set_file(256, PORT_MAGIC_MODEL, model).empty());
    for (std::size_t size = 0; size < model.size(); size++) {
        CHECK(!magics.set_file(256, PORT_MAGIC_MODEL, Bytes(model.begin(), model.begin() + static_cast<std::ptrdiff_t>(size))).empty());
    }
    model[0] = 9;
    CHECK(!magics.set_file(256, PORT_MAGIC_MODEL, model).empty() && !magics.set_file(256, PORT_MAGIC_MODEL, Bytes(0x4001)).empty());
    Bytes sounds(4096);
    CHECK(!magics.set_file(256, PORT_MAGIC_SOUNDS, sounds).empty());
    const std::string_view bank = "pBAV";
    std::ranges::copy(bank, sounds.begin());
    CHECK(magics.set_file(256, PORT_MAGIC_SOUNDS, sounds).empty());
    sounds.push_back(0);
    CHECK(!magics.set_file(256, PORT_MAGIC_SOUNDS, sounds).empty());
    CHECK(magics.set_file(256, PORT_MAGIC_ICON, picture(0, 0, 0)).empty() && !magics.set_file(256, PORT_MAGIC_ICON, Bytes(9)).empty());
    CHECK(magics.find(256)->files[PORT_MAGIC_SOUNDS].size() == 4096);
}

void numbers() {
    NewMagics magics;
    CHECK(magics.limit() == 18 && magics.number_of("a", "17") == 17 && magics.number_of("a", "18") == -1);
    CHECK(magics.add("a", "frost", "1").empty() && magics.add("a", "rime", "frost").empty() && magics.add("b", "frost", "a/rime").empty());
    CHECK(!magics.add("a", "frost", "1").empty() && !magics.add("a", "Frost", "1").empty());
    for (const char *wrong : {"2", "17", "18", "255", "-1", "nothing", ""}) { // (every third of the disc's is empty)
        CHECK(!magics.add("a", "other", wrong).empty());
    }
    CHECK(magics.limit() == 259 && magics.number_of("b", "frost") == 258 && magics.number_of("", "a/frost") == 256);
    CHECK(magics.find(258)->like == 1 && magics.find(255) == nullptr && magics.find(259) == nullptr);
    for (int i = 259; i < PORT_MAGIC_ROOM; i++) {
        CHECK(magics.add("c", "n" + std::to_string(i), "0").empty());
    }
    CHECK(magics.limit() == PORT_MAGIC_ROOM && !magics.add("c", "last", "0").empty());
}

void copies_and_texts() {
    NewMagics magics;
    magics.add("a", "frost", "1");
    magics.add("a", "rime", "frost");
    CHECK(magics.set_text(256, PORT_ITEM_NAME, "Ab").empty() && magics.set_text(256, PORT_ITEM_DESCRIPTION, "Cold, it is.").empty());
    CHECK(magics.set_text(257, PORT_ITEM_NAME, "B").empty() && !magics.set_text(255, PORT_ITEM_NAME, "B").empty());
    CHECK(!magics.set_text(256, PORT_ITEM_NAME, "a name that is far longer than there is room for").empty());
    CHECK(magics.set_file(256, PORT_MAGIC_PICTURES, picture()).empty());
    magics.find(256)->tint = Colour{1, 2, 3};
    magics.find(256)->shot = {{1, 2}, {3}};
    magics.find(256)->glows = false;
    magics.copy(256, 257);
    magics.copy(3, 257);
    const NewMagic &rime = *magics.find(257);
    CHECK((rime.codes[PORT_ITEM_NAME][PORT_ITEM_FONT_SMALL] == std::vector<std::uint16_t>{34, 0xFFFF}));
    CHECK((rime.codes[PORT_ITEM_NAME][PORT_ITEM_FONT_WIDE] == std::vector<std::uint16_t>{24, 0xFFFF}));
    CHECK(rime.texts[PORT_ITEM_DESCRIPTION] == "Cold, it is." && !rime.codes[PORT_ITEM_DESCRIPTION][PORT_ITEM_FONT_WIDE].empty());
    CHECK(rime.files[PORT_MAGIC_PICTURES] == picture() && rime.tint == Colour({1, 2, 3}));
    CHECK(rime.shot.model.size() == 2 && rime.shot.picture.size() == 1 && rime.glows == false);
}

void asked() {
    new_items().forget();
    new_magic().forget();
    CHECK(port_magic_limit() == PORT_MAGIC_DISC && port_magic_is_new(256) == 0 && port_magic_like(4) == 4);
    new_magic().add("a", "frost", "4");
    CHECK(port_magic_has_own_shot(256) == 0 && port_magic_has_own_shot(4) == 0);
    new_magic().find(256)->shot = {{1}, {2}};
    CHECK(port_magic_has_own_shot(256) == 1);
    CHECK(port_magic_is_new(256) == 1 && port_magic_is_new(0xFFFF) == 0 && port_magic_like(256) == 4 && port_magic_like(0xFFFF) == 0xFFFF);
    CHECK(port_magic_key(256) == std::string_view("a/frost") && port_magic_key(4) == nullptr);
    CHECK(port_magic_number("a/frost") == 256 && port_magic_number("3") == 3 && port_magic_number("frost") == -1);
    CHECK(port_magic_file(4, PORT_MAGIC_MODEL) == 756 && port_magic_file(256, PORT_MAGIC_SOUNDS) == 758);
    CHECK(port_magic_file(256, PORT_MAGIC_WORDS) == 999 && port_magic_file(256, PORT_MAGIC_ICON) == 981);
    new_magic().find(256)->members[PORT_MAGIC_ICON] = 2000;
    CHECK(port_magic_file(256, PORT_MAGIC_ICON) == 2000 && port_magic_file(4, PORT_MAGIC_ICON) == 981);
    CHECK(port_magic_text(256, PORT_ITEM_NAME, PORT_ITEM_FONT_WIDE) == nullptr);
}

void rings() {
    std::array<unsigned short, PORT_MAGIC_OF_RING> out{};
    new_items().add("a", "band", "200");
    new_items().add("a", "plain", "200");
    CHECK(port_magic_of_ring(200, out.data()) == 0 && port_magic_of_ring(0xFFFF, out.data()) == 0);
    new_magic().teach(200, {256});
    CHECK(port_magic_of_ring(200, out.data()) == 1 && out[0] == 256);
    CHECK(port_magic_of_ring(320, out.data()) == 1 && port_magic_of_ring(201, out.data()) == 0); // (as its like)
    new_items().find(321)->spells = 1;
    new_magic().teach(321, {});
    CHECK(port_magic_of_ring(321, out.data()) == 0);
    new_magic().teach(321, std::vector<int>(20, 256));
    CHECK(port_magic_of_ring(321, out.data()) == PORT_MAGIC_OF_RING);
}

void saves() {
    take_items("");
    const PortKeptItem worn = {PORT_KEPT_MAGIC, 256, {6}};
    port_items_keep(&worn);
    const std::string text = with_items("");
    CHECK(text.find(R"(["a/frost","magic",6])") != std::string::npos);
    new_magic().forget();
    PortKeptItem back{};
    take_items(text);
    CHECK(port_items_kept(0, &back) == 0 && with_items("") == text); // (its mod is away: it stays in the save)
    new_magic().add("b", "other", "0");
    new_magic().add("a", "frost", "4");
    CHECK(port_items_kept(0, &back) == 1 && back.kind == PORT_KEPT_MAGIC && back.item == 257 && back.numbers[0] == 6);
    CHECK(port_items_kept(1, &back) == 0);
    port_items_keep_none();
    CHECK(with_items("").empty());
}

} // namespace

int main() {
    colours();
    files();
    numbers();
    copies_and_texts();
    asked();
    rings();
    saves();
    std::printf(failures == 0 ? "new magic: ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
