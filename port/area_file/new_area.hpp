// An area the disc does not have. A mod brings its map (FDAT.T members area*10+1, +4, +5 and +6, made by the editor);
// what else the game wants of an area is made here. docs/AREA_FILES.md. Bytes in, bytes out; any thread.
#ifndef PORT_NEW_AREA_HPP
#define PORT_NEW_AREA_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace port::area {

inline constexpr int kMostNewArea = 41; // the menus have a place for the names of areas up to this one

// "new_area" in a mod's maps/007.json, every part of which may be left out
struct NewArea {
    std::string name;          // what players read; "" none is given
    int sounds = 5, music = 5; // the disc's areas they are taken from
    int light = 0x41;          // lighting.area_mode
    struct Start {
        std::array<int, 3> feet; // the game's units
        int heading;
    };
    std::optional<Start> start; // where one comes in, for the teleport list
};
// `problems` gets a line for each part that is left out because it is wrong
NewArea read_new_area(std::string_view json, std::vector<std::string> &problems);

// The area's lists with nothing in them (area*10+3), and a title picture of nothing (area*10)
std::vector<std::uint8_t> empty_tables();
std::vector<std::uint8_t> empty_title();
// A map with nothing in it, for blocks to be put in: area*10+1, +4, +5 and +6
std::array<std::vector<std::uint8_t>, 4> empty_map();

} // namespace port::area

#endif
