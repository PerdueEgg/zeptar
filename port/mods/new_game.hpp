// A mod's new_game.json: where the player begins, and as whom. Pure logic: what names stand for is asked.
#ifndef PORT_MODS_NEW_GAME_HPP
#define PORT_MODS_NEW_GAME_HPP

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <port/new_game.h>

namespace port::mods {

struct NewGame {
    PortNewGame told{}; // (its `items` is set by whoever hands it out)
    std::vector<PortStartItem> items;
};

struct StartPlace {
    int feet[3];
    int heading;
};

// The numbers of names: "17", "moon_blade", "other-mod/moon_blade"; -1 there is none
struct StartNames {
    std::function<int(std::string_view)> area, item, magic;
    std::function<std::optional<StartPlace>(int)> start_of; // where one comes into an area, when it says so
};

struct ReadNewGame {
    std::optional<NewGame> game; // none: it is no such file
    std::vector<std::string> problems;
};

ReadNewGame read_new_game(std::string_view json, const StartNames &names);

} // namespace port::mods

#endif
