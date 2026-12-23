/*
 * How mods' scripts change the way the player moves: a pace for their walking, and pushes, along the ground or up into a leap. The
 * game's own collision goes on deciding where they end up. Nothing of it is in a save. All of it runs on the game's thread;
 * game/st_player_moves.c has it.
 */
#ifndef PORT_PLAYER_MOVES_H
#define PORT_PLAYER_MOVES_H

#define PORT_PACE_USUAL 100 /* percent */
#define PORT_PACE_MOST 200

int port_player_pace(void);               /* percent of the game's own walking speed */
void port_player_set_pace(int percent);   /* kept within 0 and PORT_PACE_MOST */

/* A speed in units (millimetres) a tick, y down, in place of what is left of the last push; `up` 0 or less: along the ground alone */
void port_player_push(int x, int up, int z);

int port_player_on_ground(void);          /* 0 in the air, and in water */
void port_player_moves_as_before(void);   /* no pace, no push: a game is loaded or begun */

/* ---- The decomp's hooks (kf/lib/port_hook.h) ---- */

void port_hook_player_limits(void);         /* player_update_control: this tick's top speeds are known */
void port_hook_player_vertical_speed(void); /* player_update_motion: how fast the next tick falls or rises is known */

#endif
