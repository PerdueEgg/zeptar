// port/mods/book_pages.hpp: the figures a page of the creature book shows, and its pictures in the disc's form.
#include "../book_pages.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace port::mods;

namespace {

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

// The disc's 40th: an earth elemental of 980 HP
constexpr std::array<std::uint8_t, 44> kLike = {0x06, 0x06, 0xd4, 0x03, 0x14, 0x0a, 0xb0, 0x22, 0x13, 0x01, 0x56, 0, 0, 0, 0, 0, 0x8a, 0, 0x4b, 0, 0x56, 0, 0x28, 0, 0, 0, 0, 0, 2, 0, 2, 2};

BookFigures like() {
    BookFigures out{};
    std::memcpy(out.data(), kLike.data(), kLike.size());
    return out;
}

std::array<std::uint8_t, 44> bytes_of(const BookFigures &figures) {
    std::array<std::uint8_t, 44> out{};
    std::memcpy(out.data(), figures.data(), out.size());
    return out;
}

void figures() {
    CHECK(!read_book_page(R"({"max_hp": 5})", like()).page);
    CHECK(!read_book_page("no json", like()).page);

    const auto same = read_book_page(R"({"book": {}})", like());
    CHECK(same.page && same.problems.empty() && same.page->figures == like() && same.page->text.empty());

    const auto own = read_book_page(R"({"max_hp": 300, "book": {"text": "IT WAITS.", "type": "undead", "soul_points": 9, "height_mm": 1700, "weight_kg": 62.5,
        "weapon_attack": 40, "magic_defense": 7, "abilities": ["scream", "warp"], "attributes": [1,2,3,4,5,6,7,8,9,10,11,12,13,14]}})", like());
    CHECK(own.page && own.problems.empty() && own.page->text == "IT WAITS.");
    const auto bytes = bytes_of(own.page.value_or(BookPage{}).figures);
    const auto half = [&bytes](std::size_t at) { return bytes[at] | bytes[at + 1] << 8; };
    CHECK(bytes[0] == 8 && bytes[1] == 9 && half(2) == 300 && half(4) == 1700 && half(6) == 625);
    CHECK(half(8) == 40 && half(10) == 0);     // (its own attack, without its like's second one)
    CHECK(half(16) == 0x8a && half(18) == 0x4b); // (its like's)
    CHECK(half(20) == 7 && half(22) == 0 && bytes[24] == 2 && bytes[25] == 5 && bytes[26] == 0 && bytes[28] == 1 && bytes[41] == 14);

    const auto hp = read_book_page(R"({"max_hp": 300, "book": {"hp": 1234}})", like());
    CHECK(hp.page && (hp.page->figures[0] >> 16) == 1234);
}

void wrong() {
    const auto all = read_book_page(R"({"book": {"hp": 10000, "soul_points": -1, "height_mm": "tall", "type": "", "abilities": ["sing"],
        "attributes": [1, 2], "colour": 3}})", like());
    CHECK(all.page && all.problems.size() == 7 && all.page->figures == like());
    CHECK(read_book_page(R"({"book": {"abilities": ["warp", "warp", "warp", "warp"]}})", like()).problems.size() == 1);
    CHECK(read_book_page(R"({"book": {"attributes": [1,2,3,4,5,6,7,8,9,10,11,12,13,100]}})", like()).problems.size() == 1);
    CHECK(read_book_page(R"({"book": "a page"})", like()).problems.size() == 1);
    CHECK(read_book_page(R"({"book": ["a"]})", like()).problems.size() == 1);
}

void pictures() {
    const std::vector<std::uint16_t> small(std::size_t{kBookCellWidth} * kBookCellHeight, 0x8421);
    const auto cell = book_cell(small);
    CHECK(cell.size() == 20 + small.size() * 2 + 4 && cell[0] == 0x10 && cell[4] == 2 && cell[16] == 96 && cell[18] == 48 && cell[20] == 0x21 && cell[21] == 0x84);
    CHECK(book_cell({}).size() == cell.size());

    const std::vector<std::uint16_t> large(std::size_t{kBookPictureWidth} * kBookPictureHeight, 0x1234);
    const auto page = book_pictures(large);
    const std::size_t second = 4 + (page[0] | static_cast<std::size_t>(page[1]) << 8 | static_cast<std::size_t>(page[2]) << 16) + 4;
    CHECK(second + 8 < page.size() && page[4] == 0x10 && page[second] == 0x10 && page[second + 4] == 8);
    CHECK(without_text(page) == page);

    auto written = page;
    std::fill(written.begin() + static_cast<std::ptrdiff_t>(second + 64), written.begin() + static_cast<std::ptrdiff_t>(second + 64 + 6400), std::uint8_t{0x11});
    std::fill(written.begin() + static_cast<std::ptrdiff_t>(second + 20), written.begin() + static_cast<std::ptrdiff_t>(second + 52), std::uint8_t{0x7f});
    CHECK(written != page && without_text(written) == page);
    for (const std::size_t size : {std::size_t{0}, std::size_t{3}, std::size_t{4}, second, second + 70, page.size() - 100}) {
        const std::vector<std::uint8_t> cut(written.begin(), written.begin() + static_cast<std::ptrdiff_t>(size));
        CHECK(without_text(cut) == cut);
    }
    CHECK(without_text(std::vector<std::uint8_t>(64, 0xff)) == std::vector<std::uint8_t>(64, 0xff));
}

} // namespace

int main() {
    figures();
    wrong();
    pictures();
    std::printf(failures == 0 ? "book_pages: ok\n" : "book_pages: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
