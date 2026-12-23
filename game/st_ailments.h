/*
 * What ails the player, or helps them, for a time: the game's poison and curse, its torches and wards (viewer.status_flags and its timers),
 * for the mods' scripts. The game's thread.
 */
#ifndef ST_AILMENTS_H
#define ST_AILMENTS_H

#define ST_AILMENT_LONGEST_TICKS 60000 /* 50 minutes */

enum { /* (ZeptarPlayer.Ailment has the same order) */
    ST_AILMENT_POISON, /* strength 1 to 3 */
    ST_AILMENT_PARALYSIS, /* 1: no walking, 2: no turning, casting or menu either */
    ST_AILMENT_DARKNESS,
    ST_AILMENT_SLOWNESS,
    ST_AILMENT_CURSE,
    ST_AILMENT_TORCH, /* 1, or 2 as the long one */
    ST_AILMENT_CREATURES_HALTED,
    ST_AILMENT_FIRE_WARD,
    ST_AILMENT_POISON_WARD,
    ST_AILMENT_ATTACK_BOOST,
    ST_AILMENT_LIGHT,
    ST_AILMENT_ACID_WARD,
    ST_AILMENT_MAGIC_UNSEALED, /* spells in spite of what is worn that forbids them */
    ST_AILMENTS
};

/* 0: the player does not have it */
int st_ailment_strength(int which);
int st_ailment_ticks_left(int which);
/* Over what there was of it; a strength it does not have is its greatest. No ward or resistance keeps it off */
void st_ailment_give(int which, int strength, int ticks);
void st_ailment_cure(int which);

#endif
