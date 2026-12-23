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

// The room the game's program is given for an area's two models (CMakeLists.txt has the same numbers for it)
inline constexpr std::size_t kMostDrawnBytes = 0x80000, kMostWalkedBytes = 0x20000;
inline constexpr int kMostNewArea = 41; // the menus have a place for the names of areas up to this one

// "new_area" in a mod's maps/007.json, every part of which may be left out
struct NewArea {
    std::string name;          // what players read; "" none is given
    int sounds = 5, music = 5; // the disc's areas they are taken from
    int light = 0x41;          // lighting.area_mode
    std::array<int, 3> light_percent = {100, 100, 100}; // of its red, green and blue
    int sight_percent = 100;                            // of how far one sees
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

struct MapFiles {
    std::span<const std::uint8_t> blocks, drawn, walked; // area*10+1, +4 and +5
};
// What would lead the game outside the files, "" nothing
std::string map_problem(const MapFiles &map);

} // namespace port::area

#endif
