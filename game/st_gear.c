/*
 * The player's equipment for the mods' scripts (game/st_gear.h).
 */
#include <kf/lib/types.h>
#include <kf/lib/null.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <kf/lib/countof.h>
#include <kf/lib/port_items.h>
#include <game/core/data.h>
#include <game/item/item.h>
#include <game/player/equip_slots.h>
#include <game/player/player.h>
#include <game/world/vis.h>
#include <port/items.h>
#include "st_gear.h"

#define NO_SLOT 0xff
#define SUIT 10      /* ItemType.category: armour with its gloves and boots */
#define TWO_HANDED 9

/* The categories a slot takes (menu_equip_pick_slot), and the slot that holds the other of a pair: one thing is in one of them */
static const struct {
    u8 slot, categories[2], pair;
} places[ST_GEAR_PLACES] = {
    { EQUIP_SLOT_HELMET, { 0, 0 }, NO_SLOT },
    { EQUIP_SLOT_ARMOR, { 1, SUIT }, NO_SLOT },
    { EQUIP_SLOT_GLOVES, { 2, 2 }, NO_SLOT },
    { EQUIP_SLOT_BOOTS, { 3, 3 }, NO_SLOT },
    { EQUIP_SLOT_AMULET, { 5, 5 }, NO_SLOT },
    { EQUIP_SLOT_RIGHT_RING, { 4, 4 }, EQUIP_SLOT_LEFT_RING },
    { EQUIP_SLOT_LEFT_RING, { 4, 4 }, EQUIP_SLOT_RIGHT_RING },
    { EQUIP_SLOT_RIGHT_BRACELET, { 8, 8 }, EQUIP_SLOT_LEFT_BRACELET },
    { EQUIP_SLOT_LEFT_BRACELET, { 8, 8 }, EQUIP_SLOT_RIGHT_BRACELET },
    { EQUIP_SLOT_RIGHT_HAND, { 6, TWO_HANDED }, EQUIP_SLOT_RIGHT_RESERVE },
    { EQUIP_SLOT_RIGHT_RESERVE, { 6, TWO_HANDED }, EQUIP_SLOT_RIGHT_HAND },
    { EQUIP_SLOT_LEFT_HAND, { 7, 7 }, EQUIP_SLOT_LEFT_RESERVE },
    { EQUIP_SLOT_LEFT_RESERVE, { 7, 7 }, EQUIP_SLOT_LEFT_HAND },
};

/* By the game's model slot (player_load_equipment_model) and by hand (player_load_magic) */
static const u8 model_slots[4] = { EQUIP_SLOT_RIGHT_HAND, EQUIP_SLOT_LEFT_HAND, EQUIP_SLOT_RIGHT_RESERVE, EQUIP_SLOT_LEFT_RESERVE };
static const u8 magic_slots[2] = { EQUIP_SLOT_RIGHT_MAGIC, EQUIP_SLOT_LEFT_MAGIC };
static const u8 ring_slots[2] = { EQUIP_SLOT_RIGHT_RING, EQUIP_SLOT_LEFT_RING };

static u8 is_stale[EQUIP_SLOTS]; /* its model is still the one before */

int st_gear_slot(int n) {
    return places[n].slot;
}

static int category_of(int slot) {
    return viewer.equipment[slot] != EQUIP_NONE ? vis_table_c.types[viewer.equipment[slot]].category : -1;
}

int st_gear_fits(int item, int slot) {
    int i;

    for (i = 0; i < ARRAY_COUNT(places); i++) {
        if (places[i].slot == slot) {
            const int category = vis_table_c.types[item].category;

            return ITEM_IS_GEAR(item) && (category == places[i].categories[0] || category == places[i].categories[1]);
        }
    }
    return 0;
}

int st_gear_empty_slot(int item) {
    int i;

    for (i = 0; i < ARRAY_COUNT(places); i++) {
        if (viewer.equipment[places[i].slot] == EQUIP_NONE && st_gear_fits(item, places[i].slot)) {
            return places[i].slot;
        }
    }
    return ST_GEAR_ANY_PLACE;
}

static int is_reserve(int slot) {
    return slot == EQUIP_SLOT_RIGHT_RESERVE || slot == EQUIP_SLOT_LEFT_RESERVE;
}

/* The slot it is worn in, else an empty one, else the first it goes in; no reserve */
static int best_slot(int item) {
    int i, empty = ST_GEAR_ANY_PLACE, first = ST_GEAR_ANY_PLACE;

    for (i = 0; i < ARRAY_COUNT(places); i++) {
        const int slot = places[i].slot;

        if (is_reserve(slot) || !st_gear_fits(item, slot)) {
            continue;
        }
        if (viewer.equipment[slot] == item) {
            return slot;
        }
        if (empty == ST_GEAR_ANY_PLACE && viewer.equipment[slot] == EQUIP_NONE) {
            empty = slot;
        }
        if (first == ST_GEAR_ANY_PLACE) {
            first = slot;
        }
    }
    return empty != ST_GEAR_ANY_PLACE ? empty : first;
}

static int pair_of(int slot) {
    int i;

    for (i = 0; i < ARRAY_COUNT(places) && places[i].slot != slot; i++) {
    }
    return i < ARRAY_COUNT(places) ? places[i].pair : NO_SLOT;
}

static void set(int slot, int item) {
    if (viewer.equipment[slot] == item) {
        return;
    }
    viewer.equipment[slot] = (u16)item;
    is_stale[slot] = 1;
    if (slot == EQUIP_SLOT_RIGHT_RING) {
        set(EQUIP_SLOT_RIGHT_MAGIC, EQUIP_NONE);
    } else if (slot == EQUIP_SLOT_LEFT_RING) {
        set(EQUIP_SLOT_LEFT_MAGIC, EQUIP_NONE);
    }
}

/* What cannot be on with what was just put into `slot` comes off */
static void take_off_the_rest(int slot) {
    switch (slot) {
    case EQUIP_SLOT_ARMOR:
        if (category_of(slot) == SUIT) {
            set(EQUIP_SLOT_GLOVES, EQUIP_NONE);
            set(EQUIP_SLOT_BOOTS, EQUIP_NONE);
        }
        break;
    case EQUIP_SLOT_GLOVES:
    case EQUIP_SLOT_BOOTS:
        if (category_of(EQUIP_SLOT_ARMOR) == SUIT) {
            set(EQUIP_SLOT_ARMOR, EQUIP_NONE);
        }
        break;
    case EQUIP_SLOT_RIGHT_HAND:
        if (category_of(slot) == TWO_HANDED) {
            set(EQUIP_SLOT_LEFT_HAND, EQUIP_NONE);
        }
        break;
    case EQUIP_SLOT_RIGHT_RESERVE:
        if (category_of(slot) == TWO_HANDED) {
            set(EQUIP_SLOT_LEFT_RESERVE, EQUIP_NONE);
        }
        break;
    case EQUIP_SLOT_LEFT_HAND:
        if (category_of(EQUIP_SLOT_RIGHT_HAND) == TWO_HANDED) {
            set(EQUIP_SLOT_RIGHT_HAND, EQUIP_NONE);
        }
        break;
    case EQUIP_SLOT_LEFT_RESERVE:
        if (category_of(EQUIP_SLOT_RIGHT_RESERVE) == TWO_HANDED) {
            set(EQUIP_SLOT_RIGHT_RESERVE, EQUIP_NONE);
        }
        break;
    default:
        break;
    }
}

static void changed(void) {
    player_recalc_stats();
    if (viewer.mp > viewer.max_mp) {
        viewer.mp = viewer.max_mp;
    }
    player_update_durability_warning();
    viewer.hud_redraw = 2;
}

static int is_ring_slot(int slot) {
    return slot == EQUIP_SLOT_RIGHT_RING || slot == EQUIP_SLOT_LEFT_RING;
}

int st_gear_put_on(int item, int slot) {
    const ItemType *type = &vis_table_c.types[item];
    int pair;

    if (slot == ST_GEAR_ANY_PLACE) {
        slot = best_slot(item);
    }
    if (slot == ST_GEAR_ANY_PLACE || inventory.counts[item].count == 0 ||
        (type->max_durability != 0 && type->durability == 0 && !is_ring_slot(slot))) {
        return 0;
    }
    pair = pair_of(slot);
    if (pair != NO_SLOT && viewer.equipment[pair] == item) {
        set(pair, EQUIP_NONE);
    }
    inventory.counts[item].in_bag = 0; /* (the equip screen lists what was taken out of the bag) */
    set(slot, item);
    take_off_the_rest(slot);
    changed();
    return 1;
}

void st_gear_take_off(int slot) {
    set(slot, EQUIP_NONE);
    changed();
}

int st_gear_hold_magic(int hand, int magic) {
    hand = hand != 0;
    if (magic != EQUIP_NONE && viewer.equipment[ring_slots[hand]] == EQUIP_NONE) {
        return 0;
    }
    set(magic_slots[hand], magic);
    changed();
    return 1;
}

void st_gear_run(void) {
    int i;

    if (area_state.loading != 0) {
        return;
    }
    if (is_stale[EQUIP_SLOT_RIGHT_HAND] && viewer.equipment[EQUIP_SLOT_LEFT_HAND] == EQUIP_NONE) {
        is_stale[EQUIP_SLOT_LEFT_HAND] = 0;
        player_load_equipment_model(EQUIP_NONE, 1, 0); /* (first: a pair of arms has both hands' models) */
    }
    for (i = 0; i < ARRAY_COUNT(model_slots); i++) {
        if (is_stale[model_slots[i]]) {
            player_load_equipment_model(viewer.equipment[model_slots[i]], (u8)i, 1);
        }
    }
    for (i = 0; i < ARRAY_COUNT(magic_slots); i++) {
        if (is_stale[magic_slots[i]]) {
            player_load_magic(viewer.equipment[magic_slots[i]], (u8)i);
        }
    }
    for (i = 0; i < EQUIP_SLOTS; i++) {
        is_stale[i] = 0;
    }
}
