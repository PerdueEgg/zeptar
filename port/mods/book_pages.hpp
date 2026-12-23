// The creature book's page of a new kind of creature (shared.json's "book" of it; port/include/port/book.h): its figures, name and
// text, and the pictures as the disc has them. No state: any thread.
#ifndef PORT_MODS_BOOK_PAGES_HPP
#define PORT_MODS_BOOK_PAGES_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <port/book.h>

namespace port::mods {

using BookFigures = std::array<unsigned, PORT_BOOK_FIGURE_WORDS>;

struct BookPage {
    BookFigures figures{};
    std::string text; // "" none: the pictures' own, which are its like's
};
struct ReadBookPage {
    std::optional<BookPage> page; // none: the kind has no "book"
    std::vector<std::string> problems;
};
// `record`: what shared.json says of the kind, as JSON; `like`: the figures of the disc's kind it is, which hold where it says nothing.
// Its "max_hp" is the page's HP unless "book" has another.
ReadBookPage read_book_page(std::string_view record, const BookFigures &like);

inline constexpr int kBookCellWidth = 96, kBookCellHeight = 48, kBookPictureWidth = 230, kBookPictureHeight = 115;
// The archive's member with the picture in the list, of kBookCellWidth * kBookCellHeight pixels
std::vector<std::uint8_t> book_cell(std::span<const std::uint16_t> pixels);
// That with a page's two: the large picture and, empty, the one of the text
std::vector<std::uint8_t> book_pictures(std::span<const std::uint16_t> pixels);
// A member of the disc's with its picture of the text emptied; as it was when it is not as expected
std::vector<std::uint8_t> without_text(std::vector<std::uint8_t> member);

} // namespace port::mods

#endif
