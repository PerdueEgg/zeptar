// The parts of one of the game's model files, checked against the file's size, for the mods' code that changes models.
// Pure; any thread.
#ifndef PORT_MODEL_PARTS_HPP
#define PORT_MODEL_PARTS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace port::mods {

using Bytes = std::span<const std::uint8_t>;

inline std::uint32_t half_at(Bytes from, std::size_t at) { return from[at] | std::uint32_t{from[at + 1]} << 8; }
inline std::uint32_t word_at(Bytes from, std::size_t at) { return half_at(from, at) | half_at(from, at + 2) << 16; }

// The kinds of face in the order a part has them; `count_at`: in the part's header
struct FaceKind {
    std::size_t count_at, bytes;
    int corners;
    bool normal_each; // a normal for each corner; else one for the face
};
inline constexpr std::array<FaceKind, 4> kFaceKinds = {
    {{0x18, 20, 3, false}, {0x1C, 28, 4, false}, {0x1A, 24, 3, true}, {0x1E, 32, 4, true}}};

inline constexpr std::size_t kModelHeader = 12, kPartHeader = 40, kPointBytes = 8;

struct Part {
    std::size_t header;                     // from the file's start, as all of these
    std::size_t points, normals, faces;     // where they begin
    std::size_t point_count, normal_count;
    std::size_t faces_bytes;
};

struct Model {
    std::size_t start; // of its 12 bytes, which the parts' own offsets count from the end of
    std::vector<Part> parts;
};

// nullopt when the file is cut short or damaged
std::optional<Model> read_model(Bytes file);

} // namespace port::mods

#endif
