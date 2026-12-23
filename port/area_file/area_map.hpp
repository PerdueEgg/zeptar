// An area's map (docs/AREA_FILES.md): blocks, each a part of its two models put somewhere, and what the game meets and sees
// from where. Parts can be taken from another map, and blocks put, moved and taken out. Bytes in, bytes out; any thread.
#ifndef PORT_AREA_MAP_HPP
#define PORT_AREA_MAP_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace port::area {

// The room the game's program is given for an area's two models (CMakeLists.txt has the same numbers for it)
inline constexpr std::size_t kMostDrawnBytes = 0x80000, kMostWalkedBytes = 0x20000;

struct MapFiles {
    std::span<const std::uint8_t> blocks, drawn, walked; // area*10+1, +4 and +5
};
// What would lead the game outside the files, "" nothing
std::string map_problem(const MapFiles &map);

class AreaMap {
public:
    // nullopt: map_problem() has one
    static std::optional<AreaMap> open(const MapFiles &files);

    MapFiles files() const { return {blocks_, drawn_, walked_}; }

    // A part of another map as one no block here is of, in both models; its number, -1: there is no room
    int add_part(const AreaMap &from, int part);
    void put_blocks(std::span<const std::uint8_t> blocks);

    // Where in the drawn model the words of a part's faces are that say what picture they show
    struct Face {
        std::size_t at;
        int corners;
    };
    std::vector<Face> drawn_faces(int part) const;
    std::span<std::uint8_t> drawn() { return drawn_; }

    // Works out from where the blocks are met and seen that are not as in `before`, an earlier state of blocks. Those that
    // would be more than the game can have round one place are taken out: their numbers.
    std::vector<int> connect(std::span<const std::uint8_t> before);

private:
    std::vector<std::uint8_t> blocks_, drawn_, walked_;
};

} // namespace port::area

#endif
