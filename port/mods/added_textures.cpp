#include "added_textures.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

namespace port::mods {

namespace {

using Bytes = std::span<const std::uint8_t>;

constexpr int kColours = 256, kPageWidth = 64, kPageHeight = 256; // (a page is 256 of a picture's pixels, 4 kPageWidth)
constexpr int kAskedY = kMemoryHeight;                            // where such a picture says it lies
constexpr std::size_t kPictureHeader = 8, kBlockHeader = 12;

std::uint32_t half(Bytes from, std::size_t at) { return from[at] | std::uint32_t{from[at + 1]} << 8; }
std::uint32_t word(Bytes from, std::size_t at) { return half(from, at) | half(from, at + 2) << 16; }

struct Block {
    int x, y, width, height;
    Bytes pixels;
    std::size_t end;
};

// A picture file's palette or its picture; nullopt when it is not whole
std::optional<Block> block_at(Bytes file, std::size_t at) {
    if (at + kBlockHeader > file.size()) {
        return std::nullopt;
    }
    Block out{static_cast<int>(half(file, at + 4)), static_cast<int>(half(file, at + 6)), static_cast<int>(half(file, at + 8)),
              static_cast<int>(half(file, at + 10)), {}, 0};
    const std::size_t bytes = static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 2;
    if (bytes == 0 || word(file, at) != kBlockHeader + bytes || bytes > file.size() - at - kBlockHeader) {
        return std::nullopt;
    }
    out.pixels = file.subspan(at + kBlockHeader, bytes);
    out.end = at + kBlockHeader + bytes;
    return out;
}

struct Picture {
    Block palette, pixels;
};

std::optional<Picture> read_picture(Bytes file) {
    constexpr std::uint32_t kMark = 0x10, kPaletted256 = 9;
    if (file.size() < kPictureHeader || word(file, 0) != kMark || word(file, 4) != kPaletted256) {
        return std::nullopt;
    }
    const auto palette = block_at(file, kPictureHeader);
    const auto pixels = palette ? block_at(file, palette->end) : std::nullopt;
    if (!pixels || palette->y != kAskedY || pixels->y != kAskedY || palette->width != kColours || palette->height != 1) {
        return std::nullopt;
    }
    return Picture{*palette, *pixels};
}

// Where each face's texture words begin in a model file (port/area_file/area_models.cpp has the format); empty with
// `whole` false when the file is cut short or damaged
struct Face {
    std::size_t at;
    int corners;
};
std::vector<Face> faces_of(Bytes model, bool &whole) {
    constexpr std::size_t kFileHeader = 12, kModelHeader = 12, kPartHeader = 40;
    struct Kind {
        std::size_t count_at, bytes;
        int corners;
    };
    constexpr std::array<Kind, 4> kKinds = {{{0x18, 20, 3}, {0x1C, 28, 4}, {0x1A, 24, 3}, {0x1E, 32, 4}}};
    std::vector<Face> out;
    whole = false;
    if (model.size() < kFileHeader) {
        return out;
    }
    const std::size_t start = word(model, 8);
    if (start > model.size() || model.size() - start < kModelHeader) {
        return out;
    }
    const Bytes body = model.subspan(start + kModelHeader);
    const std::size_t parts = word(model, start + 8);
    if (parts > body.size() / kPartHeader) {
        return out;
    }
    for (std::size_t part = 0; part < parts; part++) {
        const std::size_t header = part * kPartHeader;
        std::size_t at = word(body, header + 0x10);
        for (const Kind &kind : kKinds) {
            const std::size_t count = half(body, header + kind.count_at);
            if (at > body.size() || count * kind.bytes > body.size() - at) {
                out.clear();
                return out;
            }
            for (std::size_t i = 0; i < count; i++, at += kind.bytes) {
                out.push_back({start + kModelHeader + at, kind.corners});
            }
        }
    }
    whole = true;
    return out;
}

void put_half(std::span<std::uint8_t> to, std::size_t at, unsigned value) {
    to[at] = static_cast<std::uint8_t>(value);
    to[at + 1] = static_cast<std::uint8_t>(value >> 8);
}

int cells(int length, int cell) { return (length + cell - 1) / cell; }

} // namespace

AddedTextures::AddedTextures() : memory_(static_cast<std::size_t>(kMemoryWidth) * kMemoryHeight) {}

bool AddedTextures::asks(Bytes picture) { return read_picture(picture).has_value(); }

bool AddedTextures::is_free(int column, int row, int columns, int rows) const {
    for (int y = row; y < row + rows; y++) {
        for (int x = column; x < column + columns; x++) {
            if (taken_[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)]) {
                return false;
            }
        }
    }
    return true;
}

bool AddedTextures::take(int width, int height, Place &place) {
    const int columns = cells(width, kCellWidth), rows = cells(height, kCellHeight);
    for (int row = 0; row + rows <= kRows; row++) {
        if (row * kCellHeight % kPageHeight + height > kPageHeight) {
            continue; // (a face counts 256 rows from its page's top)
        }
        for (int column = 0; column + columns <= kColumns; column++) {
            const int in_page = column * kCellWidth % kPageWidth;
            if ((in_page + width) * 2 > kColours || !is_free(column, row, columns, rows)) {
                continue;
            }
            for (int y = row; y < row + rows; y++) {
                const auto first = taken_[static_cast<std::size_t>(y)].begin() + column;
                std::fill(first, first + columns, true);
            }
            place = {column * kCellWidth, row * kCellHeight};
            return true;
        }
    }
    return false;
}

std::string AddedTextures::add(std::span<std::uint8_t> model, Bytes file) {
    constexpr unsigned kAddedPage = 0x800, kAddedPalette = 0x8000, k256Colours = 0x80;
    constexpr unsigned kBlend = 0x60; // (of a face's page word: how it is mixed, kept)
    constexpr std::array<std::size_t, 4> kCorners = {0, 4, 8, 12};
    constexpr int kPalettesInRow = kMemoryWidth / kColours;
    const auto picture = read_picture(file);
    if (!picture) {
        return "its picture is not one of 256 colours for a mod's model";
    }
    const Block &pixels = picture->pixels;
    bool whole = false;
    const std::vector<Face> faces = faces_of(model, whole);
    if (!whole) {
        return "the model is damaged";
    }
    for (const Face &face : faces) {
        for (int corner = 0; corner < face.corners; corner++) {
            const std::size_t at = face.at + kCorners[static_cast<std::size_t>(corner)];
            if (model[at] >= pixels.width * 2 || model[at + 1] >= pixels.height) {
                return "the model reaches past its picture";
            }
        }
    }
    Place place{};
    if (palettes_ == kPaletteRows * kPalettesInRow || pixels.width * 2 > kColours || pixels.height > kPageHeight ||
        !take(pixels.width, pixels.height, place)) {
        return "there is no room for its picture: the mods have too many, or too large ones";
    }
    const Place palette = {palettes_ % kPalettesInRow * kColours, kMemoryHeight - kPaletteRows + palettes_ / kPalettesInRow};
    palettes_++;
    const auto copy = [this](const Block &from, const Place &to) {
        for (int y = 0; y < from.height; y++) {
            for (int x = 0; x < from.width; x++) {
                const std::size_t source = (static_cast<std::size_t>(y) * static_cast<std::size_t>(from.width) + static_cast<std::size_t>(x)) * 2;
                memory_[static_cast<std::size_t>(to.y + y) * kMemoryWidth + static_cast<std::size_t>(to.x + x)] =
                    static_cast<std::uint16_t>(half(from.pixels, source));
            }
        }
    };
    copy(pixels, place);
    copy(picture->palette, palette);
    const unsigned page = static_cast<unsigned>(place.x / kPageWidth) | static_cast<unsigned>(place.y / kPageHeight) << 4;
    const int left = place.x % kPageWidth * 2, top = place.y % kPageHeight;
    for (const Face &face : faces) {
        put_half(model, face.at + 2, static_cast<unsigned>(palette.x / 16) | static_cast<unsigned>(palette.y) << 6 | kAddedPalette);
        put_half(model, face.at + 6, page | k256Colours | kAddedPage | (half(model, face.at + 6) & kBlend));
        for (int corner = 0; corner < face.corners; corner++) {
            const std::size_t at = face.at + kCorners[static_cast<std::size_t>(corner)];
            model[at] = static_cast<std::uint8_t>(model[at] + left);
            model[at + 1] = static_cast<std::uint8_t>(model[at + 1] + top);
        }
    }
    return "";
}

} // namespace port::mods
