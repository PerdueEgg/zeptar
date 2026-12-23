// The kinds of item the mods add (port/include/port/items.h): their names, the numbers given to them at this start, and
// what of theirs the game's own records have no room for. Filled at start, on the main thread; read by the game after.
#ifndef PORT_MODS_NEW_ITEMS_HPP
#define PORT_MODS_NEW_ITEMS_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <port/items.h>

namespace port::mods {

struct NewItem {
    std::string key; // "my-mod/moon_blade"
    int like;        // the disc's item it is a copy of, through any of the mods' between
    std::optional<int> model, icon;         // numbers in COM/ITEM.T and COM/ICON.T; none: its like's
    std::optional<int> equip_picture; // as port_item_equip_picture has it
    std::vector<std::uint32_t> use_picture; // as port_item_use_picture gives it, empty: its like's
    std::optional<std::uint32_t> spells;
    int durability = 0; // of one that was never used
    std::array<std::string, PORT_ITEM_TEXTS> texts; // as the mod has them
    // the same in the codes of each font, with their end; empty: its like's
    std::array<std::array<std::vector<std::uint16_t>, PORT_ITEM_FONTS>, PORT_ITEM_TEXTS> codes;
};

class NewItems {
public:
    // Gives `key` of `mod` the next number, as a copy of `copy_of`: a number of the disc's, or a name given before.
    // What is wrong, "" nothing.
    std::string add(std::string_view mod, std::string_view key, std::string_view copy_of);
    // "12", "moon_blade" of `mod` itself, "other-mod/moon_blade"; -1: there is none
    int number_of(std::string_view mod, std::string_view name) const;

    NewItem *find(int number); // nullptr: not one of the mods'
    const NewItem *find(int number) const;
    int limit() const; // one past the last number
    std::span<const NewItem> all() const { return items_; }

    // `to` takes the model, pictures, texts and spells of `from`, any item, where it has none of its own
    void copy(int from, int to);
    // What is wrong, "" nothing
    std::string set_text(int number, PortItemText text, const std::string &given);
    // A TIM file
    void set_use_picture(int number, std::span<const std::uint8_t> picture);

    // The picture of the model of this number in COM/ITEM.T is in the port's memory, not loaded by the game
    void keep_picture(int model) { kept_pictures_.insert(model); }
    bool is_picture_kept(int model) const { return kept_pictures_.contains(model); }

    void forget() { *this = {}; }

private:
    std::set<int> kept_pictures_;
    std::vector<NewItem> items_; // the first is number PORT_ITEMS_FIRST
};

// Those of this start, which port/include/port/items.h's functions answer from
NewItems &new_items();

} // namespace port::mods

#endif
