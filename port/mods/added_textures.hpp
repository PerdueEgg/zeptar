// Textures of the mods' own models, put in memory the game itself does not have (port/render/vram_store.h, vram_added),
// so that they take no room from the disc's.
//
// A mod's model comes with a picture file (TIM) of 256 colours whose picture and palette both say they lie at (0, 512),
// a place the PlayStation has not got, and faces that count their texture coordinates from the picture's corner. Here
// the picture is given a place and the faces are pointed at it. No game and no files; any thread.
#ifndef PORT_ADDED_TEXTURES_HPP
#define PORT_ADDED_TEXTURES_HPP

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace port::mods {

inline constexpr int kMemoryWidth = 1024, kMemoryHeight = 512; // 16-bit pixels, two of a picture's to each

class AddedTextures {
public:
    AddedTextures();

    // 1 when `picture` is one that asks for a place here; the disc's own never do
    static bool asks(std::span<const std::uint8_t> picture);

    // `picture`, a disc-style one of 256 colours, made to ask for a place here; false and as it was for any other
    static bool make_ask(std::span<std::uint8_t> picture);

    // Places the picture (the same one twice takes one place) and points `model`'s faces at it. What is wrong, "" nothing; then `model` is as it was.
    std::string add(std::span<std::uint8_t> model, std::span<const std::uint8_t> picture);

    // The whole memory, kMemoryWidth * kMemoryHeight
    std::span<const std::uint16_t> memory() const { return memory_; }

private:
    static constexpr int kCellWidth = 32, kCellHeight = 32, kPaletteRows = 64;
    static constexpr int kColumns = kMemoryWidth / kCellWidth, kRows = (kMemoryHeight - kPaletteRows) / kCellHeight;

    struct Place {
        int x, y;
    };
    bool is_free(int column, int row, int columns, int rows) const;
    // Takes room for a picture; false when there is none
    bool take(int width, int height, Place &place);

    // A picture placed before; what its file held
    struct Placed {
        std::vector<std::uint8_t> file;
        Place pixels, palette;
    };

    std::vector<std::uint16_t> memory_;
    std::vector<Placed> placed_;
    std::array<std::array<bool, kColumns>, kRows> taken_{};
    int palettes_ = 0;
};

} // namespace port::mods

#endif
