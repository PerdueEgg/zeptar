/* The mods' magic, for the port's other game code (game/st_magic.c). port/include/port/magic.h has what the decomp asks. */
#ifndef ST_MAGIC_H
#define ST_MAGIC_H

#include <game/effect/effect.h>
#include <port/savestate.h>

/* The number of the mods' magic an effect came of, in whatever way, 0 none. Setting it is for one that was moved from
 * another of the port's two games. */
int st_magic_came_of(const StEffect *e);
void st_magic_set_came_of(StEffect *e, int number);

/* Effects made from now on come of what this one does; NULL: of nothing again */
void st_magic_spawns_for(const StEffect *e);

/* The magic in a hand flies from a place, strikes the area and hurts nobody; `direction` of any length. 0: the hand has none, or no room */
int st_magic_show(int hand, VECTOR at, const VECTOR *direction);

/* (port_overlay_state) */
void st_magic_state(PortStateIo *io);

#endif
