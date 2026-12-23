/*
 * The shots of the player's magic, as the mods' scripts know them (game/st_shots.c): the effects that player_fire_magic_shot sends off, not
 * what those bring along. A shot is a number (never 0) that is no other one's later. The game's thread.
 */
#ifndef ST_SHOTS_H
#define ST_SHOTS_H

#include <game/effect/effect.h>
#include <port/savestate.h>

/* The next one the scripts have not heard of, 0 none */
int st_shots_take_new(void);
/* NULL: it struck, faded or was ended */
StEffect *st_shot_effect(int shot);

/* Units a tick; it turns that way as well */
void st_shot_set_velocity(StEffect *e, const SVECTOR *velocity);
/* A percentage of its model's own size; how wide it strikes changes with it */
int st_shot_size(const StEffect *e);
void st_shot_set_size(StEffect *e, int percent);
/* One more like it, at its place. Its number, 0 when there is no room; st_shots_take_new has it not */
int st_shot_split(const StEffect *e, const SVECTOR *velocity);

/* (game/st_magic.c) between the two, effects of `kind` are shots; and one was made, or came from the port's other game */
void st_shots_firing(int kind);
void st_shots_fired(void);
void st_shots_effect_made(const StEffect *e);
/* (port_overlay_state) */
void st_shots_state(PortStateIo *io);

#endif
