/*
 * What the player wears and has in hand, changed by the mods' scripts by the equip screen's own rules (menu_equip_pick_item): what goes where,
 * and what another thing must come off for. The places are viewer.equipment's (game/player/equip_slots.h). The game's thread.
 */
#ifndef ST_GEAR_H
#define ST_GEAR_H

#define ST_GEAR_ANY_PLACE (-1)
#define ST_GEAR_PLACES 13 /* those a thing is put on: all but the magic's, the quick items' and the gloves' second */

/* The slot of place `n`, 0 to ST_GEAR_PLACES - 1 */
int st_gear_slot(int n);
int st_gear_fits(int item, int slot);
/* The first empty slot that an item goes in, a hand before its reserve; ST_GEAR_ANY_PLACE when none is empty */
int st_gear_empty_slot(int item);

/* It must fit; ST_GEAR_ANY_PLACE: where it goes, an empty slot first, but no reserve. 0, and nothing happens: the player has none, or it is broken */
int st_gear_put_on(int item, int slot);
void st_gear_take_off(int slot);
/* Any magic there is, or EQUIP_NONE. 0: no ring is on that hand (0 the right one), or it has the magic that comes with it */
int st_gear_hold_magic(int hand, int magic);

/* Each frame of play: loads the models of what changed, once no area is loading */
void st_gear_run(void);

#endif
