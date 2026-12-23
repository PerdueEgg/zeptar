#include "tim_colours.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>

namespace port::mods {

namespace {

constexpr std::size_t kHeader = 8, kBlockHeader = 12, kHalf = 2;

unsigned half_at(std::span<const std::uint8_t> in, std::size_t at) { return in[at] | static_cast<unsigned>(in[at + 1]) << 8; }
unsigned word_at(std::span<const std::uint8_t> in, std::size_t at) { return half_at(in, at) | half_at(in, at + 2) << 16; }

// A palette or the pixels of a picture: how many bytes in, how long, and where in video memory
struct Block {
    std::size_t at, size;
    int x, y, width, height;
};

std::optional<Block> block_at(std::span<const std::uint8_t> file, std::size_t at) {
    if (at > file.size() || file.size() - at < kBlockHeader) {
        return std::nullopt;
    }
    const std::size_t bytes = word_at(file, at);
    if (bytes < kBlockHeader || bytes > file.size() - at) {
        return std::nullopt;
    }
    const auto half = [&](std::size_t n) { return static_cast<int>(half_at(file, at + 4 + n * kHalf)); };
    return Block{at + kBlockHeader, bytes - kBlockHeader, half(0), half(1), half(2), half(3)};
}

struct Picture {
    unsigned mode; // 0: 4 bits a pixel, 1: 8, 2: 16
    std::optional<Block> palette;
    Block pixels;
    std::size_t end;
};

std::optional<Picture> picture_at(std::span<const std::uint8_t> file, std::size_t at) {
    constexpr unsigned kTim = 0x10, kMode = 7, kHasPalette = 8;
    if (at > file.size() || file.size() - at < kHeader || word_at(file, at) != kTim) {
        return std::nullopt;
    }
    const unsigned flags = word_at(file, at + 4);
    std::size_t next = at + kHeader;
    std::optional<Block> palette;
    if ((flags & kHasPalette) != 0) {
        palette = block_at(file, next);
        if (!palette) {
            return std::nullopt;
        }
        next = palette->at + palette->size;
    }
    const auto pixels = block_at(file, next);
    return pixels ? std::optional(Picture{flags & kMode, palette, *pixels, pixels->at + pixels->size}) : std::nullopt;
}

unsigned tinted(unsigned given, Colour colour) {
    constexpr unsigned kMost = 31, kColour = 0x7FFF, kBlended = 0x8000, kDarkest = 0x0421;
    if ((given & kColour) == 0) {
        return given;
    }
    const unsigned light = std::max({given & kMost, given >> 5 & kMost, given >> 10 & kMost});
    const auto shade = [light](unsigned full) { return light * full / 255; };
    const unsigned out = shade(colour.red) | shade(colour.green) << 5 | shade(colour.blue) << 10;
    return (out != 0 ? out : kDarkest) | (given & kBlended); // (0 is see-through)
}

void tint(std::span<std::uint8_t> file, const Block &block, Colour colour) {
    for (std::size_t at = block.at; at + kHalf <= block.at + block.size; at += kHalf) {
        const unsigned now = tinted(half_at(file, at), colour);
        file[at] = static_cast<std::uint8_t>(now);
        file[at + 1] = static_cast<std::uint8_t>(now >> 8);
    }
}

} // namespace

std::optional<Colour> colour_from(std::string_view text) {
    constexpr std::size_t kLength = 7;
    constexpr int kHexadecimal = 16;
    unsigned value = 0;
    if (text.size() != kLength || text[0] != '#') {
        return std::nullopt;
    }
    const auto [end, error] = std::from_chars(text.data() + 1, text.data() + text.size(), value, kHexadecimal);
    if (error != std::errc() || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return Colour{static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value)};
}

void tint_pictures(std::span<std::uint8_t> tims, Colour colour) {
    constexpr unsigned kDirect = 2;
    for (auto picture = picture_at(tims, 0); picture; picture = picture_at(tims, picture->end)) {
        if (picture->palette) {
            tint(tims, *picture->palette, colour);
        } else if (picture->mode == kDirect) {
            tint(tims, picture->pixels, colour);
        }
    }
}

bool are_pictures_within(std::span<const std::uint8_t> tims, const PictureRoom &room) {
    const auto is_inside = [](const Block &block, int x, int y, int width, int height) {
        const auto bytes = static_cast<std::size_t>(block.width) * static_cast<std::size_t>(block.height) * kHalf;
        return block.x >= x && block.y >= y && block.x + block.width <= x + width && block.y + block.height <= y + height && bytes <= block.size;
    };
    std::size_t count = 0;
    for (auto picture = picture_at(tims, 0); picture; picture = picture_at(tims, picture->end)) {
        if (!is_inside(picture->pixels, room.x, room.y, room.width, room.height) ||
            (picture->palette && !is_inside(*picture->palette, room.palette_x, room.palette_y, room.palette_width, room.palette_height))) {
            return false;
        }
        count++;
    }
    return count > 0;
}

} // namespace port::mods
