// The game's functions and variables by name: a table made from its object files at build (cmake/game_names.cmake), so that a
// name is found the same way on every system and none of the program's own are among them.
#ifndef PORT_PLUGINS_GAME_NAMES_HPP
#define PORT_PLUGINS_GAME_NAMES_HPP

#include <span>
#include <string_view>

namespace port::plugins {

struct GameName {
    const char *name;
    void *at;
    int is_function;
};

// In the order of their names
std::span<const GameName> game_names();
// nullptr when there is none
const GameName *find_name(std::span<const GameName> names, std::string_view name);

} // namespace port::plugins

#endif
