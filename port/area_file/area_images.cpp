#include "area_images.hpp"

#include <algorithm>

namespace port::area {

namespace {

constexpr int kWide = 1024, kHigh = 512;
constexpr std::size_t kImageHeader = 16; // the rectangle, twice
constexpr std::size_t kImageRun = 0x8000;

int word(std::span<const std::uint8_t> from, std::size_t at) { return from[at] | from[at + 1] << 8; }

std::uint32_t long_word(std::span<const std::uint8_t> from, std::size_t at) {
    return static_cast<std::uint32_t>(word(from, at)) | static_cast<std::uint32_t>(word(from, at + 2)) << 16;
}

std::array<int, 4> rectangle(std::span<const std::uint8_t> from, std::size_t at) {
    return {word(from, at), word(from, at + 2), word(from, at + 4), word(from, at + 6)};
}

// 15 bits of colour; 0 is a hole
std::array<std::uint8_t, 4> colour_of(int value) {
    const auto wide = [](int five) { return static_cast<std::uint8_t>(five << 3 | five >> 2); };
    return {wide(value & 31), wide(value >> 5 & 31), wide(value >> 10 & 31), static_cast<std::uint8_t>(value == 0 ? 0 : 255)};
}

} // namespace

VideoMemory::VideoMemory() : words_(static_cast<std::size_t>(kWide) * kHigh) {}

std::uint16_t VideoMemory::at(int x, int y) const {
    return words_[static_cast<std::size_t>(y % kHigh) * kWide + static_cast<std::size_t>(x % kWide)];
}

// Its bytes, 0 when `pixels` has not all of it or it lies outside
std::size_t VideoMemory::put(std::span<const std::uint8_t> pixels, const std::array<int, 4> &where) {
    const auto [left, top, width, height] = where;
    const std::size_t bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 2;
    if (bytes == 0 || bytes > pixels.size() || left + width > kWide || top + height > kHigh) {
        return 0;
    }
    for (std::size_t i = 0; i < bytes / 2; i++) {
        const std::size_t x = static_cast<std::size_t>(left) + i % static_cast<std::size_t>(width);
        const std::size_t y = static_cast<std::size_t>(top) + i / static_cast<std::size_t>(width);
        words_[y * kWide + x] = static_cast<std::uint16_t>(word(pixels, i * 2));
    }
    return bytes;
}

// The game reads such a file a run of sectors at a time. A row that a run cuts off begins again in the next one, and no
// header lies across two.
void VideoMemory::load_images(std::span<const std::uint8_t> file) {
    constexpr int kLast = 0xFFFF;
    std::array<int, 4> rest{}; // of the image being read: its rows still to come
    for (; !file.empty(); file = file.subspan(std::min(file.size(), kImageRun))) {
        std::span<const std::uint8_t> run = file.first(std::min(file.size(), kImageRun));
        while (true) {
            auto &[left, top, width, height] = rest;
            if (height == 0) {
                if (run.size() < kImageHeader) {
                    break;
                }
                rest = rectangle(run, 0);
                if (rest != rectangle(run, 8) || width == 0 || height == 0 || left == kLast) {
                    return;
                }
                run = run.subspan(kImageHeader);
            }
            const std::size_t row = static_cast<std::size_t>(width) * 2;
            const int rows = static_cast<int>(std::min(static_cast<std::size_t>(height), run.size() / row));
            if (rows > 0 && put(run, {left, top, width, rows}) == 0) {
                return;
            }
            run = run.subspan(row * static_cast<std::size_t>(rows));
            top += rows;
            height -= rows;
            if (height > 0) {
                break;
            }
        }
    }
}

void VideoMemory::load_tims(std::span<const std::uint8_t> file) {
    constexpr std::uint32_t kTim = 0x10, kHasPalette = 8;
    constexpr std::size_t kTimHeader = 8, kBlockHeader = 12;
    while (file.size() >= kTimHeader && long_word(file, 0) == kTim) {
        const int blocks = (long_word(file, 4) & kHasPalette) != 0 ? 2 : 1;
        file = file.subspan(kTimHeader);
        for (int i = 0; i < blocks; i++) {
            const std::size_t bytes = file.size() < kBlockHeader ? 0 : put(file.subspan(kBlockHeader), rectangle(file, 4));
            if (bytes == 0) {
                return;
            }
            file = file.subspan(kBlockHeader + bytes);
        }
    }
}

bool VideoMemory::has_palette(int clut) const {
    constexpr int kColours = 16; // (the fewest a palette has)
    for (int i = 0; i < kColours; i++) {
        if (at((clut & 63) * 16 + i, clut >> 6 & 511) != 0) {
            return true;
        }
    }
    return false;
}

Picture VideoMemory::picture(int page, int clut, const Box &box) const {
    const int depth = page >> 7 & 3; // 0: 16 colours, 1: 256, 2: no palette
    Picture out;
    if (depth > 1) {
        return out;
    }
    const int left = (page & 15) * 64, top = (page >> 4 & 1) * 256;
    const int per_word = depth == 0 ? 4 : 2, bits = depth == 0 ? 4 : 8;
    for (int i = 0; i < 1 << bits; i++) {
        out.palette.push_back(colour_of(at((clut & 63) * 16 + i, clut >> 6 & 511)));
    }
    out.width = box.right - box.left;
    out.height = box.bottom - box.top;
    for (int y = box.top; y < box.bottom; y++) {
        for (int x = box.left; x < box.right; x++) {
            out.pixels.push_back(static_cast<std::uint8_t>(at(left + x / per_word, top + y) >> (x % per_word * bits) & ((1 << bits) - 1)));
        }
    }
    return out;
}

// ---- PNG ----------------------------------------------------------------------------------------------------------

namespace {

void put_big(std::vector<std::uint8_t> &out, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

std::uint32_t crc_of(std::span<const std::uint8_t> bytes) {
    std::uint32_t crc = 0xFFFFFFFF;
    for (const std::uint8_t byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1) != 0 ? crc >> 1 ^ 0xEDB88320 : crc >> 1;
        }
    }
    return ~crc;
}

void add_chunk(std::vector<std::uint8_t> &out, const char *name, std::span<const std::uint8_t> bytes) {
    put_big(out, static_cast<std::uint32_t>(bytes.size()));
    const std::size_t from = out.size();
    out.insert(out.end(), name, name + 4);
    out.insert(out.end(), bytes.begin(), bytes.end());
    put_big(out, crc_of(std::span(out).subspan(from)));
}

// zlib's format with the bytes as they are
std::vector<std::uint8_t> stored(std::span<const std::uint8_t> bytes) {
    constexpr std::size_t kMost = 65535;
    std::vector<std::uint8_t> out = {0x78, 0x01};
    std::uint32_t a = 1, b = 0;
    for (const std::uint8_t byte : bytes) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    do {
        const auto run = bytes.first(std::min(bytes.size(), kMost));
        bytes = bytes.subspan(run.size());
        const auto size = static_cast<std::uint32_t>(run.size());
        for (const std::uint32_t value : {bytes.empty() ? 1U : 0U, size & 0xFF, size >> 8, ~size & 0xFF, ~size >> 8 & 0xFF}) {
            out.push_back(static_cast<std::uint8_t>(value));
        }
        out.insert(out.end(), run.begin(), run.end());
    } while (!bytes.empty());
    put_big(out, b << 16 | a);
    return out;
}

} // namespace

std::vector<std::uint8_t> png_of(const Picture &picture) {
    std::vector<std::uint8_t> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<std::uint8_t> head, colours, opacities, rows;
    put_big(head, static_cast<std::uint32_t>(picture.width));
    put_big(head, static_cast<std::uint32_t>(picture.height));
    head.insert(head.end(), {8, 3, 0, 0, 0}); // 8 bits, palette
    for (const auto &colour : picture.palette) {
        colours.insert(colours.end(), colour.begin(), colour.begin() + 3);
        opacities.push_back(colour[3]);
    }
    const auto width = static_cast<std::size_t>(picture.width);
    for (std::size_t at = 0; at < picture.pixels.size(); at += width) {
        rows.push_back(0); // (no filter)
        const auto row = std::span(picture.pixels).subspan(at, width);
        rows.insert(rows.end(), row.begin(), row.end());
    }
    add_chunk(out, "IHDR", head);
    add_chunk(out, "PLTE", colours);
    add_chunk(out, "tRNS", opacities);
    add_chunk(out, "IDAT", stored(rows));
    add_chunk(out, "IEND", {});
    return out;
}

} // namespace port::area
