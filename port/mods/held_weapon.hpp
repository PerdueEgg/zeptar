// A weapon or shield of a mod's own in the player's hand. The game's model of a hand has the weapon as its first part, then
// the arm; here a mod's mesh takes the place of that part, so that the arm, the swing and the sounds stay the game's, and
// a mod holds nothing of the disc's. Pure; any thread.
#ifndef PORT_HELD_WEAPON_HPP
#define PORT_HELD_WEAPON_HPP

#include <cstdint>
#include <span>
#include <vector>

namespace port::mods {

// The hand's file with `weapon`, a model file of one part, in it. As a model lying on the floor it has its grip at the
// origin and points up (-y), its edge or head to +x; a shield's front is to -z. Empty when either cannot be used, as a two-handed weapon's, which
// has the arms in its one part.
std::vector<std::uint8_t> with_weapon(std::span<const std::uint8_t> hand, std::span<const std::uint8_t> weapon);

} // namespace port::mods

#endif
