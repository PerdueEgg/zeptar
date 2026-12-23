/* The decomp's hooks for the mods' magic (kf/lib/port_hook.h, kf/lib/port_magic.h; game/st_magic.c). Safe to include from game
 * code. */
#ifndef PORT_MAGIC_HOOKS_H
#define PORT_MAGIC_HOOKS_H

#ifdef __cplusplus
extern "C" {
#endif

struct StEffect;

/* (player_load_magic) `hand` has this magic now, 0xFFFF none */
void port_hook_magic_loaded(int magic, int hand);
/* (player_update_actions) the effects made between the two are of the magic in that hand, when `kind` is its */
void port_hook_magic_shot(int kind, int hand);
void port_hook_magic_shot_fired(void);
/* (effect_spawn) it is what the magic being cast, or the effect being run, is of */
void port_hook_effect_spawned(struct StEffect *e);
/* (effects_run) one is about to be run: st_magic_of_effect; and none is any more */
int st_magic_run(const struct StEffect *e);
void port_hook_effects_ran(void);

/* (menu_equip_pick_slot) the equip screen's list has the disc's magic of a ring */
void port_hook_magic_listed(void);
/* (menu_equip_info_run) the grid's picture is loaded, for the disc's */
void port_hook_magic_grid(void);
/* (menu_equip_info_draw_magic) the words of a mod's magic, where the disc has a picture of them */
void port_hook_magic_words(int magic);

/* The status screen's grid: a ring's added magic is in cells the ring has none of the disc's for */
int st_magic_cell(int magic);
int st_magic_in_cell(int cell);
int st_magic_cell_is_lit(const unsigned int *bits, int cell);

#ifdef __cplusplus
}
#endif

#endif
