/*
 * Seamless doors, between its two files: st_seam.c (the door, the walk, the two games) and st_seam_fight.c (what hits
 * through the doorway). docs/SEAMLESS.md.
 */
#ifndef ST_SEAM_H
#define ST_SEAM_H

#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/world/vis.h>

typedef struct {
    u8 area, entry;       /* this side: the area, its sequence object (table B) */
    u8 to, to_entry;      /* the other side */
    u8 leaf;              /* table A */
    s8 ax, az;            /* the way out */
    s32 x, y, z;          /* the plane's middle, on the floor: the shut leaf's */
    s16 height;
    s16 wall;             /* the dead end's wall stands this far before the plane (negative: past it) */
    s16 drop;             /* the floor is seen this much lower at the doorway than it is walked on: it is sloped */
    s16 cut;              /* the areas are seen to change this far past the plane, inside the leaf's thickness */
    s16 pulled;           /* the leaf opens towards this side */
    s8 turned;            /* this side's leaf is turned half round, to open the way the other side's does */
    s16 shift;            /* and moved this far out, into the doorway's frame */
    s16 lift;             /* the area has this side's leaf this much too low: it is raised */
} SeamDoor;

#define HALF_WIDTH 800 /* a doorway's, and a little */

/* ---- st_seam.c ---- */

const SeamDoor *st_seam_door(void); /* this game's side */
int st_seam_open(void);             /* this is the player's game, with the door open and the other area running */
int st_seam_behind(void);           /* this is the other area's, in a tick of its own */
/* how far past the plane (negative: on this side) and how far off the doorway's middle */
void st_seam_measure(const SeamDoor *d, const VECTOR *p, int *past, int *off);
/* a point of this area where the other one has it, or (from_other) the other way; the quarter turns that go with it */
void st_seam_through(VECTOR *p, int from_other);
int st_seam_turn(int from_other);
void st_seam_quarter_turns(s16 *x, s16 *z, int turn);
/* the doorway's dead end moved `reach` past the plane (0: where the area has it); how it was */
int st_seam_dead_end(int reach);

/* the open door's leaf (a slot of table A) is drawn: how opaque over the other area's (RModelPart.fade) */
int st_seam_leaf_fade(int slot);

/* ---- st_seam_frame.c ---- */

void st_seam_cave_frames(void); /* the area's odd doorways made like all others (or, with the setting off, put back) */

/* ---- st_shaft.c ---- */

int st_shaft_inside(void); /* he is in the tower's shaft, and its sections are to be seen */
int st_shaft_visible(u16 *ids, int n, int room, int reach);
#define SHAFT_REACH 33000 /* 8 blocks: all that is seen at the game's own draw distance */
int st_shaft_sight(void); /* how far one sees with the player's */
/* the tower's other sections, for a longer draw distance (game/render/st_render_world.c): what of them is seen from
 * this one. Up to 2; `at`: a place there + `at` is the place here */
typedef struct {
    int index;            /* 1..3: its blocks' identities */
    const MapBlock *blocks; /* 512 */
    const u8 *model;
    int at[3];
    int top, bottom;      /* it goes from here to here (y, there) */
} ShaftSection;
int st_shaft_sections(ShaftSection *out);
int st_shaft_trim(u16 *ids, int n); /* the list without this section's walls past its ends: the new `n` */

/* ---- st_seam_fight.c ---- */

void st_seam_fight_reset(void);   /* a door opens */
void st_seam_fight_frame(void);   /* the player's game, every tick: what came from the other one */
void st_seam_fight_enter(void);   /* the other one, before its tick (on the host's stack): what came from the player's */
void st_seam_fight_behind(void);  /* the other one, after its tick's updates: what the player's is to know */
void st_seam_fight_crossed(void); /* the player has come into this one */
/* the turning he was at before the game's door stopped him (player_stop_motion) */
void st_seam_motion_back(void);
/* (game/st_cheats.c) the stand-in in the other area's game is hit: 1 (kept for the player's game, or nobody's) */
int st_seam_blow(u16 *damage, u16 scale, u16 effect, const VECTOR *from);

#endif
