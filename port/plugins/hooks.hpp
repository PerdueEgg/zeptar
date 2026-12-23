// Replaces functions of the game: all calls of one then go to the replacement. x86-64 only.
//
// The game's code is compiled with -fpatchable-function-entry=16 (ST_HOOK_FLAGS in CMakeLists.txt): each function begins with
// 16 bytes that do nothing, and a hook writes a jump over them. What calls the function as it was is the code after them. None
// of the game's functions are inlined into another, so no call is missed. The game's thread, before the game runs.
#ifndef PORT_PLUGINS_HOOKS_HPP
#define PORT_PLUGINS_HOOKS_HPP

#include <span>
#include <string>
#include <vector>

#include "game_names.hpp"

namespace port::plugins {

class Hooks {
public:
    // `probe`: a function compiled as the game's are, whose 16 bytes the others' must be like
    Hooks(std::span<const GameName> names, void *probe) : names_(names), probe_(probe) {}

    // Hooks of several mods on one function chain: the last one's replacement runs first, and its original is the one before.
    // "" when done, else what is wrong and nothing has changed.
    std::string hook(const std::string &mod, const std::string &function, void *replacement, void **original);

private:
    struct Hooked {
        const GameName *function;
        void *replacement;             // the last
        std::vector<std::string> mods; // in the order they hooked it
    };
    std::span<const GameName> names_;
    void *probe_;
    std::vector<Hooked> hooked_;
};

} // namespace port::plugins

#endif
