// port/mods/area_light.hpp: an area's light from a mod's file, and what of it there is where the player stands
#include "../area_light.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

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

bool is(const PortLit &lit, int red, int green, int blue, int sight) {
    return lit.percent[0] == red && lit.percent[1] == green && lit.percent[2] == blue && lit.sight_percent == sight;
}

void places() {
    const auto [light, problems] = read_area_light(R"({"format": 1, "new_area": {"light_percent": [50, 50, 50], "sight_percent": 80},
        "lighting": {"sight_percent": 60, "places": [
            {"position": [10000, 0, 0], "reach": 1000, "fade": 2000, "light_percent": [250, 50, 0]},
            {"position": [10000, 0, 0], "reach": 100, "fade": 0, "sight_percent": 400}]}})");
    CHECK(light && problems.empty() && light->places.size() == 2);
    if (!light) {
        return;
    }
    CHECK(is(lit_at(*light, {0, 0, 0}), 50, 50, 50, 60));
    CHECK(is(lit_at(*light, {9000, 0, 0}), 250, 50, 0, 60));
    CHECK(is(lit_at(*light, {8000, 0, 0}), 150, 50, 25, 60)); // half way out
    CHECK(is(lit_at(*light, {7000, 0, 0}), 50, 50, 50, 60));
    CHECK(is(lit_at(*light, {10000, 99, 0}), 250, 50, 0, 400));
    CHECK(is(lit_at(*light, {2000000000, -2000000000, 2000000000}), 50, 50, 50, 60));
}

void what_it_is_not() {
    for (const char *none : {"", "[", "[]", "{}", R"({"new_area": {"light": "cave"}})"}) {
        const auto [light, problems] = read_area_light(none);
        CHECK(!light && problems.empty());
    }
    const auto [older, none] = read_area_light(R"({"new_area": {"light_percent": [1, 2, 3]}})");
    CHECK(older && none.empty() && is(older->all, 1, 2, 3, 100));
    const auto [light, problems] = read_area_light(R"({"lighting": {"light_percent": [1, 2], "sight_percent": 24, "places": [
        {"reach": 5}, {"position": [1, 2, -3], "reach": 5}, {"position": [1, 2, 3], "reach": 1.5}, {"position": [1, 2, 3]}, 7,
        {"position": [1, 2, 3], "reach": 5, "fade": "far"}, {"position": [1, 2, 3], "reach": 5, "light_percent": [401, 0, 0]}]}})");
    CHECK(problems.size() == 9 && light && light->places.size() == 1 && is(light->all, 100, 100, 100, 100));
    CHECK(read_area_light(R"({"lighting": {"places": {}}})").problems.size() == 1);
    for (const char *percent : {"[1, 2]", "[1, 2, 401]", "[1, 2, -1]", "[1, 2, \"3\"]", "7"}) {
        CHECK(read_area_light(std::string(R"({"lighting": {"light_percent": )") + percent + "}}").problems.size() == 1);
    }
    std::string many = R"({"lighting": {"places": [{"position": [1, 1, 1], "reach": 1})";
    for (std::size_t i = 0; i < kMostLightPlaces; i++) {
        many += R"(, {"position": [1, 1, 1], "reach": 1})";
    }
    const auto [full, said] = read_area_light(many + "]}}");
    CHECK(full && full->places.size() == kMostLightPlaces && said.size() == 1);
}

} // namespace

int main() {
    places();
    what_it_is_not();
    std::printf("%s\n", failures == 0 ? "area_light: ok" : "area_light: FAILED");
    return failures == 0 ? 0 : 1;
}
