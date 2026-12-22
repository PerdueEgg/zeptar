// A mod's file as its differences from the disc's own (NNNN.delta, docs/MODS.md), so that a mod can be shared without
// the game's data: the player's disc has the rest.
//
// The file, little-endian: "STDELTA1", then u64 hash and u32 size of the original, u64 hash and u32 size of the result,
// then steps to the end, each: u32 place and u32 length to copy from the original, u32 length of new bytes, those bytes.
#ifndef PORT_MODS_DELTA_HPP
#define PORT_MODS_DELTA_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace port::mods {

inline constexpr std::size_t kMostMemberBytes = 64u << 20; // a mod's file: the largest archive on the disc is under 30 MB

std::vector<std::uint8_t> make_delta(std::span<const std::uint8_t> original, std::span<const std::uint8_t> result);

// The result; nullopt with `problem` when the delta is damaged or was made from another original
std::optional<std::vector<std::uint8_t>> apply_delta(std::span<const std::uint8_t> original,
                                                     std::span<const std::uint8_t> delta, std::string &problem);

std::uint64_t hash_of(std::span<const std::uint8_t> bytes, std::uint64_t from = 0xCBF29CE484222325ull);

} // namespace port::mods

#endif
