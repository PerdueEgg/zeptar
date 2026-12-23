// The areas mods add by name (port/include/port/areas.h): the folder areas/sunken_hall/ of a mod is "my-mod/sunken_hall",
// and has a number of this start's only. A save keeps what has happened in them by name, as a part of the text that mods
// keep in it. Filled at start, on the main thread; read by the game after.
#ifndef PORT_MODS_NEW_AREAS_HPP
#define PORT_MODS_NEW_AREAS_HPP

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <port/areas.h>

namespace port::mods {

struct NamedArea {
    std::string key;                    // "my-mod/sunken_hall"
    std::string title;                  // what players read, in capitals
    std::vector<std::uint16_t> letters; // the same in the codes of the menus' font, with their end
};

class NewAreas {
public:
    // Gives `name` of `mod` the next number, and a title made of it: "SUNKEN HALL". What is wrong, "" nothing.
    std::string add(std::string_view mod, std::string_view name);
    // What is wrong, "" nothing: then it keeps the title it had
    std::string set_title(int number, const std::string &title);
    // "17", "sunken_hall" of `mod` itself, "other-mod/sunken_hall"; -1: there is none
    int number_of(std::string_view mod, std::string_view name) const;
    const NamedArea *find(int number) const; // nullptr: not one with a name

    void forget() { areas_.clear(); }

private:
    std::vector<NamedArea> areas_; // the first is number PORT_AREAS_FIRST
};

// Those of this start, which port/include/port/areas.h's functions answer from
NewAreas &new_areas();

// An area as saves write it: "17", or the name of a mod's; and its number now, -1 when there is no such area
std::string area_in_words(int number);
int area_from_words(std::string_view words);

// `all`, a JSON object of what each mod keeps ("" none), with the areas in it under "/areas", which no mod is called
std::string with_areas(const std::string &all);
// A save was loaded, or a new game begun (""): port_areas_kept gives what it had
void take_areas(const std::string &all);

} // namespace port::mods

#endif
