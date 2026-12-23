// port/mods/new_creatures.hpp and kept_things.hpp: kinds of creature by name, copies of copies, and what a save keeps of the
// dead when the mods, and so the numbers, are others at the next start.
#include "../kept_things.hpp"
#include "../new_creatures.hpp"

#include <cstdio>
#include <string>
#include <string_view>

using namespace port::mods;
using port::area::NewKind;

namespace {

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void kinds() {
    NewCreatures all;
    CHECK(all.add("a", {"maid", "2", true, R"({"copy_of":2,"from_area":17,"max_hp":50})", "Maid"}, "mods/a").empty());
    CHECK(all.add("a", {"tall_maid", "maid", false, R"({"copy_of":"maid","max_hp":90,"kind":7})"}, "mods/a").empty());
    CHECK(all.add("b", {"maid", "a/tall_maid", false, R"({"copy_of":"a/tall_maid"})"}, "mods/b").empty());
    const NewCreature *made = all.find("b", "maid");
    CHECK(made != nullptr && made == all.find("", "b/maid") && made->key == "b/maid");
    CHECK(made != nullptr && made->name == "Maid");
    CHECK(made != nullptr && made->record == R"({"copy_of":2,"from_area":17,"max_hp":90,"kind":7})");
    CHECK(made != nullptr && made->folders.size() == 3 && made->folders[0] == "mods/b/creatures/maid" && made->folders[2] == "mods/a/creatures/maid");

    CHECK(!all.add("a", {"maid", "2", true, "{}"}, "mods/a").empty());       // (there is one)
    CHECK(!all.add("a", {"Maid", "2", true, "{}"}, "mods/a").empty());       // (no name)
    CHECK(!all.add("a", {"other", "2", false, "{}"}, "mods/a").empty());     // (of which area?)
    CHECK(!all.add("a", {"other", "nobody", false, "{}"}, "mods/a").empty());
    CHECK(all.find("a", "other") == nullptr && all.all().size() == 3);
}

void keep(int area, int number, int state) {
    const PortKeptThing thing{PORT_THING_CREATURE, area, number, state};
    port_things_keep(&thing);
}

void saves() {
    take_things("");
    CHECK(with_things("").empty() && with_things(R"({"a":1})") == R"({"a":1})");
    name_thing(PORT_THING_CREATURE, 3, 64, "a", "guard");
    name_thing(PORT_THING_CREATURE, 3, 65, "b", "#0");
    port_things_keep_none();
    keep(3, 64, 1);
    keep(3, 65, 0);   // (as its mod put it there)
    keep(3, 66, 1);   // (nobody's)
    keep(4, 64, 1);
    const std::string text = with_things(R"({"a":1})");
    CHECK(text == R"({"a":1,"/things":[["a",3,"creatures","guard",1]]})");

    // The next start: the guard has another number, and there is one of a mod that is not on
    name_thing(PORT_THING_CREATURE, 3, 70, "a", "guard");
    take_things(R"({"/things":[["gone",3,"creatures","x",1],["a",3,"creatures","guard",1]]})");
    PortKeptThing out{};
    CHECK(port_things_kept(0, &out) == 1 && out.area == 3 && out.number == 70 && out.state == 1);
    CHECK(std::string(port_thing_id(PORT_THING_CREATURE, 3, 70)) == "a/guard" && *port_thing_id(PORT_THING_CREATURE, 3, 7) == 0);
    CHECK(port_thing_number(PORT_THING_CREATURE, 3, "a/guard") == 70 && port_thing_number(PORT_THING_CREATURE, 4, "a/guard") == -1);
    CHECK(port_thing_number(PORT_THING_CREATURE, 3, "guard") == -1);
    CHECK(port_things_kept(1, &out) == 0);
    port_things_keep_none();
    CHECK(with_things("") == R"({"/things":[["gone",3,"creatures","x",1]]})");
    take_things("");
    CHECK(with_things(text) == R"({"a":1})" && port_things_kept(0, &out) == 0);
}

void damaged() {
    for (const char *text : {"{", "[]", R"({"/things":5})", R"({"/things":[1,"a",[],["a"],["a",3,"creatures","guard"]]})",
                             R"({"/things":[["a",3,"nothing","guard",1],["a",-1,"creatures","guard",1],["a",3e9,"creatures","guard",1]]})"}) {
        take_things(text);
        PortKeptThing out{};
        CHECK(port_things_kept(0, &out) == 0);
    }
}

} // namespace

int main() {
    kinds();
    saves();
    damaged();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
