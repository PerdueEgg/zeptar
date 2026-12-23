// port/mods/new_areas.hpp: areas by name, and what a save keeps of them, of the things and items in them, when the mods,
// and so the numbers, are others at the next start.
#include "../kept_items.hpp"
#include "../kept_things.hpp"
#include "../new_areas.hpp"
#include "../new_items.hpp"

#include <port/overlays.h>

#include <cstdio>
#include <cstring>
#include <string>

using namespace port::mods;

// (no disc here, and nobody reads the log)
const PortOverlay port_overlays[1] = {};
const int port_overlay_count = 0;
extern "C" void port_log(const char *, ...) {}

namespace {

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void names() {
    NewAreas all;
    CHECK(all.add("a", "sunken_hall").empty() && all.add("b", "sunken_hall").empty());
    CHECK(all.number_of("b", "sunken_hall") == PORT_AREAS_FIRST + 1 && all.number_of("", "a/sunken_hall") == PORT_AREAS_FIRST);
    CHECK(all.number_of("a", "17") == 17 && all.number_of("a", "100") == 100);
    CHECK(all.number_of("a", "48") == -1 && all.number_of("a", "102") == -1 && all.number_of("a", "-1") == -1);
    CHECK(all.number_of("a", "hall") == -1 && all.number_of("", "") == -1);
    CHECK(all.find(100)->title == "SUNKEN HALL" && all.find(100)->letters.size() == 12 && all.find(17) == nullptr);
    CHECK(all.set_title(100, "THE HALL").empty() && all.find(100)->title == "THE HALL");
    CHECK(!all.set_title(100, "A NAME THAT IS MUCH TOO LONG FOR IT").empty() && all.find(100)->title == "THE HALL");
    CHECK(!all.set_title(99, "X").empty() && !all.add("a", "Sunken Hall").empty());
    CHECK(all.add("a", "a_name_that_is_longer_than_the_menus_have_room").empty());
    int most = 0;
    while (all.add("c", "n" + std::to_string(most)).empty()) {
        most++;
    }
    CHECK(all.number_of("c", "n" + std::to_string(most - 1)) == PORT_AREAS_ROOM - 1);
}

void keep(int number, int visited, unsigned first, unsigned last) {
    PortKeptArea area{number, visited, {}};
    area.bits[0] = first;
    area.bits[PORT_AREA_BITS - 1] = last;
    port_areas_keep(&area);
}

void saves() {
    new_areas().forget();
    CHECK(new_areas().add("a", "one").empty() && new_areas().add("a", "two").empty());
    take_areas("");
    CHECK(with_areas("").empty() && with_areas(R"({"a":1})") == R"({"a":1})");
    port_areas_keep_none();
    keep(100, 1, 5, 0);
    keep(101, 0, 0, 0xFFFFFFFF);
    keep(102, 1, 1, 1); // (there is no such area)
    const std::string text = with_areas(R"({"a":1})");
    CHECK(text.starts_with(R"({"a":1,"/areas":[["a/one",100,1,5],["a/two",101,0,0,)") && text.ends_with(",4294967295]]}"));

    // The next start: another mod's area comes first, and "two" is no more
    new_areas().forget();
    CHECK(new_areas().add("0", "new").empty() && new_areas().add("a", "one").empty());
    take_areas(text);
    PortKeptArea out{};
    CHECK(port_areas_kept(0, &out) == 1 && out.area == 101 && out.visited == 1 && out.bits[0] == 5 && out.bits[1] == 0);
    CHECK(port_areas_kept(1, &out) == 0);
    CHECK(port_area_from_save(100) == 101 && port_area_from_save(101) == -1 && port_area_from_save(102) == -1);
    CHECK(port_area_from_save(17) == 17 && port_area_from_save(99) == -1 && port_area_from_save(-1) == -1);
    CHECK(port_area_in_text(text.c_str(), 100) == 101 && port_area_in_text(nullptr, 100) == -1 && port_area_in_text(nullptr, 3) == 3);

    // Saved now, what "two" had stays, but its old number says nothing in this save: it is "one"'s
    port_areas_keep_none();
    keep(101, 1, 5, 0);
    const std::string later = with_areas("");
    take_areas(later);
    CHECK(port_area_from_save(101) == 101);
    CHECK(new_areas().add("a", "two").empty());
    CHECK(port_areas_kept(0, &out) == 1 && out.area == 102 && out.bits[PORT_AREA_BITS - 1] == 0xFFFFFFFF);
    take_areas("");
}

void things_in_them() {
    new_areas().forget();
    CHECK(new_areas().add("a", "one").empty());
    CHECK(new_items().add("a", "blade", "3").empty());
    name_thing(PORT_THING_OBJECT, 100, 240, "a", "gate");
    port_things_keep_none();
    const PortKeptThing gate{PORT_THING_OBJECT, 100, 240, PORT_THING_FINISHED};
    port_things_keep(&gate);
    port_items_keep_none();
    PortKeptItem blade{PORT_KEPT_GROUND, PORT_ITEMS_FIRST, {}};
    blade.numbers[9] = 100;
    port_items_keep(&blade);
    const std::string text = with_things(with_items(""));
    CHECK(text.find(R"(["a","a/one","objects","gate",4])") != std::string::npos);
    CHECK(text.find(R"(["a/blade","ground",0,0,0,0,0,0,0,0,0,"a/one"])") != std::string::npos);

    new_areas().forget();
    CHECK(new_areas().add("0", "new").empty() && new_areas().add("a", "one").empty());
    name_thing(PORT_THING_OBJECT, 101, 250, "a", "gate");
    take_things(text);
    take_items(text);
    PortKeptThing thing{};
    PortKeptItem item{};
    CHECK(port_things_kept(0, &thing) == 1 && thing.area == 101 && thing.number == 250);
    CHECK(port_items_kept(0, &item) == 1 && item.numbers[9] == 101);
    CHECK(with_things(with_items("")) == text);
    new_areas().forget();
    CHECK(port_items_kept(0, &item) == 1 && item.numbers[9] == -1);
    take_things("");
    take_items("");
}

void damaged() {
    CHECK(new_areas().add("a", "one").empty());
    for (const char *text : {"{", "[]", R"({"/areas":5})", R"({"/areas":[1,[],["a/one"],["a/one",100],["a/one",100,2],[5,100,1]]})",
                             R"({"/areas":[["a/one",900,1],["a/one",100,1,-4],["a/one",100,1,"x"],["a/one",100,1,5e9]]})",
                             R"({"/areas":[["a/one",100,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1]]})"}) {
        take_areas(text);
        PortKeptArea out{};
        CHECK(port_areas_kept(0, &out) == 0);
    }
    take_things(R"({"/things":[["a","17","objects","gate",1],["a","one","objects","gate",1]]})");
    PortKeptThing thing{};
    CHECK(port_things_kept(0, &thing) == 0 && with_things("").empty());
}

void archives() {
    char name[PORT_AREA_ARCHIVE_BYTES] = "CHR1\\M17.T";
    port_hook_area_archive_named(name, 17);
    CHECK(std::strcmp(name, "CHR1\\M17.T") == 0);
    port_hook_area_archive_named(name, PORT_AREAS_ROOM - 1);
    CHECK(std::strcmp(name, "CHRX\\MFB.T") == 0);
}

} // namespace

int main() {
    names();
    saves();
    things_in_them();
    damaged();
    archives();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
