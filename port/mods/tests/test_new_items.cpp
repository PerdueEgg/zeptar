// port/mods/new_items.hpp and kept_items.hpp: numbers given by name, copies of copies, texts in the game's fonts, and what a
// save keeps of them when the mods, and so the numbers, are others at the next start.
#include "../kept_items.hpp"
#include "../new_items.hpp"

#include <port/host.h>

#include <cstdio>
#include <cstring>

void port_log(const char * /*format*/, ...) {}

namespace {

using namespace port::mods;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void test_numbers() {
    NewItems items;
    CHECK(items.limit() == 314);
    CHECK(items.add("knights", "moon_blade", "3").empty());
    CHECK(items.add("knights", "sun_blade", "moon_blade").empty());
    CHECK(items.add("other", "moon_blade", "knights/sun_blade").empty());
    CHECK(items.limit() == 323);
    CHECK(items.number_of("knights", "moon_blade") == 320 && items.number_of("other", "moon_blade") == 322);
    CHECK(items.number_of("", "knights/sun_blade") == 321 && items.number_of("other", "sun_blade") == -1);
    CHECK(items.number_of("knights", "12") == 12 && items.number_of("knights", "321") == 321);
    CHECK(items.number_of("knights", "314") == -1 && items.number_of("knights", "323") == -1 && items.number_of("", "-3") == -1);
    CHECK(items.find(322) != nullptr && items.find(322)->like == 3);
    CHECK(items.find(319) == nullptr && items.find(323) == nullptr);
    CHECK(!items.add("knights", "moon_blade", "3").empty());
    CHECK(!items.add("knights", "Moon", "3").empty() && !items.add("knights", "9", "3").empty());
    CHECK(!items.add("knights", "../up", "3").empty() && !items.add("knights", "", "3").empty());
    CHECK(!items.add("knights", "a", "later").empty() && !items.add("knights", "a", "314").empty() && !items.add("knights", "a", "").empty());
    int added = 0;
    while (items.add("many", "i" + std::to_string(added), "270").empty()) {
        added++;
    }
    CHECK(items.limit() == PORT_ITEMS_ROOM && added == PORT_ITEMS_ROOM - 323);
}

void test_copy() {
    NewItems items;
    items.add("a", "first", "200");
    items.add("a", "second", "first");
    items.find(320)->model = 130;
    items.find(320)->icon = 811;
    items.find(320)->spells = 5U;
    CHECK(items.set_text(320, PORT_ITEM_NAME, "Moon").empty());
    items.find(321)->model = 7;
    items.copy(320, 321);
    CHECK(items.find(321)->key == "a/second" && items.find(321)->model == 7 && items.find(321)->icon == 811);
    CHECK(items.find(321)->spells == 5U && items.find(321)->texts[PORT_ITEM_NAME] == "Moon");
    items.copy(12, 321); // (one of the disc's has nothing here)
    CHECK(items.find(321)->icon == 811);
}

void test_texts() {
    NewItems items;
    items.add("a", "ring", "200");
    CHECK(items.set_text(320, PORT_ITEM_NAME, "Ab").empty());
    const auto &codes = items.find(320)->codes[PORT_ITEM_NAME];
    CHECK((codes[PORT_ITEM_FONT_SMALL] == std::vector<std::uint16_t>{33, 34, 0xFFFF}));
    CHECK((codes[PORT_ITEM_FONT_WIDE] == std::vector<std::uint16_t>{23, 24, 0xFFFF}));
    CHECK(!items.set_text(320, PORT_ITEM_NAME, "a name with far more letters than a line has").empty());
    CHECK(items.set_text(320, PORT_ITEM_DESCRIPTION, "Heals, a little.\nTwice.").empty());
    // (the wide font has no comma, and its page is 25 letters wide)
    const auto wide = [&items] { return items.find(320)->codes[PORT_ITEM_DESCRIPTION][PORT_ITEM_FONT_WIDE]; };
    const std::vector<std::uint16_t> with_comma = wide();
    CHECK(items.set_text(320, PORT_ITEM_DESCRIPTION, "Heals a little.\nTwice.").empty() && !wide().empty() && wide() == with_comma);
    CHECK(items.set_text(320, PORT_ITEM_DESCRIPTION, "It heals a little.\nThen, some time after, more it does.").empty());
    const std::vector<std::uint16_t> broken = wide();
    CHECK(items.set_text(320, PORT_ITEM_DESCRIPTION, "It heals a little.\nThen some time after more\nit does.").empty() && wide() == broken);
    CHECK(items.find(320)->texts[PORT_ITEM_NAME] == "Ab");
    CHECK(!items.set_text(5, PORT_ITEM_NAME, "A").empty());
}

void test_asked() {
    new_items().forget();
    new_items().add("a", "sword", "3");
    new_items().add("a", "herb", "268");
    CHECK(port_items_limit() == 322 && port_item_is_new(321) == 1 && port_item_is_new(3) == 0);
    CHECK(port_item_like(321) == 268 && port_item_like(5) == 5 && port_item_like(0xFFFF) == 0xFFFF);
    CHECK(port_item_is_gear(320) == 1 && port_item_is_gear(321) == 0 && port_item_is_gear(265) == 1);
    CHECK(port_item_is_gear(266) == 0 && port_item_is_gear(0xFFFF) == 0);
    CHECK(port_item_model(320, 9) == 9 && port_item_icon(3, 4) == 4);
    new_items().find(320)->model = 300;
    CHECK(port_item_model(320, 9) == 300);
    CHECK(port_item_number("a/herb") == 321 && port_item_number("a/none") == -1 && std::strcmp(port_item_key(321), "a/herb") == 0);
    CHECK(port_item_text(320, PORT_ITEM_NAME, PORT_ITEM_FONT_SMALL) == nullptr && port_item_spells(320) == nullptr);
    const std::uint8_t picture[5] = {1, 2, 3, 4, 5};
    new_items().set_use_picture(321, picture);
    CHECK(port_item_use_picture(321)[0] == 8 && port_item_use_picture(321)[1] == 0x04030201 && port_item_use_picture(320) == nullptr);
}

PortKeptItem kept_at(int index) {
    PortKeptItem out{};
    CHECK(port_items_kept(index, &out) == 1);
    return out;
}

void test_saves() {
    new_items().forget();
    take_items("");
    CHECK(with_items("").empty() && with_items(R"({"a":1})") == R"({"a":1})");
    new_items().add("a", "sword", "3");
    new_items().add("b", "herb", "268");
    port_items_keep_none();
    const PortKeptItem sword = {PORT_KEPT_CARRIED, 320, {2, 1, 40, 1, 0}};
    const PortKeptItem herb = {PORT_KEPT_GROUND, 321, {1, 100, -5, 6, 7, 1, 2, 3, 2, 17}};
    port_items_keep(&sword);
    port_items_keep(&herb);
    const std::string text = with_items(R"({"a":1})");
    // The next start has another mod before them, and one of them no more
    new_items().forget();
    new_items().add("0", "first", "1");
    new_items().add("b", "herb", "268");
    take_items(text);
    PortKeptItem out{};
    CHECK(port_items_kept(1, &out) == 0);
    out = kept_at(0);
    CHECK(out.kind == PORT_KEPT_GROUND && out.item == 321 && out.numbers[2] == -5 && out.numbers[9] == 17);
    // It is saved again: the one whose mod is gone stays
    port_items_keep_none();
    const std::string again = with_items("");
    CHECK(again.find("a/sword") != std::string::npos && again.find("b/herb") == std::string::npos);
    new_items().forget();
    new_items().add("a", "sword", "3");
    take_items(again);
    out = kept_at(0);
    CHECK(out.item == 320 && out.numbers[0] == 2 && out.numbers[2] == 40);
    // A save without any clears what was there
    take_items("");
    CHECK(port_items_kept(0, &out) == 0);
}

void test_damaged() {
    new_items().forget();
    new_items().add("a", "sword", "3");
    for (const char *text : {"[", "5", "[]", R"({"/items":5})", R"({"/items":[5,[],["a/sword"],["a/sword","held"],["a/sword","worn"],["a/sword","worn","x"],["a/sword","worn",1e300],[5,"worn",1]]})"}) {
        take_items(text);
        PortKeptItem out{};
        CHECK(port_items_kept(0, &out) == 0);
    }
}

void test_picture_slots() {
    int next = 0;
    new_items().keep_picture(130);
    CHECK(port_item_picture_slot(130, &next) == 0 && next == 0);
    for (int i = 0; i < 40; i++) {
        CHECK(port_item_picture_slot(131 + i, &next) == i % 16 && next == i + 1);
    }
    new_items().forget();
    CHECK(!new_items().is_picture_kept(130));
}

} // namespace

int main() {
    test_picture_slots();
    test_numbers();
    test_copy();
    test_texts();
    test_asked();
    test_saves();
    test_damaged();
    std::printf(failures == 0 ? "new items: ok\n" : "new items: %d failures\n", failures);
    return failures != 0;
}
