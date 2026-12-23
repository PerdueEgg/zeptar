/*
 * The shots of the player's magic (game/st_shots.h). The game's effects have no number of their own: which life of its slot a shot is, is
 * kept here beside them.
 */
#include <kf/lib/types.h>
#include <kf/lib/null.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/effect/effect.h>
#include <game/math/math.h>
#include <port/magic.h>

#include "st_magic.h"
#include "st_shots.h"

#define NO_KIND (-1)
#define LIVES 0x8000 /* shot numbers begin again after so many */
#define SIZE_ONE 4096
#define SIZE_MOST 0x7fff
#define HEIGHT_FLAG 0x80000000U /* StEffect.attack_height has it beside the height */
#define TURN_MASK 0xfff

/* The running game's, so a part of its state */
static struct {
    s32 firing;                /* the kind of effect that is a shot now, NO_KIND */
    u16 lives;                 /* shots so far */
    u16 life[ST_EFFECT_SLOTS]; /* which of them is in the slot, 0 none */
    u8 is_new[ST_EFFECT_SLOTS];
} shots = { NO_KIND, 0, { 0 }, { 0 } };

void st_shots_state(PortStateIo *io) {
    PORT_STATE(io, shots);
}

static int number_of(int slot) {
    return shots.life[slot] * ST_EFFECT_SLOTS + slot;
}

static void begin_life(int slot, int is_new) {
    shots.lives = (u16)(shots.lives % (LIVES - 1) + 1);
    shots.life[slot] = shots.lives;
    shots.is_new[slot] = (u8)is_new;
}

void st_shots_firing(int kind) {
    shots.firing = kind;
}

void st_shots_fired(void) {
    shots.firing = NO_KIND;
}

/* The game leaves these as their models lie: they are the same from all sides */
static int is_left_unturned(int kind) {
    return kind == EFFECT_KIND_EXPLOSIVE || kind == EFFECT_KIND_FROZEN_HORNET || kind == EFFECT_KIND_QUEEN_EYES ||
        kind == EFFECT_KIND_CORROSIVE_ELEMENTS || kind == EFFECT_KIND_JUDGEMENT;
}

/* As the game turns those it does turn: the model's front is where it flies to */
static void point_ahead(StEffect *e) {
    vector_to_angles(e->velocity.vx, e->velocity.vy, e->velocity.vz, &e->rotation);
}

void st_shots_effect_made(StEffect *e) {
    const int slot = (int)(e - effects.slots);

    shots.life[slot] = 0;
    shots.is_new[slot] = 0;
    if (e->kind == shots.firing) {
        begin_life(slot, 1);
        if (is_left_unturned(e->kind) && port_magic_has_own_shot(st_magic_of_effect(e))) {
            point_ahead(e);
        }
    }
}

int st_shots_take_new(void) {
    int i;

    for (i = 0; i < ST_EFFECT_SLOTS; i++) {
        if (shots.is_new[i]) {
            shots.is_new[i] = 0;
            if (st_shot_effect(number_of(i)) != NULL) { /* (else it struck in the frame it was fired) */
                return number_of(i);
            }
        }
    }
    return 0;
}

StEffect *st_shot_effect(int shot) {
    const int slot = shot % ST_EFFECT_SLOTS, life = shot / ST_EFFECT_SLOTS;

    if (shot <= 0 || life == 0 || shots.life[slot] != life || effects.slots[slot].flags == ST_EFFECT_FREE) {
        return NULL;
    }
    return &effects.slots[slot];
}

void st_shot_set_velocity(StEffect *e, const SVECTOR *velocity) {
    SVECTOR before, after;

    if (velocity->vx != 0 || velocity->vy != 0 || velocity->vz != 0) {
        vector_to_angles(e->velocity.vx, e->velocity.vy, e->velocity.vz, &before);
        vector_to_angles(velocity->vx, velocity->vy, velocity->vz, &after);
        e->rotation.vx = (short)((e->rotation.vx + after.vx - before.vx) & TURN_MASK);
        e->rotation.vy = (short)((e->rotation.vy + after.vy - before.vy) & TURN_MASK);
    }
    e->velocity.vx = velocity->vx;
    e->velocity.vy = velocity->vy;
    e->velocity.vz = velocity->vz;
}

int st_shot_size(const StEffect *e) {
    return e->scale.vx * 100 / SIZE_ONE;
}

/* all of them up to SIZE_MOST, so their product is an int */
static int scaled(int value, int to, int from) {
    const int out = value * to / from;

    return out > SIZE_MOST ? SIZE_MOST : out;
}

void st_shot_set_size(StEffect *e, int percent) {
    const int from = e->scale.vx > 0 ? e->scale.vx : 1, asked = percent * SIZE_ONE / 100;
    const int to = asked > SIZE_MOST ? SIZE_MOST : asked < 1 ? 1 : asked;
    const u32 height = (u32)e->attack_height & ~HEIGHT_FLAG;

    e->scale.vx = (short)to;
    e->scale.vy = (short)scaled(e->scale.vy, to, from);
    e->scale.vz = (short)scaled(e->scale.vz, to, from);
    e->reach = (u16)scaled(e->reach > SIZE_MOST ? SIZE_MOST : e->reach, to, from);
    e->attack_height = ((u32)e->attack_height & HEIGHT_FLAG) | (u32)scaled(height > SIZE_MOST ? SIZE_MOST : (int)height, to, from);
}

static StEffect *spawn_like(const StEffect *e, VECTOR *at, SVECTOR *velocity, SVECTOR *rotation) {
    switch (e->kind) {
    case EFFECT_KIND_BOW_SHOT_0:
    case EFFECT_KIND_BOW_SHOT_1:
    case EFFECT_KIND_BOW_SHOT_2:
    case EFFECT_KIND_BOW_SHOT_3:
        return effect_spawn(e->spawn_type, e->flags, e->kind, at, velocity, rotation, e->state2.h);
    default:
        return effect_spawn(e->spawn_type, e->flags, e->kind, at, velocity, e->scale.vx, rotation, 0);
    }
}

int st_shot_split(const StEffect *e, const SVECTOR *velocity) {
    VECTOR at = e->position;
    SVECTOR rotation = e->rotation, first = e->velocity;
    StEffect *made;

    st_magic_spawns_for(e);
    made = spawn_like(e, &at, &first, &rotation);
    st_magic_spawns_for(NULL);
    if (made == NULL || made->flags == ST_EFFECT_FREE) {
        return 0;
    }
    made->life = e->life;
    made->rotation = rotation; /* (not every kind takes the one given) */
    st_shot_set_velocity(made, velocity);
    begin_life((int)(made - effects.slots), 0);
    return number_of((int)(made - effects.slots));
}
