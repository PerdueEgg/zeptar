// What flies when a mod's magic is cast, drawn as the mod has it. A magic's file has a model for each thing it shows: what flies, the
// glow around it, and what comes of a hit. Here one of them is changed and the others stay, so that a mod holds nothing of the disc's.
// Pure; any thread.
#ifndef PORT_SHOT_MODEL_HPP
#define PORT_SHOT_MODEL_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace port::mods {

// For the models of the magic in a hand: eight sectors, without the word at their end that the disc checks them by
inline constexpr std::size_t kMagicRoom = 0x4000 - 4;

// `models`, the file of a magic that is `like` this one of the disc's, with `shot`, a model file, as what flies. Empty when `models` has no
// such model or `shot` is none.
std::vector<std::uint8_t> with_shot(std::span<const std::uint8_t> models, int like, std::span<const std::uint8_t> shot);

// `models` without the glow around what flies; as it was where there is none
std::vector<std::uint8_t> without_glow(std::span<const std::uint8_t> models, int like);

} // namespace port::mods

#endif
