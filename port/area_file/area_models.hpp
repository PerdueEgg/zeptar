// The disc's models as triangles, for the editor's export: a part of an area's model, of the one the player walks on, and
// a creature, object or item standing as its first animation begins. In the game's units, y downward. Any thread.
#ifndef PORT_AREA_MODELS_HPP
#define PORT_AREA_MODELS_HPP

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace port::area {

struct Vertex {
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
    std::array<std::uint8_t, 2> uv{}; // pixels of its texture page
};

struct Surface {
    std::string kind;          // of a walked-on model's: "floor", "wall", "ceiling", "water", "hazard"; "" one that is drawn
    int page = 0, clut = 0;    // its texture words
    bool see_through = false;  // drawn over what is behind as `page` says
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> triangles; // three vertices each
};
using Model = std::vector<Surface>;

int part_count(std::span<const std::uint8_t> model);
// A part's drawn faces; empty when the file is damaged there or it has none
Model drawn_part(std::span<const std::uint8_t> model, int part);
// Its faces that are walked on or into, by what they are
Model walked_part(std::span<const std::uint8_t> model, int part);
// A model file with its animations (creatures', objects' and items')
Model standing_model(std::span<const std::uint8_t> file);

} // namespace port::area

#endif
