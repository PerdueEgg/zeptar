/*
 * Seamless doors, the game's side (port/include/port/seam.h, docs/SEAMLESS.md).
 *
 * What the game does. A door to another area is a sequence object (table B, kind 224) with a creature for its leaf
 * (table A, entries 56..63). The event button in its cell starts object_sequence_state 1: the sound, then 2 while
 * the leaf turns and the player stands still, 3 when it is open: the next area is loaded under a black picture and
 * the player set down in the same doorway there. Behind the leaf there is nothing: a dead end of collision and the
 * background's black. The object names the matching cell of the other area and the quarter turns between the two, so
 * the two sides are known exactly (st_seam_doors.inc).
 *
 * What the port does:
 * - as the leaf starts to turn, the other area's game is made (port_seam_open): a copy of this one that goes through
 *   the door and loads its area; from then on it runs a tick for each of this one's, with nobody in it;
 * - the doorway is drawn with that area behind it, at its place (port/render); the player is never held
 *   (the leaf is in his way until it is half open), and the doorway's dead end is moved out of the way;
 * - as the player crosses the plane the two areas are joined at, the two games change places: what is his (the
 *   viewer, the inventory, the progress) goes with him, and the area left runs on behind him;
 * - the leaf shuts once he is two cells away, and the other game is dropped.
 * With the setting off (or the PS1 look, or a renderer that cannot draw it) the game's own door runs untouched.
 */
#include <kf/lib/types.h>
#include <kf/lib/null.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/core/data.h>
#include <game/area/area.h>
#include <game/area/area_ids.h>
#include <game/cd/cd.h>
#include <game/creature/creature.h>
#include <game/effect/effect.h>
#include <game/item/item.h>
#include <game/menu/menu.h>
#include <game/object/object.h>
#include <game/player/player.h>
#include <game/player/player_ids.h>
#include <game/player/equip_slots.h>
#include <game/save/save.h>
#include <game/sound/sound.h>
#include <game/world/lighting.h>
#include <game/world/vis.h>
#include <game/world/world_ids.h>
#include <game/collision/collision.h>
#include <port/host.h>
#include <port/magic.h>
#include <port/render_model.h>
#include <port/seam.h>
#include "st_magic.h"
#include "st_seam.h"

static const SeamDoor doors[] = {
#include "st_seam_doors.inc"
};
#define DOORS ((int)(sizeof doors / sizeof doors[0]))

enum {
    SEAM_NONE,
    SEAM_OPENING, /* the leaf turns; the other area's game is asked for, then there */
    SEAM_OPEN,
    SEAM_CLOSING
};

#define HALF_DOOR 512      /* the player's middle stays this near the doorway's (its half width, 768, less his radius) */
#define REACH 448          /* the dead end is moved this much out (the shots': st_seam_fight.c) */
#define DROP_RUN 4         /* the Cursed Region's doorways: the floor seen goes down 1 in 4 */
#define DROP_WALL 256      /* to a cell's middle, this far past the dead end */
#define LEAF_STEP 128      /* the game's own */
#define LEAF_OPEN 3584
#define LEAF_PASS 2048     /* the leaf is open enough to walk */
#define LEAF_LONG 2048     /* a leaf that opens towards the player: its length, */
#define LEAF_ANGLE 944     /* how far it turns (83 degrees), */
#define LEAF_CHANGED 2304  /* by then the leaf looks as the open one: hardly sooner can he go through */
#define LEAF_CLEAR 420     /* and how near to it he may be */
#define SHUT_DISTANCE 8192 /* the game's doors shut at this distance too */
#define SETTLE_MAX 60
#define MOVED_MAX 96
#define ITEM_TYPES_N ((int)(sizeof vis_table_c.types / sizeof vis_table_c.types[0]))
#define COLLECTED_WORDS ((int)(sizeof vis_table_c.collected_bits / 4))
#define PLACED_WORDS ((int)(sizeof vis_table_c.placed_bits / 4))

/* what is the player's and not the area's, beside the viewer. Either game may change it (the one he is in; the other
 * as its area loads, or a creature dies there): word by word, a change made where he is wins, else the other's stays */
typedef struct {
    GameProgress progress;
    Inventory inventory;
    u32 collected[COLLECTED_WORDS], placed[PLACED_WORDS];
    u8 durability[(ITEM_TYPES_N + 3) & ~3];
    s16 light_mode[AREA_ROOM];
    u8 settings[(sizeof(game_settings) + 3) & ~3u];
    /* the things dropped in any area (table C, 32..63) */
    u8 drop_counts[8];
    struct {
        VECTOR position;
        SVECTOR rotation;
        u16 item, block, flags, speed;
        u8 state, area, bounces, bias;
    } drops[32];
} Common;

static struct {
    int phase;
    int door;         /* this game's side of it */
    int behind;       /* this is the other area's game: nobody is in it */
    int entered;      /* the player has been in this area since the door opened: its title was shown */
    int shown;        /* the doorway is drawn */
    int failed;       /* the other area's game could not be made: this opening is the game's own */
    int step, idle;   /* the settling's count */
    int making;       /* how far the copy that becomes the other game is */
    Viewer keep;      /* the player as he came through */
    int leaf_type;    /* the leaf's creature type, whose radius is 0 while the door is open (-1: none) */
    u16 leaf_radius;
    int open, reach;  /* the dead end is moved, this far out */
    int moved;
    struct {
        u16 *at;
        s16 was;
    } vertices[MOVED_MAX];
    Common base;      /* (the other game) what it was last given */
} seam;

/* the player's things on the way from his game to the other: in neither game's memory */
static struct {
    Viewer viewer;    /* as he stands in the other area */
    __typeof__(pad_state) pad;
    int magic[2];     /* in his hands: its models are loaded, and viewer.magic_ids does not tell the mods' apart */
    Common common;
    /* the open door's leaf. Each area has one of its own make, light and fog, in its own game. Both are in
     * one place (leaf_place); which is seen: leaf_change */
    int leaf_in;      /* the area he is in: its leaf moves, the other's follows it */
    int leaf_frame, leaf_step;
    int leaf_from;    /* the area the door was opened from */
    int leaf_part;    /* and how much of its leaf is seen: 0..4096 */
    int next_frame, next_part; /* both a tick on: the other game's picture is a tick old when it is seen */
} carry;

/* ---- geometry ---------------------------------------------------------------------------------- */

/* how far past the plane (negative: on this side) and how far off the doorway's middle */
void st_seam_measure(const SeamDoor *d, const VECTOR *p, int *past, int *off) {
    int dx = p->vx - d->x, dz = p->vz - d->z;

    *past = dx * d->ax + dz * d->az;
    *off = -dx * d->az + dz * d->ax;
}

/* a unit axis's heading in 1024ths of a turn: forward at heading h is (-sin h, cos h) */
static int axis_heading(int ax, int az) {
    return az > 0 ? 0 : ax < 0 ? 1 : az < 0 ? 2 : 3;
}

static int other_side(int door) {
    int i;

    for (i = 0; i < DOORS; i++) {
        if (doors[i].area == doors[door].to && doors[i].entry == doors[door].to_entry) {
            return i;
        }
    }
    return -1;
}

static int find_door(void) {
    int i, best = -1, best_d = 0;

    for (i = 0; i < DOORS; i++) {
        int past, off, dy;

        if (doors[i].area != area_state.area) {
            continue;
        }
        st_seam_measure(&doors[i], (VECTOR *)&viewer.position, &past, &off);
        dy = viewer.position.vy + 1600 - doors[i].y;
        off = off < 0 ? -off : off;
        past = past < 0 ? -past : past;
        if (past > 5000 || off > 2048 || dy > 2048 || dy < -2048) {
            continue;
        }
        if (best < 0 || past + off < best_d) {
            best = i;
            best_d = past + off;
        }
    }
    return best;
}

static void show(int door) {
    PortSeamSide side[2];
    int i, k;

    if (door < 0) {
        port_seam_show(NULL, NULL);
        return;
    }
    for (i = 0, k = door; i < 2; i++, k = other_side(door)) {
        side[i].area = doors[k].area;
        side[i].leaf = doors[k].leaf;
        side[i].ax = doors[k].ax;
        side[i].az = doors[k].az;
        side[i].x = doors[k].x;
        side[i].y = doors[k].y;
        side[i].z = doors[k].z;
        side[i].height = doors[k].height;
        side[i].cut = doors[k].cut;
    }
    port_seam_show(&side[0], &side[1]);
}

/* ---- the doorway's dead end ---------------------------------------------------------------------- */

/* The wall across the doorway's far end, the floor, the ceiling and the side walls meet at the plane: their vertices
 * on it are moved out, in the area's collision in memory (shared by the area's doorways of the same part, whose own
 * leaves stay shut). Put back by dead_end_restore. */
static void vertex_set(u16 *at, int to) {
    if (seam.moved < MOVED_MAX) {
        seam.vertices[seam.moved].at = at;
        seam.vertices[seam.moved].was = (s16)*at;
        seam.moved++;
        *at = (u16)to;
    }
}

/* the part's floors down by 1 in DROP_RUN towards the doorway: their normals (the floor's height is measured along
 * them) */
static void floor_slope(u8 *base, const CollisionPart *part, int along_x, int positive) {
    const u8 *f = base + part->faces + part->n18 * 20 + part->n1c * 28 + part->n1a * 24 + part->n1e * 32;
    int n = part->n_tris + part->n_quads, i, k;

    for (i = 0; i < n; i++) {
        const CollisionTri *t = (const CollisionTri *)f;
        SVECTOR *normal = (SVECTOR *)(base + part->normals + t->normal);
        u16 *side = along_x ? (u16 *)&normal->vx : (u16 *)&normal->vz;

        f += i < part->n_tris ? sizeof(CollisionTri) : sizeof(CollisionQuad);
        for (k = 0; k < seam.moved && seam.vertices[k].at != side; k++) {
        }
        if (!(t->flags & 1) || k < seam.moved) {
            continue;
        }
        vertex_set(side, positive ? 994 : -994); /* 4096 * (1, -4) / sqrt(17) */
        vertex_set((u16 *)&normal->vy, -3974);
    }
}

static void dead_end_move(const SeamDoor *d, int reach) {
    u8 *base = (u8 *)area_collision_buffer + 12;
    int b;

    if (seam.open) {
        return;
    }
    seam.open = 1;
    seam.reach = reach;
    seam.moved = 0;
    for (b = 0; b < 512; b++) {
        const MapBlock *r = &vis_records[b];
        const CollisionPart *part;
        const MATRIX *turn;
        int ox, oy, oz, v, c, out, sloped;

        if (r->cell_x == 255) {
            continue;
        }
        ox = r->cell_x << 12;
        oy = (r->cell_y << 12) + ((r->y_offset - 128) << 7);
        oz = r->cell_z << 12;
        if (ox - d->x > 2200 || ox - d->x < -2200 || oz - d->z > 2200 || oz - d->z < -2200 || oy - d->y > 2200 ||
            oy - d->y < -2200) {
            continue;
        }
        part = (const CollisionPart *)base + r->part;
        turn = &quarter_turn_matrices[r->turn & 3];
        /* the way out in the part's own axes (the turn's transpose); exactly one is not 0 */
        c = turn->m[0][0] * d->ax + turn->m[2][0] * d->az; /* along the part's x */
        out = c != 0 ? c : turn->m[0][2] * d->ax + turn->m[2][2] * d->az;
        sloped = 0;
        for (v = 0; v < part->n_vertices; v++) {
            SVECTOR *p = (SVECTOR *)(base + part->vertices) + v;
            int wx = ox + (turn->m[0][0] * p->vx + turn->m[0][2] * p->vz) / 4096;
            int wz = oz + (turn->m[2][0] * p->vx + turn->m[2][2] * p->vz) / 4096;
            int past = (wx - d->x) * d->ax + (wz - d->z) * d->az, off = -(wx - d->x) * d->az + (wz - d->z) * d->ax;
            int k;
            u16 *at;
            int by;

            /* the wall's, and the floor's and the ceiling's, which go on a little behind it in some doorways; those
             * already further out stay */
            if (past + d->wall < -24 || past >= reach) {
                continue;
            }
            if (past + d->wall > 24 && (off < -HALF_WIDTH || off > HALF_WIDTH)) {
                continue; /* (not the doorway's) */
            }
            by = reach - past;
            at = c != 0 ? (u16 *)&p->vx : (u16 *)&p->vz;
            for (k = 0; k < seam.moved && seam.vertices[k].at != at; k++) {
            }
            if (k < seam.moved) {
                continue; /* (a part drawn twice here) */
            }
            vertex_set(at, (s16)*at + (out > 0 ? by : -by));
            if (d->drop != 0 && oy + p->vy > d->y - d->drop - 24) {
                vertex_set((u16 *)&p->vy, p->vy + d->drop + (by - DROP_WALL) / DROP_RUN);
                sloped = 1;
            }
        }
        if (sloped) {
            floor_slope(base, part, c != 0, out > 0);
        }
    }
}

static void dead_end_restore(void) {
    int k;

    if (!seam.open) {
        return;
    }
    for (k = 0; k < seam.moved; k++) {
        *seam.vertices[k].at = (u16)seam.vertices[k].was;
    }
    seam.open = 0;
    seam.moved = 0;
}

/* ---- the leaf ------------------------------------------------------------------------------------ */

static void leaf_collide(const SeamDoor *d, int on) {
    if (on) {
        if (seam.leaf_type >= 0) {
            vis_table_a.types[seam.leaf_type].radius = seam.leaf_radius;
        }
        seam.leaf_type = -1;
    } else if (seam.leaf_type < 0) {
        seam.leaf_type = vis_table_a.entries[d->leaf].type;
        seam.leaf_radius = vis_table_a.types[seam.leaf_type].radius;
        vis_table_a.types[seam.leaf_type].radius = 0;
    }
}

/* the door as the area has it when it is shut */
static void door_restore(const SeamDoor *d) {
    Creature *leaf = &vis_table_a.entries[d->leaf];

    dead_end_restore();
    leaf_collide(d, 1);
    vis_table_b.entries[d->entry].kind = OBJECT_KIND_SEQUENCE;
    leaf->visibility = 0;
    leaf->anim_frame = 0;
    leaf->anim_step = 0;
}

static void leaf_sound(const SeamDoor *d) {
    Creature *leaf = &vis_table_a.entries[d->leaf];

    sound_play_at(leaf->model_slot * 10 + 48, &leaf->position, 127, 0);
}

/* The area's leaves that are not where the other side has them (SeamDoor.turned, .shift, .lift) put there, or, with the setting
 * off, back where the area has them (creature_return_home). With no door open: the leaf of an open one stays */
static void leaf_place(void) {
    int i, on = port_seam_available();

    st_seam_cave_frames();
    for (i = 0; i < DOORS; i++) {
        const SeamDoor *d = &doors[i];
        Creature *leaf = &vis_table_a.entries[d->leaf];
        const MapBlock *r;
        int x, y, z, to_x, to_z;

        if (d->area != area_state.area || (!d->turned && d->shift == 0 && d->lift == 0) || leaf->spawn_chance == 255) {
            continue;
        }
        r = &vis_records[leaf->home_block];
        y = leaf->position.vy;
        if (d->lift != 0 && (y == d->y || y == d->y + d->lift)) {
            leaf->position.vy = on ? d->y : d->y + d->lift;
        }
        if (!d->turned && d->shift == 0) {
            continue;
        }
        x = (r->cell_x << 12) + leaf->home_offset_x;
        z = (r->cell_z << 12) + leaf->home_offset_z;
        to_x = d->turned ? 2 * d->x - x : x + d->ax * d->shift;
        to_z = d->turned ? 2 * d->z - z : z + d->az * d->shift;
        if (!on) {
            int k = to_x;

            to_x = x;
            x = k;
            k = to_z;
            to_z = z;
            z = k;
        }
        if (leaf->position.vx == x && leaf->position.vz == z) {
            leaf->position.vx = to_x;
            leaf->position.vz = to_z;
            leaf->rotation.vy = (leaf->rotation.vy + (d->turned ? 2048 : 0)) & 0xfff;
        }
    }
}

/* The leaf is drawn by its game all the time, also while nothing of it is to be seen (st_seam_leaf_fade leaves it out of
 * the picture). The game reads a creature's model and textures as it comes into sight, and lets it come up out of the
 * dark for 32 ticks: so would the leaf, as it takes the other one's place */
static void leaf_ready(Creature *leaf) {
    if (leaf->fade != -1) {
        leaf->fade = -1;
        leaf->status.bytes[2] &= 0xf2; /* (creatures_update's) */
    }
}

/* both games, before the picture: the leaf as it is seen */
static void leaf_show(const SeamDoor *d) {
    Creature *leaf = &vis_table_a.entries[d->leaf];

    if (carry.leaf_in == area_state.area) {
        carry.leaf_frame = (s16)leaf->anim_frame;
        carry.leaf_step = leaf->anim_step;
    } else {
        leaf->anim_frame = carry.next_frame;
        leaf->anim_step = 0;
    }
    leaf->visibility = 1;
    if (carry.leaf_in != area_state.area) {
        leaf_ready(leaf);
    }
}

/* The player's game: how much of his area's leaf is seen. A leaf that stands open is that of the area it opens into,
 * from either side: where that is the other one, his own gives way to it as the leaf opens, and takes its place again as
 * it shuts */
static int leaf_part(const SeamDoor *d, int frame) {
    return d->pulled ? 4096 : frame >= LEAF_CHANGED ? 0 : 4096 - frame * 4096 / LEAF_CHANGED;
}

static void leaf_change(const SeamDoor *d) {
    const Creature *leaf = &vis_table_a.entries[d->leaf];
    int frame = (s16)leaf->anim_frame, step = leaf->anim_step;

    carry.leaf_part = carry.next_part; /* (what the other game's picture was told) */
    frame += step;
    carry.next_frame = step > 0 && frame + step > LEAF_OPEN ? 4095 : frame < 0 ? 0 : frame; /* (leaf_stop) */
    carry.next_part = seam.shown ? leaf_part(d, carry.next_frame) : 4096;
}

int st_seam_leaf_fade(int slot) {
    const SeamDoor *d = &doors[seam.door];
    int part = carry.leaf_part * 255 / 4096;

    if ((seam.phase == SEAM_NONE && !seam.behind) || slot != d->leaf) {
        return 0;
    }
    if (carry.leaf_in != area_state.area) { /* (his is drawn over it: all of it is there until his is too) */
        return carry.next_part >= 4096 ? R_LEAF_UNSEEN : 0;
    }
    if (carry.leaf_part >= 4096) {
        return 0;
    }
    if (carry.leaf_part <= 0) {
        return R_LEAF_UNSEEN;
    }
    return part > 0 ? part : 1;
}

/* this side's leaf stands open */
static void door_hold(const SeamDoor *d) {
    Creature *leaf = &vis_table_a.entries[d->leaf];

    vis_table_b.entries[d->entry].kind = OBJECT_KIND_NONE;
    leaf_collide(d, 0);
    leaf->anim_step = 0;
    leaf->anim_frame = 4095;
    leaf->visibility = 1;
    leaf_ready(leaf);
}

/* a turning leaf stands still once it is open (the animation would go round and start again, shut). The player may have
 * gone through before that: then the leaf is in the game behind him */
static void leaf_stop(const SeamDoor *d) {
    Creature *leaf = &vis_table_a.entries[d->leaf];

    if (leaf->anim_step > 0 && (s16)leaf->anim_frame + leaf->anim_step > LEAF_OPEN) {
        leaf->anim_step = 0;
        leaf->anim_frame = 4095;
    }
}

/* a leaf that opens towards the player takes him along, as the doors inside the areas do, but leaves him his hands and
 * feet: he stays LEAF_CLEAR off it until its end has gone by him. It hangs at off = LEAF_LONG / 2 */
static void leaf_push(const SeamDoor *d) {
    static __typeof__(vis_lists) was;
    const Creature *leaf = &vis_table_a.entries[d->leaf];
    int past, off, angle, c, s, side, end, to, hit, solid = seam.leaf_type < 0;

    if (!d->pulled || leaf->anim_step <= 0 || carry.leaf_from != area_state.area) { /* (or come through behind it) */
        return;
    }
    st_seam_measure(d, (VECTOR *)&viewer.position, &past, &off);
    angle = (s16)leaf->anim_frame * LEAF_ANGLE / 4096;
    c = rcos(angle);
    s = rsin(angle);
    side = LEAF_LONG / 2 - off;
    end = LEAF_LONG * c / 4096;
    if (past > 0 || past < -2600 || side < 0 || side - end >= LEAF_CLEAR) {
        return;
    }
    to = (LEAF_CLEAR * 4096 + side * s) / c;
    if ((side * c + to * s) / 4096 > LEAF_LONG) { /* (by its end) */
        to = LEAF_LONG * s / 4096 + SquareRoot0(LEAF_CLEAR * LEAF_CLEAR - (side - end) * (side - end));
    }
    to += past;
    if (to <= 0) {
        return;
    }
    /* (not into what is behind him; the leaf itself is round to the game) */
    if (solid) {
        leaf_collide(d, 0);
    }
    was = vis_lists;
    vis_lists.position = viewer.position;
    vis_lists.radius = 256;
    vis_lists.height = 1600;
    vis_lists.velocity.vx = -to * d->ax;
    vis_lists.velocity.vy = 0;
    vis_lists.velocity.vz = -to * d->az;
    vis_lists.speed = to;
    vis_lists.heading = ratan2(vis_lists.velocity.vz, vis_lists.velocity.vx);
    vis_lists.tests = 1074;
    hit = collision_query(&vis_lists) & ~1;
    vis_lists = was;
    if (solid) {
        leaf_collide(d, 1);
    }
    if (!hit) {
        viewer.position.vx -= to * d->ax;
        viewer.position.vz -= to * d->az;
    }
}

/* ---- the player's things ------------------------------------------------------------------------- */

static void bytes_copy(void *to, const void *from, int n) {
    u8 *t = to;
    const u8 *f = from;

    while (n-- > 0) {
        *t++ = *f++;
    }
}

static void common_read(Common *c) {
    int i;

    c->progress = game_progress;
    c->inventory = inventory;
    bytes_copy(c->collected, vis_table_c.collected_bits, sizeof c->collected);
    bytes_copy(c->placed, vis_table_c.placed_bits, sizeof c->placed);
    for (i = 0; i < ITEM_TYPES_N; i++) {
        c->durability[i] = vis_table_c.types[i].durability;
    }
    bytes_copy(c->light_mode, lighting.area_mode, sizeof c->light_mode);
    bytes_copy(c->settings, &game_settings, sizeof game_settings);
    bytes_copy(c->drop_counts, vis_table_c.ground_item_counts, sizeof vis_table_c.ground_item_counts);
    for (i = 0; i < 32; i++) {
        const GroundItem *e = &vis_table_c.entries[32 + i];

        c->drops[i].position = e->position;
        c->drops[i].rotation = e->rotation;
        c->drops[i].item = e->item;
        c->drops[i].block = e->block;
        c->drops[i].flags = e->item_flags;
        c->drops[i].speed = (u16)e->vertical_speed;
        c->drops[i].state = e->state;
        c->drops[i].area = e->area;
        c->drops[i].bounces = (u8)e->bounces;
        c->drops[i].bias = (u8)e->depth_bias;
    }
}

static void common_write(const Common *c, int drops) {
    int i;

    game_progress = c->progress;
    inventory = c->inventory;
    bytes_copy(vis_table_c.collected_bits, c->collected, sizeof c->collected);
    bytes_copy(vis_table_c.placed_bits, c->placed, sizeof c->placed);
    for (i = 0; i < ITEM_TYPES_N; i++) {
        vis_table_c.types[i].durability = c->durability[i];
    }
    bytes_copy(lighting.area_mode, c->light_mode, sizeof c->light_mode);
    bytes_copy(&game_settings, c->settings, sizeof game_settings);
    if (!drops) {
        return;
    }
    bytes_copy(vis_table_c.ground_item_counts, c->drop_counts, sizeof vis_table_c.ground_item_counts);
    for (i = 0; i < 32; i++) {
        GroundItem *e = &vis_table_c.entries[32 + i];

        if (e->item != c->drops[i].item) {
            e->anim_slot.slot = NULL; /* (found again when it is drawn) */
        }
        e->position = c->drops[i].position;
        e->rotation = c->drops[i].rotation;
        e->item = c->drops[i].item;
        e->block = c->drops[i].block;
        e->item_flags = c->drops[i].flags;
        e->vertical_speed = (s16)c->drops[i].speed;
        e->state = c->drops[i].state;
        e->prev_state = 0;
        e->draw_flags = 0;
        e->area = c->drops[i].area;
        e->bounces = (s8)c->drops[i].bounces;
        e->depth_bias = (s8)c->drops[i].bias;
        if (e->item < ITEM_TYPES_N && e->area == area_state.area && e->state != GROUND_ITEM_NONE) {
            u8 *slot = &vis_table_c.model_slots[ITEM_MODEL(&vis_table_c.types[e->item])];

            if (*slot == 0xff) { /* (as it is dropped: a place for its picture) */
                *slot = ITEM_PICTURE_SLOT(ITEM_MODEL(&vis_table_c.types[e->item]));
            }
        }
    }
}

/* what changed in the player's game since the last time, into this one */
static void common_merge(const Common *from) {
    static Common mine;
    const u32 *f = (const u32 *)from;
    u32 *b = (u32 *)&seam.base, *m = (u32 *)&mine;
    int n = (int)(__builtin_offsetof(Common, drop_counts) / 4), i, drops = 0;

    common_read(&mine);
    for (i = 0; i < n; i++) {
        if (f[i] != b[i]) {
            m[i] = f[i];
        }
    }
    /* (the drops one by one, whole) */
    for (i = 2; i < 4; i++) { /* (how many: the two lists; the other counts are the area's) */
        if (from->drop_counts[i] != seam.base.drop_counts[i]) {
            mine.drop_counts[i] = from->drop_counts[i];
            drops = 1;
        }
    }
    for (i = 0; i < 32; i++) {
        if (__builtin_memcmp(&from->drops[i], &seam.base.drops[i], sizeof from->drops[i]) != 0) {
            mine.drops[i] = from->drops[i];
            drops = 1;
        }
    }
    common_write(&mine, drops);
    seam.base = *from;
}

void st_seam_quarter_turns(s16 *x, s16 *z, int turn) {
    while (turn-- > 0) { /* a quarter turn more of the heading takes (x, z) to (-z, x) */
        s16 was = *x;

        *x = (s16)-*z;
        *z = was;
    }
}

/* a point at `door`, in its area, where the doorway's other side has it; and the quarter turns between the two */
static void point_through(int door, VECTOR *p) {
    const SeamDoor *d = &doors[door], *o = &doors[other_side(door)];
    int past, off;

    p->vy += o->y - d->y;
    st_seam_measure(d, p, &past, &off);
    /* the other side's axis points back at us: ours goes on as minus it */
    p->vx = o->x - past * o->ax + off * o->az;
    p->vz = o->z - past * o->az - off * o->ax;
}

static int turn_through(int door) {
    const SeamDoor *d = &doors[door], *o = &doors[other_side(door)];

    return (axis_heading(-o->ax, -o->az) - axis_heading(d->ax, d->az)) & 3;
}

/* the player at `door`, in its area, as he stands in the doorway's other side's */
static void viewer_through(int door, Viewer *v) {
    int turn = turn_through(door);

    point_through(door, (VECTOR *)&v->position);
    v->view_rot.vy = (v->view_rot.vy + turn * 1024) & 0xfff;
    v->rotation.vy = (v->rotation.vy + turn * 1024) & 0xfff;
    st_seam_quarter_turns(&v->push_x, &v->push_z, turn);
    st_seam_quarter_turns(&v->velocity.vx, &v->velocity.vz, turn);
}

/* the player as carried, with this game's own pointers: into its block table, its models' and animations' heap */
static void viewer_take(void) {
    Viewer was = viewer;
    int i;

    viewer = carry.viewer;
    viewer.block_record = was.block_record;
    viewer.prev_block_record = was.prev_block_record;
    viewer.block = was.block;
    for (i = 0; i < 4; i++) {
        viewer.slot_model_info[i] = was.slot_model_info[i];
        viewer.slot_model_files[i] = was.slot_model_files[i];
        viewer.slot_anims[i] = was.slot_anims[i];
        viewer.slot_model_ids[i] = was.slot_model_ids[i];
        viewer.slot_sounds[i] = was.slot_sounds[i];
    }
    for (i = 0; i < 2; i++) {
        viewer.magic_defs[i] = was.magic_defs[i];
        viewer.magic_buffers[i] = was.magic_buffers[i];
        viewer.magic_ids[i] = was.magic_ids[i];
    }
}

/* he changed what he holds since the other game was made: its models, in this one */
static void hands_load(void) {
    static const u8 hands[4] = { EQUIP_SLOT_RIGHT_HAND, EQUIP_SLOT_LEFT_HAND, EQUIP_SLOT_RIGHT_RESERVE,
        EQUIP_SLOT_LEFT_RESERVE };
    static const u8 magic[2] = { EQUIP_SLOT_RIGHT_MAGIC, EQUIP_SLOT_LEFT_MAGIC };
    int i;

    for (i = 0; i < 4; i++) {
        if (viewer.slot_model_ids[i] != carry.viewer.slot_model_ids[i]) {
            player_load_equipment_model(viewer.equipment[hands[i]], (u8)i, 0);
        }
    }
    for (i = 0; i < 2; i++) {
        if (st_magic_in_hand(i) != carry.magic[i]) {
            player_load_magic(viewer.equipment[magic[i]], (u8)i);
        }
    }
}

static int hands_differ(void) {
    return st_magic_in_hand(0) != carry.magic[0] || st_magic_in_hand(1) != carry.magic[1];
}

/* ---- the other area's game ------------------------------------------------------------------------ */

/* Loads the other side's area with the player a step past the plane (objects_update's warp, without its fades). The
 * old area's changes are put back first. */
static void go_through(int door) {
    const SeamDoor *d = &doors[door], *o = &doors[other_side(door)];
    int i;

    viewer.position.vx = d->x + d->ax * 64;
    viewer.position.vz = d->z + d->az * 64;
    viewer.position.vy = d->y - 1600;
    door_restore(d);
    vis_table_a.object_sequence_state = 0;
    /* The area chooses its light afresh, as the game's warps have it. Its doors do not: gone through while the light still
     * changes (a torch lit within the last 64 ticks), the next area stayed dark with the torch burning, in retail too */
    lighting_clear_requests();
    area_request_load(o->area, o->area, o->area, o->area, o->area, 127, 127, 127, 0, 0, 0);
    viewer_through(door, &viewer);
    for (i = 0; i < ST_EFFECT_SLOTS; i++) {
        effects.slots[i].flags = ST_EFFECT_FREE;
    }
    vis_table_a.push_x = vis_table_a.push_y = vis_table_a.push_z = 0;
    vis_table_b.push_x = vis_table_b.push_y = vis_table_b.push_z = 0;
    vis_lists.floor_push_x = vis_lists.floor_push_y = vis_lists.floor_push_z = 0;
    do {
        cd_wait_frame();
        area_load_update();
    } while (area_state.loading != 0);
    vis_lists.n_sources = 0;
    vis_collect_sources((VECTOR *)&viewer.position.vx, NULL, NULL);
    if (vis_lists.n_sources) {
        viewer.block_record = &vis_records[vis_lists.sources[0]];
        viewer.prev_block_record = viewer.block_record;
        viewer.block = vis_lists.sources[0];
    }
    viewer.update_all_spawns = 1;
    creatures_update();
    seam.door = other_side(door);
    seam.entered = 0;
    leaf_place();
    door_hold(o);
    seam.keep = viewer;
    seam.step = seam.idle = 0;
}

/* the frames after the load: the models the new place needs are read (by the passes that draw them); the player
 * stands as he came. 1: done */
static int settled(void) {
    viewer = seam.keep;
    if (cd_state.current == cd_state.next_free && cd_state.current->kind == CD_REQUEST_NONE) {
        seam.idle++;
    } else {
        seam.idle = 0;
    }
    return (++seam.step >= 3 && seam.idle >= 2) || seam.step >= SETTLE_MAX;
}

/* the player's eye for this tick's picture: in the doorway, looking out, with all that is around in the picture and not
 * only what is in view (the picture is drawn from where he is, port/render) */
static void stand_in_doorway(void) {
    const SeamDoor *d = &doors[seam.door];

    viewer.position.vx = d->x - d->ax * 64;
    viewer.position.vz = d->z - d->az * 64;
    viewer.position.vy = d->y - 1600;
    viewer.view_rot.vx = viewer.view_rot.vz = 0;
    viewer.view_rot.vy = (axis_heading(-d->ax, -d->az) * 1024) & 0xfff;
    viewer.rotation = viewer.view_rot;
    viewer.bob_offset = 0;
    viewer.rot_offset.word = 0;
    viewer.roll_offset = 0;
    viewer.shake_timer = -1;
    viewer.shake_pitch = viewer.shake_yaw = viewer.shake_roll = 0;
    world_state.no_plane_test = 1;
}

static void behind_frame(void) {
    const SeamDoor *d = &doors[seam.door];

    if (seam.making == 1) { /* the copy: through the door */
        common_read(&seam.base); /* (what the load changes of it is this area's news) */
        go_through(seam.door);
        seam.making = 2;
    } else if (seam.making == 2) {
        if (settled()) {
            seam.making = 3;
        }
    } else {
        seam.making = 0;
        if (hands_differ()) {
            port_seam_arrived(); /* (they have to be read: this tick may take longer) */
            hands_load();
        }
        st_seam_fight_behind();
        leaf_show(d);
    }
    stand_in_doorway();
}

/* after the area's own frame hook (a speech it starts does not end in the tick: it is taken back, port/platform/seam.c) */
void st_seam_frame_done(void) {
    const SeamDoor *d = &doors[seam.door];

    if (seam.making == 0) {
        if (area_state.loading != 0 || area_state.area != d->area || vis_table_a.object_sequence_state != 0 ||
            viewer.state == VIEWER_STATE_DYING) {
            port_seam_stop();
        } else {
            port_seam_seen();
        }
    }
}

void st_seam_enter(void) {
    seam.behind = 1;
    common_merge(&carry.common);
    viewer_take();
    viewer.state = VIEWER_STATE_SCRIPTED; /* (he does nothing here) */
    st_seam_fight_enter();
    if (port_seam_crossing()) {
        show(seam.door);
    }
}

/* the player comes into this game, in the middle of its tick: its things have moved, the picture is drawn next */
static void take_over(void) {
    port_seam_arrived();
    common_merge(&carry.common);
    viewer_take();
    pad_state = carry.pad;
    viewer.hud_redraw = 2;
    vis_table_a.push_x = vis_table_a.push_y = vis_table_a.push_z = 0;
    vis_table_b.push_x = vis_table_b.push_y = vis_table_b.push_z = 0;
    vis_lists.floor_push_x = vis_lists.floor_push_y = vis_lists.floor_push_z = 0;
    world_state.no_plane_test = 0;
    hands_load();
    /* the area's title, once */
    area_state.entry_fade_start = seam.entered ? -1 : cd_state.vsync_count - 120;
    seam.entered = 1;
    seam.behind = 0;
    seam.phase = SEAM_OPEN;
    seam.shown = 1;
    carry.leaf_in = area_state.area;
    vis_table_a.entries[doors[seam.door].leaf].anim_frame = carry.leaf_frame;
    vis_table_a.entries[doors[seam.door].leaf].anim_step = carry.leaf_step;
    carry.leaf_part = carry.next_part = leaf_part(&doors[seam.door], LEAF_CHANGED);
    leaf_show(&doors[seam.door]);
    st_seam_fight_crossed();
    dead_end_move(&doors[seam.door], REACH);
    show(seam.door);
    port_seam_seen();
}

/* ---- every frame --------------------------------------------------------------------------------- */

static void seam_end(void) {
    seam.phase = SEAM_NONE;
    port_seam_close();
    show(-1);
}

/* the other area's tick, with the player's things as they are now */
static void other_tick(int cross) {
    seam.making = 0; /* (that was the copy's) */
    if (cross) {
        dead_end_restore(); /* (nothing follows him) */
        area_save_snapshot(area_state.area);
        common_read(&seam.base);
        carry.common = seam.base;
    } else {
        common_read(&carry.common);
    }
    carry.viewer = viewer;
    carry.magic[0] = st_magic_in_hand(0);
    carry.magic[1] = st_magic_in_hand(1);
    viewer_through(seam.door, &carry.viewer);
    carry.pad = pad_state;
    port_seam_tick(cross);
}

void st_seam_frame(void) {
    const SeamDoor *d = &doors[seam.door];
    Creature *leaf = &vis_table_a.entries[d->leaf];
    int past, off, beside;

    if (port_seam_ahead() && !port_seam_crossing()) {
        behind_frame();
        return;
    }
    if (seam.behind) {
        take_over();
        return;
    }
    if (seam.phase != SEAM_NONE) {
        /* another door of this area opens: this one is shut */
        if (vis_table_a.object_sequence_state == 2) {
            door_restore(d);
            seam_end();
        }
    }
    if (seam.phase == SEAM_NONE) {
        int i, door;

        if (area_state.loading == 0) {
            leaf_place();
        }
        if (vis_table_a.object_sequence_state != 2) {
            seam.failed = 0;
            return;
        }
        if (seam.failed || !port_seam_available() || (door = find_door()) < 0 ||
            other_side(door) < 0) {
            return;
        }
        seam.phase = SEAM_OPENING;
        seam.door = door;
        seam.step = 0;
        seam.leaf_type = -1;
        seam.open = 0;
        seam.shown = 0;
        seam.entered = 1;
        seam.making = 1;
        carry.leaf_in = carry.leaf_from = area_state.area;
        carry.leaf_frame = carry.leaf_step = carry.next_frame = 0;
        carry.next_part = 4096;
        carry.leaf_part = 4096;
        st_seam_fight_reset();
        /* (the game turns every leaf of the area) */
        for (i = 56; i < 64; i++) {
            if (i != doors[door].leaf && vis_table_a.entries[i].spawn_chance != 255) {
                vis_table_a.entries[i].anim_step = 0;
                vis_table_a.entries[i].anim_frame = 0;
            }
        }
        port_seam_open();
        /* the game holds the player while the leaf turns, as it would then take him away: here he goes on as he was.
         * The leaf is in his way until it is open enough */
        vis_table_a.object_sequence_state = 0;
        vis_table_b.entries[doors[door].entry].kind = OBJECT_KIND_NONE;
        vis_table_b.push_x = vis_table_b.push_z = 0;
        st_seam_motion_back();
        return;
    }
    if (area_state.area != d->area || area_state.loading != 0) {
        /* another way out was taken (a warp, a load): the area's tables are new */
        seam.leaf_type = -1;
        seam.open = 0;
        seam_end();
        return;
    }
    if (vis_table_b.entries[d->entry].kind != OBJECT_KIND_NONE) {
        /* this area's tables were loaded again (a quick save's load): the door is as the area has it */
        seam.leaf_type = -1;
        seam.open = 0;
        seam_end();
        return;
    }
    if (seam.phase == SEAM_OPENING ? port_seam_result() < 0 : !port_seam_live()) {
        if (seam.phase == SEAM_OPENING) {
            /* the game's own door goes on */
            seam.phase = SEAM_NONE;
            seam.failed = 1;
            vis_table_b.entries[d->entry].kind = OBJECT_KIND_SEQUENCE;
            vis_table_a.object_sequence_state = 2;
        } else {
            door_restore(d); /* (a save state's load: the other game is gone) */
            seam_end();
        }
        return;
    }
    if (seam.phase == SEAM_OPEN) {
        st_seam_fight_frame();
    }
    leaf_stop(d);
    leaf_change(d);
    leaf_show(d);
    st_seam_measure(d, (VECTOR *)&viewer.position, &past, &off);
    /* (elsewhere in the area, its rooms may go on past the plane) */
    beside = off < -HALF_WIDTH || off > HALF_WIDTH || viewer.position.vy + 1600 - d->y > 2560 ||
        viewer.position.vy + 1600 - d->y < -2560;
    switch (seam.phase) {
    case SEAM_OPENING:
        if (port_seam_result() <= 0) {
            if (!port_seam_available() || !port_seam_opening()) { /* (or a save state made just now was loaded) */
                door_restore(d);
                seam_end();
            }
            break;
        }
        if (!seam.shown) {
            seam.shown = 1;
            show(seam.door);
        }
        if ((s16)leaf->anim_frame >= LEAF_PASS) {
            leaf_collide(d, 0);
            seam.phase = SEAM_OPEN;
        }
        st_seam_fight_reset(); /* (nothing passes yet) */
        leaf_push(d);
        other_tick(0);
        break;
    case SEAM_OPEN:
        leaf_push(d);
        if (past > 0 && !beside) {
            other_tick(1);
            break;
        }
        /* the dead end is out of the way only for a player before the doorway, and he stays in its width there */
        if (off < -HALF_DOOR || off > HALF_DOOR) {
            if (beside || past < -320 - d->wall) {
                dead_end_restore();
            } else {
                int to = off < 0 ? -HALF_DOOR : HALF_DOOR;

                viewer.position.vx += -(to - off) * d->az;
                viewer.position.vz += (to - off) * d->ax;
            }
        } else {
            dead_end_move(d, REACH);
        }
        if (past < -SHUT_DISTANCE || off < -SHUT_DISTANCE || off > SHUT_DISTANCE ||
            viewer.position.vy + 1600 - d->y > 8192 || viewer.position.vy + 1600 - d->y < -8192) {
            dead_end_restore();
            leaf->anim_frame = LEAF_OPEN;
            leaf->anim_step = -LEAF_STEP;
            leaf_sound(d);
            leaf_change(d);
            leaf_show(d);
            seam.phase = SEAM_CLOSING;
        }
        other_tick(0);
        break;
    case SEAM_CLOSING:
        if ((s16)leaf->anim_frame + leaf->anim_step <= 0) {
            door_restore(d);
            seam_end();
            break;
        }
        other_tick(0);
        break;
    }
}

/* ---- for the fight through the doorway (st_seam_fight.c) ------------------------------------------ */

const SeamDoor *st_seam_door(void) {
    return &doors[seam.door];
}

int st_seam_open(void) {
    return seam.phase == SEAM_OPEN && !seam.behind && !port_seam_ahead() && port_seam_live() && !port_seam_frozen();
}

int st_seam_behind(void) {
    return seam.behind && seam.making == 0 && port_seam_ahead();
}

void st_seam_through(VECTOR *p, int from_other) {
    point_through(from_other ? other_side(seam.door) : seam.door, p);
}

int st_seam_turn(int from_other) {
    return turn_through(from_other ? other_side(seam.door) : seam.door);
}

int st_seam_dead_end(int reach) {
    int was = seam.open ? seam.reach : 0;

    if (reach != was) {
        dead_end_restore();
        if (reach > 0) {
            dead_end_move(&doors[seam.door], reach);
        }
    }
    return was;
}

void st_seam_reset(void) {
    seam.phase = SEAM_NONE;
    seam.leaf_type = -1;
    seam.open = seam.behind = seam.making = 0;
    port_seam_loaded();
}

int st_seam_active(void) {
    return seam.phase != SEAM_NONE;
}

void st_seam_state(PortStateIo *io) {
    PORT_STATE(io, seam);
}
