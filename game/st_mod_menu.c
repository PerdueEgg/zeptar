/*
 * A menu of a mod's own (port/include/port/mod_menu.h), held as the game holds its own prompt over an item to take (ground_item_pick_up).
 */
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/core/data.h>
#include <game/input/pad.h>
#include <game/input/pad_buttons.h>
#include <game/player/player_ids.h>
#include <game/world/vis.h>
#include <game/world/world.h>

#include <port/mod_menu.h>
#include <port/host.h>
#include <port/screen_texts.h>
#include <port/scripts.h>

static int is_asked;

int st_mod_menu_ask(void) {
    int may = !is_asked && (viewer.state == VIEWER_STATE_NORMAL || viewer.state == VIEWER_STATE_QUICK_ITEM);

    is_asked |= may;
    return may;
}

/* -1 none. The player's own buttons for walking, taking and going back do as well as the pad's directions */
static int button_pressed(void) {
    static const struct {
        u16 pad;
        s16 action, other;
    } buttons[] = {
        [PORT_BUTTON_UP] = { PAD_BUTTON_UP, PAD_ACTION_FORWARD, PAD_ACTION_FORWARD },
        [PORT_BUTTON_DOWN] = { PAD_BUTTON_DOWN, PAD_ACTION_BACK, PAD_ACTION_BACK },
        [PORT_BUTTON_LEFT] = { PAD_BUTTON_LEFT, PAD_ACTION_TURN_LEFT, PAD_ACTION_MOVE_LEFT },
        [PORT_BUTTON_RIGHT] = { PAD_BUTTON_RIGHT, PAD_ACTION_TURN_RIGHT, PAD_ACTION_MOVE_RIGHT },
        [PORT_BUTTON_ACCEPT] = { PAD_BUTTON_CROSS, PAD_ACTION_EVENT, PAD_ACTION_EVENT },
        [PORT_BUTTON_BACK] = { PAD_BUTTON_CIRCLE, PAD_ACTION_MAGIC_MENU, PAD_ACTION_MAGIC_MENU },
    };
    int i;

    for (i = 0; i < (int)(sizeof buttons / sizeof buttons[0]); i++) {
        int all = buttons[i].pad | pad_state.buttons[buttons[i].action] | pad_state.buttons[buttons[i].other];

        if (pad_state.pressed & all) {
            return i;
        }
    }
    return -1;
}

void st_mod_menu_run(void) {
    if (!is_asked) {
        return;
    }
    pad_state.pressed = 0; /* (what opened it) */
    while (is_asked) {
        PortScriptsInt told = button_pressed();

        if (told >= 0) {
            is_asked = 0; /* (the script asks again in this) */
            pad_state.pressed = 0;
            port_scripts_event(PORT_SCRIPTS_BUTTON_PRESSED, &told, 1, 0);
            continue;
        }
        port_screen_texts_in_play(port_vblank_count);
        world_render_frame(0, 0);
    }
}
