/* The control schemes' default bindings: port/include/port/control_schemes.h, docs/CONTROLS.md section 1 */
#include <string.h>

#include <port/control_schemes.h>
#include <port/controls.h>

static const char *const ids[PORT_SCHEME_COUNT] = {"keyboard_mouse", "keyboard", "controller"};
static const char *const titles[PORT_SCHEME_COUNT] = {"Keyboard and Mouse", "Keyboard Only", "Controller"};

/* Keyboard and Mouse: KF4 Holyland's defaults (port/sdk/controls.c's default_bindings) with E for its F. Holyland's
 * W/S/A/D walk and step, the arrows are its d-pad (Up / Down walk, Left / Right turn: the only turn keys, the mouse
 * turns), Space and the left button attack, the middle button uses, Escape and Tab open the menu (back in menus),
 * Z / C are L1 / R1, PageUp / PageDown and I / K look, Return pauses, R and T swap (its weapon and spell swaps), F6
 * the stats panel, M the map, V the cinematic camera with X and Left Ctrl up and down and its run key, Left Shift,
 * fast (the quick items and the left hand wait while it flies). Shadow Tower's own: the magic of each hand on 1 / 2 and the side buttons (two slots
 * at once), the left hand on Left Ctrl and the right button (Holyland's right button casts its one spell), the
 * swaps also on the wheel, the quick items on X, Home levels the view, F8 frees the mouse, the backtick fast
 * forwards; Backspace is CIRCLE (cancel), Escape having moved to the menu as Holyland's. */
static const char *const keyboard_mouse[PORT_ACT_COUNT] = {
    [PORT_ACT_FORWARD] = "W, Up",
    [PORT_ACT_BACK] = "S, Down",
    [PORT_ACT_STRAFE_LEFT] = "A",
    [PORT_ACT_STRAFE_RIGHT] = "D",
    [PORT_ACT_TURN_LEFT] = "Left",
    [PORT_ACT_TURN_RIGHT] = "Right",
    [PORT_ACT_LOOK_UP] = "PageUp, I",
    [PORT_ACT_LOOK_DOWN] = "PageDown, K",
    [PORT_ACT_LOOK_CENTER] = "Home",
    [PORT_ACT_RIGHT_HAND] = "Space, Mouse Left",
    [PORT_ACT_LEFT_HAND] = "Left Ctrl, Mouse Right",
    [PORT_ACT_CAST_RIGHT] = "1, Mouse X2",
    [PORT_ACT_CAST_LEFT] = "2, Mouse X1",
    [PORT_ACT_SWAP_RIGHT] = "R, Wheel Up",
    [PORT_ACT_SWAP_LEFT] = "T, Wheel Down",
    [PORT_ACT_INTERACT] = "E, Mouse Middle",
    [PORT_ACT_QUICK_ITEMS] = "X",
    [PORT_ACT_MENU] = "Tab, Escape",
    [PORT_ACT_PAUSE] = "Return",
    [PORT_ACT_PAD_L1] = "Z",
    [PORT_ACT_PAD_R1] = "C",
    [PORT_ACT_CANCEL] = "Backspace",
    [PORT_ACT_RELEASE_MOUSE] = "F8",
    [PORT_ACT_STATS] = "F6",
    [PORT_ACT_MAP] = "M",
    [PORT_ACT_FAST_FORWARD] = "`",
    [PORT_ACT_CINEMATIC] = "V",
    [PORT_ACT_FLY_UP] = "X",
    [PORT_ACT_FLY_DOWN] = "Left Ctrl",
    [PORT_ACT_FLY_FAST] = "Left Shift",
};

/* Keyboard Only: no other port has one (Holyland, Verdite1 and Citadel are keyboard and mouse), so Zeptar's own
 * layout from before the standard, which played without a mouse: Q / E turn, R / V look, F examines (every port's
 * interact key before the poll, next to E), G / T swap; the mouse's buttons left out (a touchpad's tap does
 * nothing); the menu, cancel and stats keys as the Keyboard and Mouse scheme's; the cinematic camera on B, V
 * looking down. */
static const char *const keyboard[PORT_ACT_COUNT] = {
    [PORT_ACT_FORWARD] = "W, Up",
    [PORT_ACT_BACK] = "S, Down",
    [PORT_ACT_STRAFE_LEFT] = "A",
    [PORT_ACT_STRAFE_RIGHT] = "D",
    [PORT_ACT_TURN_LEFT] = "Q, Left",
    [PORT_ACT_TURN_RIGHT] = "E, Right",
    [PORT_ACT_LOOK_UP] = "R, PageUp",
    [PORT_ACT_LOOK_DOWN] = "V, PageDown",
    [PORT_ACT_LOOK_CENTER] = "Home",
    [PORT_ACT_RIGHT_HAND] = "Space",
    [PORT_ACT_LEFT_HAND] = "Left Ctrl",
    [PORT_ACT_CAST_RIGHT] = "1",
    [PORT_ACT_CAST_LEFT] = "2",
    [PORT_ACT_SWAP_RIGHT] = "G",
    [PORT_ACT_SWAP_LEFT] = "T",
    [PORT_ACT_INTERACT] = "F",
    [PORT_ACT_QUICK_ITEMS] = "X",
    [PORT_ACT_MENU] = "Tab, Escape",
    [PORT_ACT_PAUSE] = "Return",
    [PORT_ACT_PAD_L1] = "Z",
    [PORT_ACT_PAD_R1] = "C",
    [PORT_ACT_CANCEL] = "Backspace",
    [PORT_ACT_RELEASE_MOUSE] = "F8",
    [PORT_ACT_STATS] = "F6",
    [PORT_ACT_MAP] = "M",
    [PORT_ACT_FAST_FORWARD] = "`",
    [PORT_ACT_CINEMATIC] = "B",
    [PORT_ACT_FLY_UP] = "X",
    [PORT_ACT_FLY_DOWN] = "Left Ctrl",
    [PORT_ACT_FLY_FAST] = "Left Shift",
};

/* Controller: the game's buttons are the PS1 pad's (platform_sdl.c: Cross examines, Triangle / Square the hands,
 * Circle the magic and quick items, Select the menu, Start pauses, L1 / R1 step, L2 / R2 look, the d-pad and the
 * left stick walk, and the sticks turn and look: port/sticks.h); here only the port's own actions */
static const char *const controller[PORT_ACT_COUNT] = {
    [PORT_ACT_FAST_FORWARD] = "Pad rightstick",
    [PORT_ACT_CINEMATIC] = "Pad misc1", /* the mute or share button */
    [PORT_ACT_FLY_UP] = "Pad rightshoulder",
    [PORT_ACT_FLY_DOWN] = "Pad leftshoulder",
    [PORT_ACT_FLY_FAST] = "Pad a",
};

/* before the standard (keys and controller buttons together) */
static const char *const old_defaults[PORT_ACT_COUNT] = {
    [PORT_ACT_FORWARD] = "W, Up",
    [PORT_ACT_BACK] = "S, Down",
    [PORT_ACT_STRAFE_LEFT] = "A",
    [PORT_ACT_STRAFE_RIGHT] = "D",
    [PORT_ACT_TURN_LEFT] = "Q, Left",
    [PORT_ACT_TURN_RIGHT] = "E, Right",
    [PORT_ACT_LOOK_UP] = "R, PageUp",
    [PORT_ACT_LOOK_DOWN] = "V, PageDown",
    [PORT_ACT_LOOK_CENTER] = "Home",
    [PORT_ACT_RIGHT_HAND] = "Space, Mouse Left",
    [PORT_ACT_LEFT_HAND] = "Left Ctrl, Mouse Right",
    [PORT_ACT_CAST_RIGHT] = "1, Mouse X2",
    [PORT_ACT_CAST_LEFT] = "2, Mouse X1",
    [PORT_ACT_SWAP_RIGHT] = "G, Wheel Up",
    [PORT_ACT_SWAP_LEFT] = "T, Wheel Down",
    [PORT_ACT_INTERACT] = "F, Mouse Middle",
    [PORT_ACT_QUICK_ITEMS] = "X",
    [PORT_ACT_MENU] = "Tab",
    [PORT_ACT_PAUSE] = "Return",
    [PORT_ACT_PAD_L1] = "Z",
    [PORT_ACT_PAD_R1] = "C",
    [PORT_ACT_CANCEL] = "Escape",
    [PORT_ACT_RELEASE_MOUSE] = "F8",
    [PORT_ACT_STATS] = "I",
    [PORT_ACT_MAP] = "M",
    [PORT_ACT_FAST_FORWARD] = "`, Pad rightstick",
};

const char *port_scheme_id(int scheme) {
    return scheme >= 0 && scheme < PORT_SCHEME_COUNT ? ids[scheme] : ids[0];
}

const char *port_scheme_title(int scheme) {
    return scheme >= 0 && scheme < PORT_SCHEME_COUNT ? titles[scheme] : titles[0];
}

int port_scheme_of(const char *id) {
    int s;

    for (s = 0; id != NULL && s < PORT_SCHEME_COUNT; s++) {
        if (strcmp(id, ids[s]) == 0) {
            return s;
        }
    }
    return -1;
}

const char *port_scheme_binds(int scheme, int action) {
    const char *const *table = scheme == PORT_SCHEME_KEYBOARD ? keyboard
                               : scheme == PORT_SCHEME_CONTROLLER ? controller
                                                                  : keyboard_mouse;

    if (action < 0 || action >= PORT_ACT_COUNT || table[action] == NULL) {
        return "";
    }
    return table[action];
}

const char *port_scheme_old_binds(int action) {
    return action >= 0 && action < PORT_ACT_COUNT && old_defaults[action] != NULL ? old_defaults[action] : "";
}
