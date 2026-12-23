// What a save keeps of the things mods add to areas (port/include/port/area_room.h, PortKeptThing), as a part of the text
// that mods keep in it: by name, so that it holds whatever numbers they have at the next start. Main thread and the game's.
#ifndef PORT_MODS_KEPT_THINGS_HPP
#define PORT_MODS_KEPT_THINGS_HPP

#include <string>

#include <port/area_room.h>

namespace port::mods {

// At the start: the thing with this number is the one the mod calls `id`
void name_thing(PortThingKind kind, int area, int number, const std::string &mod, const std::string &id);

// `all`, a JSON object of what each mod keeps ("" none), with these things in it under "/things", which no mod is called
std::string with_things(const std::string &all);
// A save was loaded, or a new game begun (""): port_things_kept gives what it had
void take_things(const std::string &all);

} // namespace port::mods

#endif
