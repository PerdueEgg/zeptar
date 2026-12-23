// The PS1's video memory as an area fills it, and pictures read out of it the way a face's texture words name them. For
// the editor's export. Any thread.
#ifndef PORT_AREA_IMAGES_HPP
#define PORT_AREA_IMAGES_HPP

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace port::area {

// Part of a texture page, in its pixels: from left, top up to right, bottom
struct Box {
    int left = 0, top = 0, right = 0, bottom = 0;
};

struct Picture {
    int width = 0, height = 0;
    std::vector<std::array<std::uint8_t, 4>> palette; // red, green, blue, opacity
    std::vector<std::uint8_t> pixels;                 // numbers into the palette
};

class VideoMemory {
public:
    VideoMemory();
    // An area's images one after another (FDAT.T area*10, +6 and 481); stops at the first that does not say what it is
    void load_images(std::span<const std::uint8_t> file);
    // A creature's or an item's: TIM files one after another
    void load_tims(std::span<const std::uint8_t> file);
    // `page` and `clut`: a face's texture page and palette words. A page without a palette gives an empty picture.
    Picture picture(int page, int clut, const Box &box) const;
    // All of it, 1024 a row
    std::span<const std::uint16_t> words() const { return words_; }
    // Whether anything was put where a face has its palette
    bool has_palette(int clut) const;

private:
    std::size_t put(std::span<const std::uint8_t> pixels, const std::array<int, 4> &where);
    std::uint16_t at(int x, int y) const;

    std::vector<std::uint16_t> words_;
};

// An indexed PNG file
std::vector<std::uint8_t> png_of(const Picture &picture);

} // namespace port::area

#endif
