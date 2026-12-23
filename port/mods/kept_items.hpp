// What a save keeps of the mods' items (port/include/port/items.h, PortKeptItem), as a part of the text that mods keep in
// it: by name, so that it holds whatever numbers they have at the next start. Main thread and the game's.
#ifndef PORT_MODS_KEPT_ITEMS_HPP
#define PORT_MODS_KEPT_ITEMS_HPP

#include <string>

namespace port::mods {

// `all`, a JSON object of what each mod keeps ("" none), with the items in it under "/items", which no mod is called
std::string with_items(const std::string &all);
// A save was loaded, or a new game begun (""): port_items_kept gives what it had
void take_items(const std::string &all);

} // namespace port::mods

#endif
