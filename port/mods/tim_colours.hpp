// Pictures (TIM files) given another colour, so that a copy looks its own without anyone drawing it. Any thread.
#ifndef PORT_MODS_TIM_COLOURS_HPP
#define PORT_MODS_TIM_COLOURS_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace port::mods {

struct Colour {
    std::uint8_t red, green, blue;
    bool operator==(const Colour &) const = default;
};

// "#40c0ff"; nullopt for anything else
std::optional<Colour> colour_from(std::string_view text);

// Every picture in the file, one TIM after another, becomes shades of `colour`, as light and dark as it was. What is see-through
// stays so. Stops where the file is not as a TIM file is.
void tint_pictures(std::span<std::uint8_t> tims, Colour colour);

// Where in video memory pictures may be put
struct PictureRoom {
    int x, y, width, height;                 // in halves (16 bits)
    int palette_x, palette_y, palette_width, palette_height;
};
// Whether the file is TIM pictures, at least one, all of them inside
bool are_pictures_within(std::span<const std::uint8_t> tims, const PictureRoom &room);

} // namespace port::mods

#endif
