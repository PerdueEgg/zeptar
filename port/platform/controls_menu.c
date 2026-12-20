/*
 * What the menu actions press (port/include/port/controls.h, docs/CONTROLS.md "What each menu key does"): the game's
 * screens use the PS1 pad's other buttons each in their own way (a page is L1 / R1 on one, R1 / R2 on the next, LEFT /
 * RIGHT on a third), so an action gives the button that does it on the screen on show. Read off the screens' loops
 * (decomp src/game/menu, src/game/save); the page moves come from st_menu_mouse_query, which knows the side of the
 * arrange screens the cursor is on.
 */
#include <string.h>

#include <port/controls.h>

#include "controls_int.h"

int controls_fixed_menu_action(int code) {
    switch (code) {
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
    case CODE_MOUSE + SDL_BUTTON_LEFT:
    case CODE_PAD + SDL_GAMEPAD_BUTTON_SOUTH:
        return PORT_ACT_CONFIRM;
    case SDL_SCANCODE_ESCAPE:
    case CODE_MOUSE + SDL_BUTTON_RIGHT:
    case CODE_PAD + SDL_GAMEPAD_BUTTON_EAST:
        return PORT_ACT_CANCEL;
    case SDL_SCANCODE_UP:
    case CODE_PAD + SDL_GAMEPAD_BUTTON_DPAD_UP:
        return PORT_ACT_MENU_UP;
    case SDL_SCANCODE_DOWN:
    case CODE_PAD + SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return PORT_ACT_MENU_DOWN;
    case SDL_SCANCODE_LEFT:
    case CODE_PAD + SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return PORT_ACT_MENU_LEFT;
    case SDL_SCANCODE_RIGHT:
    case CODE_PAD + SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return PORT_ACT_MENU_RIGHT;
    default:
        return -1;
    }
}

int controls_fixed_always(int code) {
    return code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_KP_ENTER || code == SDL_SCANCODE_ESCAPE ||
           code == CODE_MOUSE + SDL_BUTTON_LEFT || code == CODE_MOUSE + SDL_BUTTON_RIGHT;
}

unsigned int controls_flip_bits(unsigned int bits) {
    return (bits & ~(unsigned int)(PAD_LEFT | PAD_RIGHT)) | ((bits & PAD_LEFT) ? PAD_L1 : 0) |
           ((bits & PAD_RIGHT) ? PAD_R1 : 0);
}

unsigned int controls_menu_ps1_bits(int action, int pause) {
    switch (action) {
    case PORT_ACT_MENU_UP: return PAD_UP;
    case PORT_ACT_MENU_DOWN: return PAD_DOWN;
    case PORT_ACT_MENU_LEFT: return PAD_LEFT;
    case PORT_ACT_MENU_RIGHT: return PAD_RIGHT;
    case PORT_ACT_CONFIRM: return PAD_CROSS | (pause ? PAD_START : 0);
    case PORT_ACT_CANCEL: return PAD_CIRCLE | (pause ? PAD_START : 0);
    case PORT_ACT_PAGE_PREV: return PAD_L1;
    case PORT_ACT_PAGE_NEXT: return PAD_R1;
    case PORT_ACT_SCROLL_UP: return PAD_L2;
    case PORT_ACT_SCROLL_DOWN: return PAD_R2;
    case PORT_ACT_DETAILS: return PAD_TRIANGLE;
    case PORT_ACT_SELECT_RANGE: return PAD_SQUARE;
    case PORT_ACT_TIDY: return PAD_SELECT;
    default: return 0;
    }
}

unsigned int controls_menu_bits(int action, int screen, int pause, int flips) {
    StMenuMouse q;

    switch (action) {
    case PORT_ACT_MENU_LEFT:
    case PORT_ACT_MENU_RIGHT: {
        unsigned int bits = controls_menu_ps1_bits(action, 0);

        return flips ? controls_flip_bits(bits) : bits;
    }
    case PORT_ACT_MENU_UP:
    case PORT_ACT_MENU_DOWN:
    case PORT_ACT_CONFIRM:
    case PORT_ACT_CANCEL:
        return controls_menu_ps1_bits(action, pause);
    default:
        break;
    }
    /* the rest is a menu screen's: pressed in a scene of play's it would be read as play goes on (SELECT opens the
     * menu, TRIANGLE attacks) */
    if (screen == PORT_MENU_NONE) {
        return 0;
    }
    switch (action) {
    case PORT_ACT_PAGE_PREV:
    case PORT_ACT_PAGE_NEXT:
    case PORT_ACT_SCROLL_UP:
    case PORT_ACT_SCROLL_DOWN: {
        int up = action == PORT_ACT_PAGE_PREV || action == PORT_ACT_SCROLL_UP;
        unsigned int page;

        memset(&q, 0, sizeof q);
        st_menu_mouse_query(screen, -10000, -10000, &q);
        page = up ? q.page_up : q.page_down; /* (a list: both keys move it by a page) */
        if (page == 0 && (action == PORT_ACT_PAGE_PREV || action == PORT_ACT_PAGE_NEXT)) {
            /* a screen of two pages, and the main menu, where R1 held as ARRANGE ITEMS is chosen shows icons */
            page = up ? PAD_L1 : PAD_R1;
        }
        return page;
    }
    case PORT_ACT_DETAILS:
        return PAD_TRIANGLE;
    case PORT_ACT_SELECT_RANGE:
        return screen == PORT_MENU_ARRANGE_LIST || screen == PORT_MENU_ARRANGE_ICONS ||
                       screen == PORT_MENU_CREATURE_BOOK
                   ? PAD_SQUARE
                   : 0;
    case PORT_ACT_TIDY:
        return screen == PORT_MENU_ARRANGE_LIST ? PAD_SELECT : 0;
    default:
        return 0;
    }
}
