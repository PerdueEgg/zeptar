/*
 * The quick item selector in play (docs/CONTROLS.md, "Quick items"): Next and Previous Quick Item move the game's own
 * selection (viewer.quick_item_index) to the next slot that holds something, with the cursor sound, and show the game's
 * strip of the five for a moment; Use Quick Item uses the one selected, strip or not. Walking, looking, the hands and
 * examining go on throughout, which the PS1's own way (VIEWER_STATE_QUICK_ITEM: the hands' buttons choose, the event
 * button uses) does not allow.
 *
 * - The use is the game's: player_update's arm for that state, with the event button as its only press. The look hook
 *   (the end of player_update_look, inside that arm too) puts the state up in one tick; in the next the arm runs, uses
 *   the item and puts the state back. The player's own presses are kept aside meanwhile.
 * - The strip is the game's: world_render_frame draws it when the state is VIEWER_STATE_QUICK_ITEM, so the state is that
 *   between gfx_begin_frame and the world's drawing, and play's own again before anything else reads it.
 *
 * Nothing here runs in an --input replay (port_controls_take_quick_steps has nothing then, and the strip no time).
 */
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/core/data.h>
#include <game/input/pad.h>
#include <game/input/pad_buttons.h>
#include <game/player/equip_slots.h>
#include <game/player/player_ids.h>
#include <game/sound/sound.h>
#include <game/world/lighting.h>
#include <port/controls.h>
#include <port/host.h>
#include <port/replay.h>

#define SLOTS 5
#define STRIP_VBLANKS 120 /* the strip goes two seconds after the last step */
#define USE_VBLANKS 30    /* a use waits this long for play to go on (a hit's stagger, a door), then is dropped */
#define KEPT_VBLANKS 6    /* the presses kept aside are given back within two ticks, or not at all */

static int strip_on;             /* a step, or a use of an empty slot, showed it */
static unsigned int strip_since; /* at this vblank */
static int use_waiting, armed;   /* a use asked for; the state was put up for it */
static unsigned int use_since;
static int state_kept = -1;      /* the player's state while the picture's strip is drawn; -1: not drawing */
static int kept;                 /* the player's presses, aside while the arm runs */
static unsigned int kept_since;
static u16 kept_pressed, kept_first;
static u8 kept_timer;

static u16 slot_item(int index) {
    static const u8 slots[SLOTS] = { EQUIP_SLOT_QUICK_1, EQUIP_SLOT_QUICK_2, EQUIP_SLOT_QUICK_3, EQUIP_SLOT_QUICK_4,
        EQUIP_SLOT_QUICK_5 };

    return viewer.equipment[slots[index]];
}

static void show_strip(void) {
    strip_on = 1;
    strip_since = port_vblank_count;
}

/* one step to the next filled slot that way; with none filled nothing, with only this one it stays */
static void step(int by) {
    int i, index = viewer.quick_item_index;

    for (i = 0; i < SLOTS; i++) {
        index = (index + by + SLOTS) % SLOTS;
        if (slot_item(index) != EQUIP_NONE) {
            break;
        }
    }
    if (i == SLOTS) {
        return;
    }
    if (index != viewer.quick_item_index) {
        viewer.quick_item_index = index;
        play_cursor_sound();
    }
    if (port_controls_log) {
        port_log("[quick] vblank %u selected slot %d item %d\n", port_vblank_count, index, slot_item(index));
    }
    show_strip();
}

static int strip_time(void) {
    if (strip_on && port_vblank_count - strip_since >= STRIP_VBLANKS) {
        strip_on = 0;
        if (port_controls_log) {
            port_log("[quick] vblank %u strip gone\n", port_vblank_count);
        }
    }
    return strip_on;
}

int st_quick_items_strip(void) {
    return viewer.state == VIEWER_STATE_QUICK_ITEM ? !armed || strip_time()
                                                   : viewer.state == VIEWER_STATE_NORMAL && strip_time();
}

void st_quick_items_tick(void) {
    int steps, use;

    if (port_options.input != NULL) {
        return;
    }
    steps = port_controls_take_quick_steps();
    use = port_controls_take_quick_use();
    for (; steps != 0; steps += steps > 0 ? -1 : 1) {
        step(steps > 0 ? 1 : -1);
    }
    if (use) {
        use_waiting = 1;
        use_since = port_vblank_count;
    }
    if (use_waiting && port_vblank_count - use_since > USE_VBLANKS) {
        if (armed && viewer.state == VIEWER_STATE_QUICK_ITEM) {
            viewer.state = VIEWER_STATE_NORMAL;
        }
        use_waiting = armed = 0;
    }
    if (use_waiting && viewer.state == VIEWER_STATE_QUICK_ITEM) {
        /* the arm goes on to the buttons now: the event button alone */
        if (port_controls_log) {
            port_log("[quick] vblank %u use slot %d item %d\n", port_vblank_count, viewer.quick_item_index,
                slot_item(viewer.quick_item_index));
        }
        if (slot_item(viewer.quick_item_index) == EQUIP_NONE) {
            show_strip(); /* (the game refuses: what is there to choose shows) */
        }
        kept = armed; /* (the PS1's own selection open, its presses are its own) */
        kept_since = port_vblank_count;
        kept_pressed = pad_state.pressed;
        kept_first = pad_state.combo_first;
        kept_timer = pad_state.combo_timer;
        pad_state.pressed = pad_state.buttons[PAD_ACTION_EVENT];
        pad_state.combo_timer = 0;
        use_waiting = armed = 0;
        return;
    }
    if (use_waiting && viewer.state == VIEWER_STATE_NORMAL) {
        viewer.state = VIEWER_STATE_QUICK_ITEM;
        armed = 1;
    }
    if (viewer.state == VIEWER_STATE_NORMAL && !port_controls_quick_menu_asked() && pad_state.combo_timer == 0) {
        /* CIRCLE left over from a menu's Back pressed as a door or a message ended, or from a magic key tapped: not the
         * player asking for the PS1's quick items */
        pad_state.pressed &= ~pad_state.buttons[PAD_ACTION_MAGIC_MENU];
    }
}

void st_quick_items_frame_drawn(void) {
    if (state_kept >= 0) {
        viewer.state = state_kept;
        state_kept = -1;
    }
}

void st_quick_items_frame_open(void) {
    st_quick_items_frame_drawn(); /* (a picture that drew no world) */
    if (kept) {
        /* the tick's logic is over: the presses the arm did not see are the player's again */
        kept = 0;
        if (port_vblank_count - kept_since <= KEPT_VBLANKS) {
            pad_state.pressed |= kept_pressed;
            if (pad_state.combo_timer == 0) {
                pad_state.combo_timer = kept_timer;
                pad_state.combo_first = kept_first;
            }
        }
    }
    if (port_options.input != NULL || lighting.paused == 1) {
        return;
    }
    if (viewer.state == VIEWER_STATE_NORMAL && strip_time()) {
        state_kept = viewer.state;
        viewer.state = VIEWER_STATE_QUICK_ITEM;
    } else if (armed && viewer.state == VIEWER_STATE_QUICK_ITEM && !strip_time()) {
        state_kept = viewer.state; /* (the one tick of a use: no strip flashes) */
        viewer.state = VIEWER_STATE_NORMAL;
    }
}

void st_quick_items_state_loaded(void) {
    strip_on = use_waiting = armed = kept = 0;
    state_kept = -1;
    if (port_options.input == NULL && viewer.state == VIEWER_STATE_QUICK_ITEM) {
        viewer.state = VIEWER_STATE_NORMAL; /* (saved in the one tick of a use, or with the PS1's own selection open) */
    }
}
