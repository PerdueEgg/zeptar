#include "added_textures.hpp"

#include "model_parts.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

namespace port::mods {

namespace {

constexpr int kColours = 256, kPageWidth = 64, kPageHeight = 256;
constexpr int kWidest = 128; // (256 of a picture's pixels, as far as a face can count: they may go on in the next page)
constexpr int kAskedY = kBankHeight;                              // where such a picture says it lies
constexpr std::size_t kPictureHeader = 8, kBlockHeader = 12;
constexpr std::uint32_t kPictureMark = 0x10, kPaletted = 8, kPaletted256 = 9;

// Of a face's words: the page its texture is in and where its palette is
constexpr unsigned kAddedPage = 0x800, kAddedPalette = 0x8000, k256Colours = 0x80;
constexpr unsigned kBankShift = 12;
constexpr unsigned kKept = 0x1E0; // (of the page's: how it is mixed, and how many colours)
constexpr unsigned kBlend = 0x60;
constexpr std::array<std::size_t, 4> kCorners = {0, 4, 8, 12};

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
    Block out{static_cast<int>(half_at(file, at + 4)), static_cast<int>(half_at(file, at + 6)), static_cast<int>(half_at(file, at + 8)),
              static_cast<int>(half_at(file, at + 10)), {}, 0};
    const std::size_t bytes = static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 2;
    if (bytes == 0 || word_at(file, at) != kBlockHeader + bytes || bytes > file.size() - at - kBlockHeader) {
        return std::nullopt;
    }
    out.pixels = file.subspan(at + kBlockHeader, bytes);
    out.end = at + kBlockHeader + bytes;
    return out;
}

struct Picture {
    Block palette, pixels;
};

// Any of 256 colours
std::optional<Picture> read_any_picture(Bytes file) {
    if (file.size() < kPictureHeader || word_at(file, 0) != kPictureMark || word_at(file, 4) != kPaletted256) {
        return std::nullopt;
    }
    const auto palette = block_at(file, kPictureHeader);
    const auto pixels = palette ? block_at(file, palette->end) : std::nullopt;
    if (!pixels || palette->width != kColours || palette->height != 1) {
        return std::nullopt;
    }
    return Picture{*palette, *pixels};
}

// One that asks for a place in the port's memory
std::optional<Picture> read_picture(Bytes file) {
    const auto picture = read_any_picture(file);
    return picture && picture->palette.y == kAskedY && picture->pixels.y == kAskedY ? picture : std::nullopt;
}

// Where each face's texture words begin in a model file
struct Face {
    std::size_t at;
    int corners;
};
std::vector<Face> faces_of(Bytes file, const Model &model) {
    std::vector<Face> out;
    for (const Part &part : model.parts) {
        std::size_t at = part.faces;
        for (const FaceKind &kind : kFaceKinds) {
            for (std::uint32_t left = half_at(file, part.header + kind.count_at); left > 0; left--, at += kind.bytes) {
                out.push_back({at, kind.corners});
            }
        }
    }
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

bool AddedTextures::make_ask(std::span<std::uint8_t> file) {
    const auto picture = read_any_picture(file);
    if (!picture) {
        return false;
    }
    for (const std::size_t block : {kPictureHeader, picture->palette.end}) {
        put_half(file, block + 4, 0);
        put_half(file, block + 6, kAskedY);
    }
    return true;
}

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

void AddedTextures::mark(int column, int row, int columns, int rows) {
    for (int y = row; y < row + rows; y++) {
        std::fill_n(taken_[static_cast<std::size_t>(y)].begin() + column, columns, true);
    }
}

bool AddedTextures::take(int width, int height, Place &place) {
    const int columns = cells(width, kCellWidth), rows = cells(height, kCellHeight);
    for (int row = kRows - rows; row >= 0; row--) { // (from the last bank: the first is wanted for palettes)
        if (row * kCellHeight % kPageHeight + height > kPageHeight) {
            continue; // (a face counts 256 rows from its page's top)
        }
        for (int column = 0; column + columns <= kColumns; column++) {
            const int in_page = column * kCellWidth % kPageWidth;
            const bool can_be_counted = width > kPageWidth ? in_page == 0 : in_page + width <= kPageWidth;
            if (can_be_counted && is_free(column, row, columns, rows)) {
                mark(column, row, columns, rows);
                place = {column * kCellWidth, row * kCellHeight};
                return true;
            }
        }
    }
    return false;
}

bool AddedTextures::take_palette(Place &place) {
    constexpr int kStripColumns = kColours / kCellWidth;
    if (strip_used_ == kCellHeight) {
        for (int row = 0; row < kBankHeight / kCellHeight && strip_used_ != 0; row++) {
            for (int column = 0; column < kColumns; column += kStripColumns) {
                if (is_free(column, row, kStripColumns, 1)) {
                    mark(column, row, kStripColumns, 1);
                    palette_strip_ = {column * kCellWidth, row * kCellHeight};
                    strip_used_ = 0;
                    break;
                }
            }
        }
        if (strip_used_ != 0) {
            return false;
        }
    }
    place = {palette_strip_.x, palette_strip_.y + strip_used_++};
    return true;
}

void AddedTextures::put(Bytes pixels, int width, const Place &to) {
    const std::size_t count = pixels.size() / 2;
    for (std::size_t i = 0; i < count; i++) {
        const std::size_t x = i % static_cast<std::size_t>(width), y = i / static_cast<std::size_t>(width);
        memory_[(static_cast<std::size_t>(to.y) + y) * kMemoryWidth + static_cast<std::size_t>(to.x) + x] =
            static_cast<std::uint16_t>(half_at(pixels, i * 2));
    }
}

const AddedTextures::Placed *AddedTextures::placed_before(Bytes file) const {
    const auto same = std::ranges::find_if(placed_, [&file](const Placed &one) { return std::ranges::equal(one.file, file); });
    return same != placed_.end() ? &*same : nullptr;
}

namespace {

constexpr const char *kNoRoom = "there is no room for its picture: the mods have too many, or too large ones";

unsigned page_word(int x, int y) {
    return static_cast<unsigned>(x / kPageWidth) | static_cast<unsigned>(y % kBankHeight / kPageHeight) << 4 | kAddedPage |
           static_cast<unsigned>(y / kBankHeight) << kBankShift;
}
unsigned palette_word(int x, int y) { return static_cast<unsigned>(x / 16) | static_cast<unsigned>(y) << 6 | kAddedPalette; }

// Moves the place each corner of a face shows by so many of the picture's own pixels
void move_corners(std::span<std::uint8_t> model, const Face &face, int right, int down) {
    for (int corner = 0; corner < face.corners; corner++) {
        const std::size_t at = face.at + kCorners[static_cast<std::size_t>(corner)];
        model[at] = static_cast<std::uint8_t>(model[at] + right);
        model[at + 1] = static_cast<std::uint8_t>(model[at + 1] + down);
    }
}

} // namespace

std::string AddedTextures::add(std::span<std::uint8_t> model, Bytes file) {
    const auto picture = read_picture(file);
    if (!picture) {
        return "its picture is not one of 256 colours for a mod's model";
    }
    const Block &pixels = picture->pixels;
    const auto parts = read_model(model);
    if (!parts) {
        return "the model is damaged";
    }
    const std::vector<Face> faces = faces_of(model, *parts);
    for (const Face &face : faces) {
        for (int corner = 0; corner < face.corners; corner++) {
            const std::size_t at = face.at + kCorners[static_cast<std::size_t>(corner)];
            if (model[at] >= pixels.width * 2 || model[at + 1] >= pixels.height) {
                return "the model reaches past its picture";
            }
        }
    }
    const Placed *placed = placed_before(file);
    if (placed == nullptr) {
        Placed made{{file.begin(), file.end()}, {}, std::vector<Palette>(1)};
        if (pixels.width > kWidest || pixels.height > kPageHeight || !take_palette(made.palettes[0].to) ||
            !take(pixels.width, pixels.height, made.pixels)) {
            return kNoRoom;
        }
        put(pixels.pixels, pixels.width, made.pixels);
        put(picture->palette.pixels, kColours, made.palettes[0].to);
        placed_.push_back(std::move(made));
        placed = &placed_.back();
    }
    const Place place = placed->pixels, palette = placed->palettes[0].to;
    for (const Face &face : faces) {
        put_half(model, face.at + 2, palette_word(palette.x, palette.y));
        put_half(model, face.at + 6, page_word(place.x, place.y) | k256Colours | (half_at(model, face.at + 6) & kBlend));
        move_corners(model, face, place.x % kPageWidth * 2, place.y % kPageHeight);
    }
    return "";
}

namespace {

// The pictures of a creature's file, one after another, and the pages they lie in
struct Sheet {
    std::vector<Picture> pictures;
    int left = kMemoryWidth, top = kBankHeight, right = 0, bottom = 0; // (`left`: where a page begins)
};

std::optional<Sheet> read_sheet(Bytes file) {
    Sheet out;
    std::size_t at = 0;
    while (at + kPictureHeader <= file.size() && word_at(file, at) == kPictureMark) {
        const std::uint32_t kind = word_at(file, at + 4);
        const auto palette = kind == kPaletted || kind == kPaletted256 ? block_at(file, at + kPictureHeader) : std::nullopt;
        const auto pixels = palette ? block_at(file, palette->end) : std::nullopt;
        if (!pixels || palette->height != 1 || palette->width > kColours || pixels->x + pixels->width > kMemoryWidth ||
            pixels->y + pixels->height > kBankHeight) {
            return std::nullopt;
        }
        out.pictures.push_back({*palette, *pixels});
        out.left = std::min(out.left, pixels->x / kPageWidth * kPageWidth);
        out.top = std::min(out.top, pixels->y);
        out.right = std::max(out.right, pixels->x + pixels->width);
        out.bottom = std::max(out.bottom, pixels->y + pixels->height);
        at = pixels->end;
    }
    const bool in_one_row_of_pages = out.top / kPageHeight == (out.bottom - 1) / kPageHeight;
    return out.pictures.empty() || !in_one_row_of_pages ? std::nullopt : std::optional(std::move(out));
}

// How many of a picture's pixels are in one here
int pixels_in_one(unsigned page) { return (page & 0x180) == 0 ? 4 : 2; }

// Whether every corner of the face is in the sheet, a picture's far edge with it
bool is_in_sheet(Bytes model, const Face &face, const Sheet &sheet) {
    const unsigned page = half_at(model, face.at + 6);
    const int x = static_cast<int>(page & 15) * kPageWidth, y = static_cast<int>(page >> 4 & 1) * kPageHeight;
    for (int corner = 0; corner < face.corners; corner++) {
        const std::size_t at = face.at + kCorners[static_cast<std::size_t>(corner)];
        const int right = x + model[at] / pixels_in_one(page), down = y + model[at + 1];
        if (right < sheet.left || right > sheet.right || down < sheet.top || down > sheet.bottom) {
            return false;
        }
    }
    return (page & kAddedPage) == 0;
}

} // namespace

std::string AddedTextures::add_creature(std::span<const std::span<std::uint8_t>> models, Bytes file) {
    const auto sheet = read_sheet(file);
    if (!sheet) {
        return "its pictures are not as a creature's are";
    }
    std::vector<std::vector<Face>> faces;
    for (const std::span<std::uint8_t> model : models) {
        const auto parts = model.empty() ? std::nullopt : read_model(model);
        faces.push_back(parts ? faces_of(model, *parts) : std::vector<Face>());
        if ((!parts && !model.empty()) ||
            !std::ranges::all_of(faces.back(), [&](const Face &face) { return is_in_sheet(model, face, *sheet); })) {
            return "its model is damaged, or shows what is not in its pictures";
        }
    }
    const Placed *placed = placed_before(file);
    if (placed == nullptr) {
        Placed made{{file.begin(), file.end()}, {}, {}};
        if (!take(sheet->right - sheet->left, sheet->bottom - sheet->top, made.pixels)) {
            return kNoRoom;
        }
        for (const auto &[palette, pixels] : sheet->pictures) {
            put(pixels.pixels, pixels.width, {made.pixels.x + pixels.x - sheet->left, made.pixels.y + pixels.y - sheet->top});
            const auto known = std::ranges::find_if(made.palettes, [&palette = palette](const Palette &one) { return one.from.x == palette.x && one.from.y == palette.y; });
            Place to = known != made.palettes.end() ? known->to : Place{};
            if (known == made.palettes.end()) {
                if (!take_palette(to)) {
                    return kNoRoom;
                }
                made.palettes.push_back({{palette.x, palette.y}, to});
            }
            put(palette.pixels, palette.width, to);
        }
        placed_.push_back(std::move(made));
        placed = &placed_.back();
    }
    for (std::size_t i = 0; i < models.size(); i++) {
        for (const Face &face : faces[i]) {
            const std::span<std::uint8_t> model = models[i];
            const unsigned page = half_at(model, face.at + 6), colours = half_at(model, face.at + 2);
            const int x = placed->pixels.x + static_cast<int>(page & 15) * kPageWidth - sheet->left;
            const auto palette = std::ranges::find_if(placed->palettes, [colours](const Palette &one) { return (palette_word(one.from.x, one.from.y) & ~kAddedPalette) == colours; });
            const Place &to = (palette != placed->palettes.end() ? *palette : placed->palettes.front()).to;
            put_half(model, face.at + 2, palette_word(to.x, to.y));
            put_half(model, face.at + 6, page_word(x, placed->pixels.y) | (page & kKept));
            move_corners(model, face, x % kPageWidth * pixels_in_one(page), placed->pixels.y % kPageHeight - sheet->top % kPageHeight);
        }
    }
    return "";
}

std::string AddedTextures::add_map(const std::string &map, std::span<std::uint8_t> model, std::span<const area::AreaMap::Face> faces,
                                   std::span<const std::uint16_t> video) {
    constexpr unsigned kWhichPage = 0x1F, kDepth = 0x180, kDirect = 0x100;
    constexpr int kFewColours = 16;
    if (video.size() < static_cast<std::size_t>(kMemoryWidth) * kBankHeight) {
        return "it has no pictures";
    }
    // (a place of the PlayStation's memory to one here; what lies past its end begins again at its left)
    const auto copy = [&](int x, int y, int width, int height, const Place &to) {
        for (int i = 0; i < width * height; i++) {
            const int from_x = (x + i % width) % kMemoryWidth, from_y = (y + i / width) % kBankHeight;
            memory_[static_cast<std::size_t>(to.y + i / width) * kMemoryWidth + static_cast<std::size_t>(to.x + i % width)] =
                video[static_cast<std::size_t>(from_y) * kMemoryWidth + static_cast<std::size_t>(from_x)];
        }
    };
    for (const auto &[at, corners] : faces) {
        const unsigned page = half_at(model, at + 6), colours = half_at(model, at + 2);
        if ((page & kAddedPage) != 0) {
            continue; // (placed already)
        }
        if ((page & kDepth) >= kDirect) {
            return "it has a picture without a palette";
        }
        const bool is_wide = (page & kDepth) != 0;
        const auto [where, is_new] = map_pages_.try_emplace({map, page & (kWhichPage | kDepth)});
        if (is_new) {
            const int width = is_wide ? kWidest : kPageWidth;
            if (!take(width, kPageHeight, where->second)) {
                map_pages_.erase(where);
                return kNoRoom;
            }
            copy(static_cast<int>(page & 15) * kPageWidth, static_cast<int>(page >> 4 & 1) * kPageHeight, width, kPageHeight, where->second);
        }
        const auto [palette, is_new_palette] = map_palettes_.try_emplace({map, colours << 1 | (is_wide ? 1U : 0U)});
        if (is_new_palette) {
            if (!take_palette(palette->second)) {
                map_palettes_.erase(palette);
                return kNoRoom;
            }
            copy(static_cast<int>(colours & 63) * 16, static_cast<int>(colours >> 6), is_wide ? kColours : kFewColours, 1, palette->second);
        }
        put_half(model, at + 2, palette_word(palette->second.x, palette->second.y));
        put_half(model, at + 6, page_word(where->second.x, where->second.y) | (page & kKept));
    }
    return "";
}

} // namespace port::mods
