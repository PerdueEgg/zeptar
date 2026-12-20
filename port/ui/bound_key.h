// The key a prompt of the port's own menus shows for a menu action: the first bound (Key Bindings' Menus group), else the
// fixed one that does the same
#ifndef PORT_UI_BOUND_KEY_H
#define PORT_UI_BOUND_KEY_H

#include <port/controls.h>

namespace player_menu {

inline const char *menu_key(int action, const char *otherwise) {
    const char *name = port_controls_first_key(action);
    return name[0] != 0 ? name : otherwise;
}

} // namespace player_menu

#endif
