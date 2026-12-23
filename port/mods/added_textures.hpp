// Textures of the mods' own models, put in memory the game itself does not have (port/render/vram_store.h, vram_added),
// so that they take no room from the disc's.
//
// A mod's model comes with a picture file (TIM) of 256 colours whose picture and palette both say they lie at (0, 512),
// a place the PlayStation has not got, and faces that count their texture coordinates from the picture's corner. Here
// the picture is given a place and the faces are pointed at it. A creature of the disc's has several pictures that lie
// where its area has room for them; here they get a place together. No game and no files; any thread.
#ifndef PORT_ADDED_TEXTURES_HPP
#define PORT_ADDED_TEXTURES_HPP

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "../area_file/area_map.hpp"

namespace port::mods {

// 16-bit pixels, two or four of a picture's to each, in 8 banks of 512 rows (VRAM_ADDED_BANKS)
inline constexpr int kMemoryWidth = 1024, kBankHeight = 512, kMemoryHeight = 8 * kBankHeight;

class AddedTextures {
public:
    AddedTextures();

    // 1 when `picture` is one that asks for a place here; the disc's own never do
    static bool asks(std::span<const std::uint8_t> picture);

    // `picture`, a disc-style one of 256 colours, made to ask for a place here; false and as it was for any other
    static bool make_ask(std::span<std::uint8_t> picture);

    // Places the picture (the same one twice takes one place) and points `model`'s faces at it. What is wrong, "" nothing; then `model` is as it was.
    std::string add(std::span<std::uint8_t> model, std::span<const std::uint8_t> picture);

    // The same for a creature of the disc's: all the pictures of its file, and its models, whose faces say where on the
    // PlayStation those lie. Empty models are passed over.
    std::string add_creature(std::span<const std::span<std::uint8_t>> models, std::span<const std::uint8_t> pictures);

    // The same for part of a map: `faces` of its drawn model, which show pictures from `video`, the PlayStation's memory as the
    // map has it. `map` is what the map is called: what was placed for it before is used again.
    std::string add_map(const std::string &map, std::span<std::uint8_t> model, std::span<const area::AreaMap::Face> faces,
                        std::span<const std::uint16_t> video);

    // The whole memory, kMemoryWidth * kMemoryHeight
    std::span<const std::uint16_t> memory() const { return memory_; }

private:
    static constexpr int kCellWidth = 32, kCellHeight = 32;
    static constexpr int kColumns = kMemoryWidth / kCellWidth, kRows = kMemoryHeight / kCellHeight;

    struct Place {
        int x, y;
    };
    // A palette of the file's, by where the file says it lies, and where it is
    struct Palette {
        Place from, to;
    };
    // A picture file placed before
    struct Placed {
        std::vector<std::uint8_t> file;
        Place pixels;
        std::vector<Palette> palettes;
    };
    bool is_free(int column, int row, int columns, int rows) const;
    void mark(int column, int row, int columns, int rows);
    // Takes room for a picture; false when there is none. One wider than a page of texture begins on one.
    bool take(int width, int height, Place &place);
    // Room for 256 colours in a row, in the first bank
    bool take_palette(Place &place);
    void put(std::span<const std::uint8_t> pixels, int width, const Place &to);
    const Placed *placed_before(std::span<const std::uint8_t> file) const;

    std::vector<std::uint16_t> memory_;
    std::vector<Placed> placed_;
    std::map<std::pair<std::string, unsigned>, Place> map_pages_, map_palettes_; // by the map's name and the face's word
    std::array<std::array<bool, kColumns>, kRows> taken_{};
    Place palette_strip_{}; // kCellHeight palettes, one a row
    int strip_used_ = kCellHeight;
};

} // namespace port::mods

#endif
