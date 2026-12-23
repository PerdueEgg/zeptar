/*
 * The game's timed ailments and helps for the mods' scripts (game/st_ailments.h). A timer is a level that climbs a step a tick to its peak and
 * falls again (player_step_status_timer): it lasts twice its peak.
 */
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/core/data.h>
#include <game/player/player.h>
#include <game/player/player_ids.h>
#include <game/world/vis.h>
#include "st_ailments.h"

#define STRENGTHS 3
#define TORCH 0x10000
#define LONG_TORCH 0x20000

/* Its flags by strength, those of a strength it does not have 0. Its timer is of the same number. */
static const u32 flags_of[ST_AILMENTS][STRENGTHS] = {
    { STATUS_POISON_1, STATUS_POISON_1 | STATUS_POISON_2, STATUS_POISON },
    { STATUS_PARALYZE_1, STATUS_PARALYZE, 0 },
    { STATUS_DARK, 0, 0 },
    { STATUS_SLOW, 0, 0 },
    { STATUS_CURSED, 0, 0 },
    { TORCH, LONG_TORCH, 0 },
    { STATUS_CREATURES_HALTED, 0, 0 },
    { STATUS_FIRE_WARD, 0, 0 },
    { STATUS_POISON_WARD, 0, 0 },
    { STATUS_ATTACK_BOOST, 0, 0 },
    { 0x400000, 0, 0 },
    { STATUS_ACID_WARD, 0, 0 },
    { 0x800, 0, 0 },
};

static u32 all_flags(int which) {
    return flags_of[which][0] | flags_of[which][1] | flags_of[which][2];
}

int st_ailment_strength(int which) {
    const u32 now = viewer.status_flags & all_flags(which);
    int i;

    for (i = STRENGTHS - 1; i >= 0; i--) {
        if (flags_of[which][i] != 0 && (now & flags_of[which][i]) == flags_of[which][i]) {
            return i + 1;
        }
    }
    return now != 0; /* (one of the darkness's two) */
}

int st_ailment_ticks_left(int which) {
    const int level = viewer.timers.halves[which][0], peak = viewer.timers.halves[which][1];

    return st_ailment_strength(which) == 0 ? 0 : level < peak ? 2 * peak - level : level;
}

void st_ailment_give(int which, int strength, int ticks) {
    int i = strength < 1 ? 0 : strength > STRENGTHS ? STRENGTHS - 1 : strength - 1;

    while (flags_of[which][i] == 0) {
        i--;
    }
    ticks = ticks < 2 ? 2 : ticks > ST_AILMENT_LONGEST_TICKS ? ST_AILMENT_LONGEST_TICKS : ticks;
    viewer.status_flags = (viewer.status_flags & ~all_flags(which)) | flags_of[which][i];
    viewer.timers.halves[which][0] = 0;
    viewer.timers.halves[which][1] = (short)(ticks / 2);
    player_recalc_stats(); /* (slowness and the curse are in them) */
}

void st_ailment_cure(int which) {
    if (st_ailment_strength(which) == 0) {
        return;
    }
    viewer.status_flags &= ~all_flags(which);
    viewer.timers.halves[which][0] = 1; /* the last tick: the game itself does what is due at its end */
    viewer.timers.halves[which][1] = 0;
    player_recalc_stats();
}
