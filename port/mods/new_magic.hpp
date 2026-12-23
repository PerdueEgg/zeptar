// The player's magic the mods add (port/include/port/magic.h): their names, the numbers given to them at this start, their
// texts and files, and which rings give them. Filled at start, on the main thread; read by the game after.
#ifndef PORT_MODS_NEW_MAGIC_HPP
#define PORT_MODS_NEW_MAGIC_HPP

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <port/magic.h>

#include "tim_colours.hpp"

namespace port::mods {

// A model of a mod's own and its picture (added_textures.hpp); empty: none
struct ShotFiles {
    std::vector<std::uint8_t> model, picture;
};

struct NewMagic {
    std::string key; // "my-mod/frost"
    int like;        // the disc's magic it is a copy of, through any of the mods' between
    std::array<std::vector<std::uint8_t>, PORT_MAGIC_FILES> files; // its own; empty: its like's
    ShotFiles shot;                                                // what flies, in place of that in its models
    std::optional<bool> glows;                                     // with the disc's glow around it; nothing said: yes
    std::optional<Colour> tint;                                    // of its pictures and icon, whosever they are
    std::array<std::string, PORT_ITEM_TEXTS> texts;                // as the mod has them
    std::array<std::array<std::vector<std::uint16_t>, PORT_ITEM_FONTS>, PORT_ITEM_TEXTS> codes; // as port_magic_text gives them
    std::array<int, PORT_MAGIC_FILES> members{};                   // where its files are in their archives, set at the end
};

class NewMagics {
public:
    // Gives `key` of `mod` the next number, as a copy of `copy_of`: a number of the disc's, or a name given before.
    // What is wrong, "" nothing.
    std::string add(std::string_view mod, std::string_view key, std::string_view copy_of);
    // "3", "frost" of `mod` itself, "other-mod/frost"; -1: there is none
    int number_of(std::string_view mod, std::string_view name) const;

    NewMagic *find(int number); // nullptr: not one of the mods'
    const NewMagic *find(int number) const;
    int limit() const; // one past the last number
    std::span<const NewMagic> all() const { return magics_; }

    // `to` takes the files, tint and texts of `from`, where it has none of its own
    void copy(int from, int to);
    // What is wrong, "" nothing
    std::string set_text(int number, PortItemText text, const std::string &given);
    // One of its files, "" when it can be used
    std::string set_file(int number, PortMagicFile file, std::vector<std::uint8_t> bytes);

    // `ring`, an item, gives these beside the disc's, instead of what it gave before
    void teach(int ring, std::vector<int> magics) { rings_[ring] = std::move(magics); }
    // What a ring gives of the mods'; nullptr: nothing was said of that one
    const std::vector<int> *given_by(int ring) const;

    void forget() { *this = {}; }

private:
    std::vector<NewMagic> magics_; // the first is number PORT_MAGIC_FIRST
    std::map<int, std::vector<int>> rings_;
};

// Those of this start, which port/include/port/magic.h's functions answer from
NewMagics &new_magic();

} // namespace port::mods

#endif
