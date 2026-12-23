// port/mods/new_game.hpp: what a mod's new_game.json says of the beginning, and what is wrong in one
#include "../new_game.hpp"

#include <algorithm>
#include <cstdio>
#include <map>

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

std::function<int(std::string_view)> numbers(std::map<std::string, int, std::less<>> known) {
    return [known = std::move(known)](std::string_view name) {
        const auto found = known.find(name);
        return found != known.end() ? found->second : -1;
    };
}

ReadNewGame read(std::string_view json) {
    return read_new_game(json, {numbers({{"hall", 100}, {"17", 17}}), numbers({{"blade", 320}, {"196", 196}, {"266", 266}}),
                                numbers({{"frost", 256}, {"1", 1}}), [](int area) {
                                    return area == 100 ? std::optional(StartPlace{{4096, 8192, 12288}, 1024}) : std::nullopt;
                                }});
}

void whole_file() {
    const auto [game, problems] = read(R"({"format": 1, "area": 17, "position": [312320, 262144, 257600], "heading": -1024,
        "attributes": {"strength": 60, "soul": 0}, "items": {"blade": 2, "266": 99}, "worn": ["blade", 196], "magic": [1, "frost"],
        "flags": [0, 14, 31]})");
    CHECK(game && problems.empty());
    CHECK(game->told.area == 17 && game->told.feet[1] == 262144 && game->told.heading == 3072);
    CHECK(game->told.attributes[0] == 60 && game->told.attributes[13] == 0 && game->told.attributes[1] == PORT_START_AS_IT_IS);
    CHECK(game->told.has_items == 1 && game->told.item_count == 3 && game->items.size() == 3);
    CHECK(game->items[0].item == 320 && game->items[0].count == 2 && game->items[0].is_worn == 1);
    CHECK(game->items[1].count == 99 && game->items[1].is_worn == 0 && game->items[2].item == 196 && game->items[2].count == 1);
    CHECK(game->told.magic[0] == 1 && game->told.magic[1] == 256 && game->told.flags == 0x80004001);
}

void parts() {
    const auto start = read(R"({"area": "hall"})");
    CHECK(start.game->told.area == 100 && start.game->told.feet[2] == 12288 && start.game->told.heading == 1024 && start.problems.empty());
    CHECK(read(R"({"area": "hall", "heading": 5})").game->told.heading == 5);
    const auto nothing = read("{}");
    CHECK(nothing.game && nothing.problems.empty() && nothing.game->told.area == PORT_START_AS_IT_IS && nothing.game->told.has_items == 0);
    CHECK(nothing.game->told.magic[0] == PORT_START_AS_IT_IS && nothing.game->told.flags == 0);
    CHECK(read(R"({"items": {}})").game->told.has_items == 1); // (empty hands)
}

void what_is_wrong() {
    for (const char *none : {"", "[", "5", "[]"}) {
        CHECK(!read(none).game && read(none).problems.size() == 1);
    }
    for (const char *one : {R"({"area": 17})", R"({"area": "nowhere"})", R"({"area": 1.5, "position": [0, 2000, 0]})",
                            R"({"area": "hall", "position": [0, 0]})", R"({"area": "hall", "position": [0, 1599, 0]})",
                            R"({"area": "hall", "position": [-1, 2000, 0]})", R"({"area": "hall", "position": [0, 2000, 524288]})"}) {
        const auto [game, problems] = read(one);
        CHECK(game && problems.size() == 1 && game->told.area == PORT_START_AS_IT_IS);
    }
    const auto [game, problems] = read(R"({"attributes": {"strength": 1000, "luck": 3, "focus": 7}, "items": {"blade": 0, "sword": 1, "266": 100},
        "worn": ["nothing", null], "magic": [1, 1, 1, "fire"], "flags": [32, -1, "a"]})");
    CHECK(problems.size() == 12 && game->told.attributes[8] == 7 && game->items.empty() && game->told.flags == 0);
}

} // namespace

int main() {
    whole_file();
    parts();
    what_is_wrong();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
