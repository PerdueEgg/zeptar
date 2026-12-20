// A save in words, for the Load and Save screens (port/ui/save_screen.cpp) and F1's General (port/ui/general_rows.cpp)
#ifndef PORT_UI_SAVE_TEXT_H
#define PORT_UI_SAVE_TEXT_H

#include <cstdint>
#include <string>

namespace player_menu {

// when it was written: "Today 21:14", "Yesterday 21:14", "2026-12-10 23:55"
std::string save_when(int64_t time);
// where: "Human World - Forgotten Region" (the world first; a place of no world, a shop, alone)
std::string save_place(int area);

} // namespace player_menu

#endif
