/*
 * The control schemes' default bindings (port/platform/control_schemes.c; docs/CONTROLS.md section 1): the shared
 * standard of the Verdite ports (team poll, 2026-12-13: E is the interact key).
 *
 *   Keyboard and Mouse  KF4 Holyland's keyboard-and-mouse defaults with E to interact; the mouse turns and looks, so
 *                       no turn keys but the arrows (the d-pad, as Holyland's); Shadow Tower's own where the games
 *                       differ (two magic slots on 1 and 2, the left hand, the swaps)
 *   Keyboard Only       for a player without a mouse: Q and E turn, R and V look, F examines; no mouse buttons
 *   Controller          the controller's buttons: the PS1's own layout (platform_sdl.c's pad map, as Holyland keeps
 *                       the PS2's), the sticks are analog (port/sticks.h); only the port's own actions are bound here
 *
 * An action's first PORT_CONTROLS_KEY_BINDS slots hold keys and mouse buttons, the rest controller buttons
 * (port/include/port/controls.h). The two keyboard schemes give the key slots, the controller scheme the controller
 * slots, so picking a scheme rewrites only its own slots. Pure data: no SDL, safe for the unit test.
 */
#ifndef PORT_CONTROL_SCHEMES_H
#define PORT_CONTROL_SCHEMES_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PORT_SCHEME_KEYBOARD_MOUSE, /* the default */
    PORT_SCHEME_KEYBOARD,       /* keyboard only */
    PORT_SCHEME_CONTROLLER,
    PORT_SCHEME_COUNT
};

/* the settings file's word ("keyboard_mouse", "keyboard", "controller") and the menus' name ("Keyboard and Mouse",
 * "Keyboard Only", "Controller"); port_scheme_of: the scheme of a word, -1 for none */
const char *port_scheme_id(int scheme);
const char *port_scheme_title(int scheme);
int port_scheme_of(const char *id);

/* the scheme's default bindings of `action` (a PORT_ACT_*), comma-separated settings names ("E, Mouse Middle"):
 * keys and mouse buttons for the two keyboard schemes, controller buttons for the controller's; "" for none */
const char *port_scheme_binds(int scheme, int action);

/* an action's defaults before the standard (builds until 2026-12-13: "F, Mouse Middle"), keys and controller
 * buttons together as those builds wrote them: a settings file without `scheme` whose line is this gets the new
 * defaults (port/platform/controls.c) */
const char *port_scheme_old_binds(int action);

#ifdef __cplusplus
}
#endif

#endif
