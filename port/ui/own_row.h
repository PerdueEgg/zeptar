// A row of the player menu's own, not a settings-file key of the shared tables: player_rows.cpp's (the mouse, the
// cheats) and general_rows.cpp's (the save slot, the updates, Quit)
#ifndef PORT_UI_OWN_ROW_H
#define PORT_UI_OWN_ROW_H

#include <cstddef>
#include <string>

#include "menu_model.h"

namespace player_menu {

struct OwnRow {
    const char *label;
    const char *help;
    RowKind kind;
    int (*get)() = nullptr; // toggle: 0 / 1; number: the value
    void (*set)(int value) = nullptr;
    int min = 0, max = 1, step = 1;              // number
    void (*describe)(int value, char *out, size_t size) = nullptr; // number: its text (nullptr: the number)
    void (*act)() = nullptr;                                       // action
    std::string (*text_now)() = nullptr; // the label (an action) or the words (a note) as they are now
    bool (*enabled)() = nullptr;         // nullptr: always
    int (*choice_count)() = nullptr;         // choice: how many, and each one's words (get, set: its index)
    std::string (*choice_text)(int choice) = nullptr;
    std::string (*note)() = nullptr; // what the help column adds under the help now
    std::string (*choice_note)(int choice) = nullptr; // the same, for the choice marked in the open list
};

} // namespace player_menu

#endif
