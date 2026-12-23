/*
 * The Shadow Tower's shaft in sight (docs/SEAMLESS.md, "The shaft"). The tower's three areas (0, 40, 41) are one shaft in
 * three pieces, walled by the same ring of blocks at every height, and nothing in the game joins them. With seamless
 * doors on each is drawn with the other two over and under it, as far as the fog lets see. Scenery alone: a fall is the
 * game's own, deadly before it gets to the next one.
 */
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/core/data.h>
#include <game/area/area.h>
#include <game/area/area_ids.h>
#include <game/player/player.h>
#include <game/world/vis.h>
#include <port/automap.h>
#include <port/seam.h>
#include "st_seam.h"

#define HALF_SHAFT (3 * 4096)
#define RING 14000        /* the wall's blocks are this near to the middle */

int st_shaft_inside(void) {
    s32 x, z;

    if (area_state.area != AREA_SHADOW_TOWER_START && area_state.area != AREA_SHADOW_TOWER_FIRE_WATER &&
        area_state.area != AREA_SHADOW_TOWER_VOID_GATE) {
        return 0;
    }
    x = viewer.position.vx - 64 * 4096;
    z = viewer.position.vz - (area_state.area == AREA_SHADOW_TOWER_START ? 63 : 64) * 4096;
    return x > -HALF_SHAFT && x < HALF_SHAFT && z > -HALF_SHAFT && z < HALF_SHAFT && port_seam_available();
}

/* What is drawn: each block of the game's lists those seen from it, and the tower's lists are made for a player on its
 * walkways: from the air whole stairs and pieces of the wall are missing until he is right over them. The shaft's
 * blocks around the eye, as far as anything is seen, are added to the list (`ids`, of `n`, room for `room`); what is
 * out of the picture or too far is taken off it after this, as ever. They do not all fit: those behind him are left out.
 * `most`: how far. The new `n` */
#define BEHIND 6000 /* a block reaches this far from its middle, and he turns */

static int past_end(const MapBlock *b);

int st_shaft_visible(u16 *ids, int n, int room, int most) {
    u32 listed[512 / 32] = { 0 };
    int i, reach, ahead[3], cz = (area_state.area == AREA_SHADOW_TOWER_START ? 63 : 64) * 4096;

    if (!st_shaft_inside() || n > room) {
        return n;
    }
    if (st_seam_behind()) { /* (its eye is at the doorway, and the picture's may look any way) */
        ahead[0] = ahead[1] = ahead[2] = 0;
    } else {
        int level = rcos(viewer.rotation.vx);

        ahead[0] = -rsin(viewer.rotation.vy) * level / 4096;
        ahead[1] = rsin(viewer.rotation.vx);
        ahead[2] = rcos(viewer.rotation.vy) * level / 4096;
    }
    for (i = 0; i < n; i++) {
        listed[ids[i] / 32] |= 1u << (ids[i] % 32);
    }
    for (reach = 4 * 4096; reach <= most; reach += 4096) { /* (the nearest first: the room is enough as it is) */
        for (i = 0; i < 512; i++) {
            const MapBlock *b = &vis_records[i];
            int x = b->cell_x * 4096, y = b->cell_y * 4096 + (b->y_offset - 128) * 128, z = b->cell_z * 4096;

            if (b->cell_x == 255 || past_end(b) || (listed[i / 32] >> (i % 32) & 1) != 0 || x < 64 * 4096 - RING || x > 64 * 4096 + RING ||
                z < cz - RING || z > cz + RING || y - viewer.position.vy > reach || viewer.position.vy - y > reach ||
                (room < 512 && (x - viewer.position.vx) / 16 * ahead[0] + (y - viewer.position.vy) / 16 * ahead[1] +
                        (z - viewer.position.vz) / 16 * ahead[2] < -BEHIND / 16 * 4096)) {
                continue;
            }
            if (n >= room) {
                return n;
            }
            listed[i / 32] |= 1u << (i % 32);
            ids[n++] = (u16)i;
        }
    }
    return n;
}

int st_shaft_sight(void) {
    const StLight *light = world_state.light;

    /* (the fog goes by the depth in the picture: in its corners one sees further) */
    return light == NULL ? 0 : port_seam_sight(light->depth_cue_near, light->depth_cue_far) * 8 / 5;
}

/* ---- the sections over and under this one --------------------------------------------------------- */

/* The next section's walkways are four blocks under this one's lowest, the least a fall kills from (3.6) in whole blocks:
 * the wall's ring comes out even. So it is in sight from here. Nothing moves in the sections and the three share their
 * textures, so their blocks are drawn with this area's, read off the disc.
 * Its doors are that area's game's: two blocks deep in the wall, none is seen from this far above or below */
#define WORLD_MAX (22 * 2048)

static struct {
    unsigned char blocks[512 * 12], model[WORLD_MAX];
} worlds[3];
static int worlds_read; /* 1: there; -1: not to be had */

static const struct {
    int area, y, z;  /* its place on the first one's map, in blocks */
    int top, bottom; /* where its wall gives way to the next ones' */
} sections[3] = {
    { AREA_SHADOW_TOWER_START, 0, 0, 0, 75 },
    { AREA_SHADOW_TOWER_FIRE_WATER, 12, -1, 63, 71 },
    { AREA_SHADOW_TOWER_VOID_GATE, 20, -1, 63, 128 },
};

static int section_here(void) {
    int i;

    for (i = 0; i < 3; i++) {
        if (sections[i].area == area_state.area) {
            return i;
        }
    }
    return -1;
}

/* The wall of this section goes on past there, where the next section has doors in it */
static int past_end(const MapBlock *b) {
    int here = section_here(), y = b->cell_y * 4096 + (b->y_offset - 128) * 128;

    return here >= 0 && worlds_read == 1 && (y <= sections[here].top * 4096 || y > sections[here].bottom * 4096);
}

int st_shaft_trim(u16 *ids, int n) {
    int i, k = 0;

    if (section_here() < 0 || !port_seam_available()) {
        return n;
    }
    for (i = 0; i < n; i++) {
        if (!past_end(&vis_records[ids[i]])) {
            ids[k++] = ids[i];
        }
    }
    return k;
}

int st_shaft_sections(ShaftSection *out) {
    int i, here = section_here(), n = 0;

    if (here < 0 || worlds_read < 0 || area_state.loading != 0 || !port_seam_available() || !st_fdat_ready()) {
        return 0;
    }
    if (worlds_read == 0) {
        static unsigned char member[32 * 2048]; /* (the blocks, then their masks) */
        int k;

        for (i = 0; i < 3; i++) {
            if (st_fdat_read_member(sections[i].area * 10 + 1, member, sizeof member) < 512 * 12 ||
                st_fdat_read_member(sections[i].area * 10 + 4, worlds[i].model, sizeof worlds[i].model) <= 0) {
                worlds_read = -1;
                return 0;
            }
            for (k = 0; k < 512 * 12; k++) {
                worlds[i].blocks[k] = member[k];
            }
        }
        worlds_read = 1;
    }
    for (i = 0; i < 3; i++) {
        if (i != here) {
            out[n].index = i + 1;
            out[n].blocks = (const MapBlock *)worlds[i].blocks;
            out[n].model = worlds[i].model;
            out[n].at[0] = 0;
            out[n].at[1] = (sections[i].y - sections[here].y) * 4096;
            out[n].at[2] = (sections[i].z - sections[here].z) * 4096;
            out[n].top = sections[i].top * 4096;
            out[n].bottom = sections[i].bottom * 4096;
            n++;
        }
    }
    return n;
}
