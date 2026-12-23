// port/area_file/new_area.hpp: what is made for an area the disc does not have, what a mod says of one, and maps whose
// files lead outside themselves.
#include "../new_area.hpp"

#include <cstdio>
#include <initializer_list>

#include "../area_file.hpp"
#include "../area_images.hpp"

namespace {

using namespace port::area;
using Bytes = std::vector<std::uint8_t>;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

constexpr std::size_t kBlocksBytes = 512 * 12 + 512 * 64 + 3 * 128 * 64;

void put16(Bytes &to, std::initializer_list<int> values) {
    for (const int value : values) {
        to.push_back(static_cast<std::uint8_t>(value));
        to.push_back(static_cast<std::uint8_t>(value >> 8));
    }
}
void put32(Bytes &to, std::initializer_list<int> values) {
    for (const int value : values) {
        put16(to, {value & 0xFFFF, value >> 16});
    }
}

// One part of three points and a normal, with one drawn triangle or one that is walked on
Bytes model(bool walked) {
    const int face_bytes = walked ? 12 : 20;
    Bytes out;
    put32(out, {65, 0, 1});
    put32(out, {40 + face_bytes, 3, 40 + face_bytes + 24, 1, 40, 0});
    put16(out, {walked ? 0 : 1, 0, 0, 0, walked ? 1 : 0, 0, 0, 0});
    if (walked) {
        put16(out, {0, 1, 0, 0, 8, 16});
    } else {
        put16(out, {0, 0, 0, 0, 0, 0, 0, 0, 8, 16});
    }
    put16(out, {0, 0, 0, 0, 4096, 0, 0, 0, 0, 0, 4096, 0});
    put16(out, {0, -4096, 0, 0});
    return out;
}

void maps() {
    const Bytes blocks(kBlocksBytes, 0), drawn = model(false), walked = model(true);
    CHECK(map_problem({blocks, drawn, walked}).empty());
    CHECK(!map_problem({std::span(blocks).first(kBlocksBytes - 1), drawn, walked}).empty());
    for (std::size_t size = 0; size < drawn.size(); size++) {
        CHECK(!map_problem({blocks, std::span(drawn).first(size), walked}).empty());
    }
    for (std::size_t size = 0; size < walked.size(); size++) {
        CHECK(!map_problem({blocks, drawn, std::span(walked).first(size)}).empty());
    }
    Bytes other_part = blocks;
    constexpr std::size_t kLastBlock = 6132;
    other_part[kLastBlock] = 1; // (its part, of which there is one)
    CHECK(!map_problem({other_part, drawn, walked}).empty());
    for (std::size_t at = 0; at < walked.size(); at++) { // whatever a byte is, it is answered
        for (const int value : {0x01, 0x7F, 0x80, 0xFF}) {
            Bytes damaged = walked;
            damaged[at] = static_cast<std::uint8_t>(value);
            (void)map_problem({blocks, drawn, damaged});
        }
    }
    Bytes far_point = walked;
    far_point[12 + 40 + 6] = 24; // (the fourth of three points)
    CHECK(!map_problem({blocks, drawn, far_point}).empty());
    CHECK(!map_problem({blocks, Bytes(kMostDrawnBytes + 1, 0), walked}).empty());
}

void made_lists() {
    const auto area = Area::open(Bytes(kBlocksBytes, 0), empty_tables(), {});
    CHECK(area.has_value());
    for (const char *name : {"creatures", "objects", "items"}) {
        const List &list = *find_list(name);
        for (int i = 0; area && i < list.count; i++) {
            CHECK(area->is_free(list, i));
        }
    }
    VideoMemory memory;
    memory.load_images(empty_title()); // (it ends: nothing after its last image is read)
    CHECK(memory.picture(0x1F, 0, {0, 0, 1, 1}).pixels == Bytes({0}));
}

void words() {
    std::vector<std::string> problems;
    const NewArea plain = read_new_area("{\"format\": 1}", problems);
    CHECK(problems.empty() && plain.sounds == 5 && plain.music == 5 && plain.light == 0x41 && !plain.start);
    const NewArea given = read_new_area(
        R"({"new_area": {"sounds": 17, "music": 0, "light": "fire", "start": {"position": [1, 2, 3], "heading": 1024}}})", problems);
    CHECK(problems.empty() && given.sounds == 17 && given.music == 0 && given.light == 0x22);
    CHECK(given.start && given.start->feet == (std::array<int, 3>{1, 2, 3}) && given.start->heading == 1024);
    const NewArea wrong = read_new_area(
        R"({"new_area": {"sounds": 48, "music": "loud", "light": 3, "start": {"position": [1, -2, 3], "heading": 0}}})", problems);
    CHECK(problems.size() == 4 && wrong.sounds == 5 && wrong.music == 5 && wrong.light == 0x41 && !wrong.start);
    CHECK(read_new_area("not JSON", problems).sounds == 5);
    problems.clear();
    CHECK(plain.light_percent == (std::array<int, 3>{100, 100, 100}) && plain.sight_percent == 100);
    const NewArea lit = read_new_area(R"({"new_area": {"light_percent": [150, 0, 400], "sight_percent": 50}})", problems);
    CHECK(problems.empty() && lit.light_percent == (std::array<int, 3>{150, 0, 400}) && lit.sight_percent == 50);
    for (const char *percent : {"[1, 2]", "[1, 2, 401]", "[1, 2, -1]", "[1, 2, \"3\"]", "7"}) {
        problems.clear();
        const NewArea bad = read_new_area(std::string(R"({"new_area": {"sight_percent": 24, "light_percent": )") + percent + "}}", problems);
        CHECK(problems.size() == 2 && bad.light_percent == plain.light_percent && bad.sight_percent == 100);
    }
}

} // namespace

int main() {
    maps();
    made_lists();
    words();
    std::printf("%s\n", failures == 0 ? "new areas: ok" : "new areas: FAILED");
    return failures == 0 ? 0 : 1;
}
