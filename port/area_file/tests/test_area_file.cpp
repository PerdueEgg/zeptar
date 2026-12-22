// port/area_file: a made-up area read, moved about in and changed by JSON; damaged files and changes refused. With a disc
// (argv[1]) every area of it: each record found again where it was, and moved to where it stands without a byte changed.
#include "../area_changes.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

#include <port/disc.h>
#include <port/disc_files.h>
#include <port/host.h>

extern "C" void port_log(const char *, ...) {} // (the program's: port/platform/main.c)

using namespace port::area;
using Bytes = std::vector<std::uint8_t>;

namespace {

constexpr std::size_t kBlockListBytes = std::size_t{512} * 12;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

const List &list_of(const char *name) { return *find_list(name); }

void add_section(Bytes &to, std::size_t size, std::uint8_t fill) {
    for (int i = 0; i < 4; i++) {
        to.push_back(static_cast<std::uint8_t>(size >> (8 * i)));
    }
    to.insert(to.end(), size, fill);
}

Bytes made_tables() {
    Bytes out;
    for (const auto &[size, fill] : {std::pair{11264, 0}, {4800, 0xFF}, {7200, 0}, {8400, 0xFF}, {768, 0xFF}, {2048, 0xFF}}) {
        add_section(out, static_cast<std::size_t>(size), static_cast<std::uint8_t>(fill));
    }
    return out;
}

Bytes made_shared() {
    Bytes out;
    for (const int size : {7200, 4, 4, 4, 4, 4, 4, 314 * 44}) {
        add_section(out, static_cast<std::size_t>(size), 0);
    }
    return out;
}

// Blocks 1 (cell 64, 64, 64), 2 (east of it) and 3 (a floor over 1), a creature and an object in 1
Area made_area() {
    auto area = Area::open(Bytes(kBlockListBytes), made_tables(), made_shared());
    CHECK(area.has_value());
    if (!area) {
        std::exit(1);
    }
    const List &blocks = list_of("blocks");
    for (const auto &[index, at] : {std::pair{1, Position{64, 64, 64}}, {2, {65, 64, 64}}, {3, {64, 62, 64}}}) {
        CHECK(area->move(blocks, index, {at[0] * 4096, at[1] * 4096, at[2] * 4096}));
    }
    area->set(list_of("creatures"), 0, *find_field(list_of("creatures"), "spawn_chance"), 0, 100);
    CHECK(area->move(list_of("creatures"), 0, {64 * 4096 + 10, 64 * 4096, 64 * 4096 - 20}));
    area->set(list_of("objects"), 0, *find_field(list_of("objects"), "type"), 0, 38);
    CHECK(area->move(list_of("objects"), 0, {64 * 4096, 64 * 4096, 64 * 4096}));
    return *area;
}

long long value(const Area &area, const char *list, int index, const char *field, int element = 0) {
    return area.get(list_of(list), index, *find_field(list_of(list), field), element);
}

void moving() {
    Area area = made_area();
    CHECK(value(area, "creatures", 0, "block") == 1 && value(area, "creatures", 0, "offset") == 10);
    CHECK(area.position(list_of("creatures"), 0) == Position({64 * 4096 + 10, 64 * 4096, 64 * 4096 - 20}));
    // on the border it stays with its block; past it, the next one's; up a floor, that one's
    CHECK(area.block_at({64 * 4096 + 2048, 64 * 4096, 64 * 4096}, 1) == 1);
    CHECK(area.block_at({64 * 4096 + 2048, 64 * 4096, 64 * 4096}, 2) == 2);
    CHECK(area.block_at({64 * 4096 + 2100, 64 * 4096, 64 * 4096}, 1) == 2);
    CHECK(area.block_at({64 * 4096, 62 * 4096 - 5, 64 * 4096}, 1) == 3);
    CHECK(area.block_at({80 * 4096, 64 * 4096, 64 * 4096}, 1) == -1);
    CHECK(area.move(list_of("creatures"), 0, {65 * 4096 + 5, 64 * 4096 - 7, 64 * 4096}));
    CHECK(value(area, "creatures", 0, "block") == 2 && value(area, "creatures", 0, "offset", 1) == -7);
    CHECK(!area.move(list_of("creatures"), 0, {80 * 4096, 64 * 4096, 64 * 4096}));
    CHECK(value(area, "creatures", 0, "block") == 2);
    CHECK(area.move(list_of("objects"), 0, {80 * 4096 + 3, 64 * 4096, 64 * 4096})); // (an object may hang anywhere)
    CHECK(value(area, "objects", 0, "block") == 1 && value(area, "objects", 0, "cell") == 80);
    CHECK(!area.move(list_of("objects"), 0, {-1, 0, 0}));
}

void changing() {
    Area area = made_area();
    const Area disc = area;
    const auto apply = [&area, &disc](std::string_view json) { return apply_changes(area, disc, json); };
    Changed made = apply(R"({"format": 1,
        "changed": {"creatures": {"0": {"position": [266250, 262144, 262144], "facing": 1024, "drop_items": [1, 2, 65535]}},
                    "item_types": {"5": {"bonus_kind_0": 3, "bonus_amount_0": 9, "weight": 500}}},
        "added": {"objects": [{"copy_of": 0, "position": [262144, 262144, 262200], "behaviour": "a.gd"}]}})");
    CHECK(made.read && made.problems.empty());
    CHECK(made.behaviours.size() == 1 && made.behaviours[0].list == "objects" && made.behaviours[0].number == 1 &&
          made.behaviours[0].script == "a.gd"); // (the place the new one was given)
    CHECK(value(area, "creatures", 0, "block") == 2 && value(area, "creatures", 0, "drop_items", 1) == 2);
    CHECK(value(area, "item_types", 5, "bonus_kind_0") == 3 && value(area, "item_types", 5, "bonus_amount_0") == 9);
    CHECK(value(area, "objects", 1, "type") == 38 && value(area, "objects", 1, "offset", 2) == 56);

    made = apply(R"({"format": 1, "removed": {"objects": [0]}, "added": {"objects": [{"copy_of": 0}]}})");
    CHECK(made.read && made.problems.empty() && value(area, "objects", 0, "type") == 38); // (a copy of the one taken away, in its place)

    // each of these is left out and said, and the rest is still made
    made = apply(R"({"format": 1,
        "changed": {"creatures": {"99": {}, "0x": {}, "0": {"facing": 70000, "nothing": 1, "position": [1, 2], "type": 1.5,
                                  "drop_items": [1], "spawn_cost": 7}}, "nowhere": {}, "blocks": {"1": {"behaviour": "a.gd"}}},
        "removed": {"blocks": [1], "creatures": [64, "a"]},
        "added": {"creatures": [{"copy_of": 70}], "items": [{}], "blocks": [{"copy_of": 1}]}})");
    CHECK(made.read && made.problems.size() == 15 && made.behaviours.empty() && value(area, "creatures", 0, "spawn_cost") == 7);
    for (const char *wrong : {"", "[]", "{}", "{\"format\": 2}", "{\"format\": 1"}) {
        CHECK(!apply(wrong).read);
    }
    CHECK(apply(R"({"format": 1, "changed": 5, "removed": {"items": {"a": 1}}, "added": {"items": 7}})").read);

    // more than there is room for
    std::string many = R"({"format": 1, "added": {"creatures": [{"copy_of": 0})";
    for (int i = 0; i < 60; i++) {
        many += R"(,{"copy_of": 0})";
    }
    CHECK(apply(many + "]}}").problems.size() == 1);
    CHECK(!area.is_free(list_of("creatures"), 55) && area.is_free(list_of("creatures"), 56));
}

void damaged() {
    const Bytes tables = made_tables(), shared = made_shared();
    CHECK(Area::open({}, {}, shared).has_value());
    CHECK(!Area::open(Bytes(100), tables, shared) && !Area::open(Bytes(kBlockListBytes), {}, shared) && !Area::open({}, {}, Bytes(3)));
    for (std::size_t size = 1; size < 11264 + 4800 + 7200 + 8400 + 768; size += 97) {
        CHECK(!Area::open(Bytes(kBlockListBytes), Bytes(tables.begin(), tables.begin() + static_cast<std::ptrdiff_t>(size)), shared));
    }
    Bytes wrong = tables;
    wrong[3] = 0xFF; // a section longer than the file
    CHECK(!Area::open(Bytes(kBlockListBytes), wrong, shared));
    CHECK(export_json(made_area(), 17, {}).find("\"position\":[262154,262144,262124]") != std::string::npos);
}

Bytes member(File file, int area) {
    std::size_t size = 0;
    unsigned char *bytes = port_disc_read_member("COM/FDAT.T", member_of(file, area), &size);
    Bytes out(bytes, bytes + size);
    std::free(bytes);
    return out;
}

void disc(const char *path) {
    CHECK(port_disc_open(path) == 0);
    int areas = 0, placed = 0;
    for (int number = 0; number < kAreas; number++) {
        Bytes tables = member(File::tables, number);
        if (tables.empty()) {
            continue;
        }
        auto area = Area::open(member(File::blocks, number), std::move(tables), member(File::shared, 0));
        CHECK(area.has_value());
        if (!area) {
            continue;
        }
        areas++;
        for (const List &list : lists()) {
            for (int i = 0; i < list.count && list.placing != Placing::none; i++) {
                const auto at = area->is_free(list, i) ? std::nullopt : area->position(list, i);
                if (!at) {
                    continue;
                }
                placed++;
                CHECK(area->move(list, i, *at) || list.placing == Placing::home);
                CHECK(area->position(list, i) == at);
            }
        }
    }
    std::printf("%d areas, %d things\n", areas, placed);
    CHECK(areas == 36 && placed > 2000);
}

} // namespace

int main(int argc, char **argv) {
    moving();
    changing();
    damaged();
    if (argc > 1) {
        disc(argv[1]);
    }
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
