// The disc's tables of names (STAT.T members 0 to 4, port/platform/names.c says how they lie), with texts of the mods' in
// place of some. Bytes in, bytes out; any thread.
#ifndef PORT_MODS_MESSAGE_TABLE_HPP
#define PORT_MODS_MESSAGE_TABLE_HPP

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace port::mods {

// Where one kind of name lies. An item's is in two tables, one for each of the menus' fonts.
struct NameTable {
    std::string_view kind; // "items", "descriptions", "creatures", "areas", "magic"
    int member;            // of COM/STAT.T
    int first;             // the message of number 0 (magic: not one after another, st_names_spell_message)
    int count;
    std::size_t longest;   // the letters a line of the menus has room for
};
std::vector<NameTable> name_tables(std::string_view kind);

// Puts texts (number -> text) in the member. Small letters are written as capitals: the game's fonts have no others.
// "" when done, else what is wrong, with the member as it was.
std::string put_names(std::vector<std::uint8_t> &member, const NameTable &table, const std::map<int, std::string> &texts);

// Which magic (bits) each ring (item number) gives, in the member that has it (kRingsMember). "" or what is wrong, as above.
inline constexpr int kRingsMember = 1;
std::string put_ring_spells(std::vector<std::uint8_t> &member, const std::map<int, unsigned> &rings);

} // namespace port::mods

#endif
