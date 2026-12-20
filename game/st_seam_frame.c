/*
 * Seamless doors: the cave's doorways (docs/SEAMLESS.md, "The frames").
 *
 * Three doorways (1/3, 1/31, 4/35) have a frame of their own kind, one part of the area's model: smaller than the leaf,
 * which stands through it, with a ring of faces from it to the cave's edge, their texture pulled out of shape. One corner
 * of that edge is inside the opening every other doorway has, so next to the Shadow Tower's frame a gap is seen.
 * Here the frame is made as wide and high as all others, the corner is put on its corner, and the ring, which then just
 * fills what is left up to the cave, has the frame's texture at the frame's own scale.
 *
 * The model is changed where the area has it, after each load; with the setting off it is put back. Some of the ring's
 * faces are three-cornered then, or nothing: they are made triangles, or left out.
 */
#include <kf/lib/types.h>
#include <kf/lib/null.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/area/area.h>
#include <game/gfx/gfx.h>
#include <game/model/mesh.h>
#include <port/seam.h>
#include "st_seam.h"

#define VERTICES 60
#define CORNER 23      /* the cave's edge, (-974, -50) */
#define FRAME 40       /* from here on: the frame's, at (+-896 or 0, -128 .. -2944), 256 deep */
#define TRIANGLES 16
#define QUADS 22
#define RING 12        /* from here on: the ring's */
#define FRAME_DEPTH 256

static const struct {
    u8 area, part;
    u8 v;              /* the strip of texture lies across v, not u */
    u8 inner, outer;   /* its two edges; the disc has the cave's edge at the outer one, however near it is */
} caves[] = {
    { 1, 29, 0, 15, 0 },
    { 4, 43, 1, 240, 255 },
};
#define CAVES ((int)(sizeof caves / sizeof caves[0]))

/* the disc's, as read when they were changed (both games' have the same) */
static struct {
    int kept;
    SVECTOR v[VERTICES];
    MeshFaceFT3 triangles[TRIANGLES];
    MeshFaceFT4 quads[QUADS];
} disc[CAVES];

static int magnitude(int n) {
    return n < 0 ? -n : n;
}

static void widen(SVECTOR *v) {
    if (v->vx != 0) {
        v->vx = v->vx < 0 ? -1024 : 1024;
    }
    if (v->vy == -128) {
        v->vy = 0;
    } else if (v->vy == -2944) {
        v->vy = -3072;
    }
}

/* the ring's strip of texture at the frame's scale: the outer corners as far across it as they are from the frame */
static void ring_texture(int cave, const SVECTOR *v, const int *at, u16 *uv) {
    int c, n = 0, level, in[2];

    for (c = 0; c < 4; c++) {
        if (at[c] >= FRAME && n < 2) {
            in[n++] = at[c];
        }
    }
    if (n != 2) {
        return;
    }
    level = v[in[0]].vy == v[in[1]].vy; /* over or under the doorway, not beside it */
    for (c = 0; c < 4; c++) {
        if (at[c] < FRAME) {
            int out = level ? magnitude(v[at[c]].vy - v[in[0]].vy) : magnitude(v[at[c]].vx - v[in[0]].vx);
            int across = caves[cave].inner + (caves[cave].outer - caves[cave].inner) * out / FRAME_DEPTH;

            uv[c] = caves[cave].v ? (u16)((uv[c] & 0xff) | (across << 8)) : (u16)((uv[c] & 0xff00) | across);
        }
    }
}

static int same(const SVECTOR *a, const SVECTOR *b) {
    return a->vx == b->vx && a->vy == b->vy;
}

/* twice the size (all in one plane) */
static int size(const SVECTOR *a, const SVECTOR *b, const SVECTOR *c) {
    return (b->vx - a->vx) * (c->vy - a->vy) - (b->vy - a->vy) * (c->vx - a->vx);
}

static void change(int cave, MeshHeader *h, SVECTOR *v, u8 *faces) {
    static const u8 around[4] = { 0, 1, 3, 2 };
    MeshFaceFT3 *triangle = (MeshFaceFT3 *)faces + TRIANGLES;
    MeshFaceFT4 quads[QUADS];
    int k, c, n = 0;

    for (k = 0; k < TRIANGLES; k++) {
        disc[cave].triangles[k] = ((MeshFaceFT3 *)faces)[k];
    }
    for (k = 0; k < QUADS; k++) {
        disc[cave].quads[k] = ((MeshFaceFT4 *)triangle)[k];
    }
    for (k = 0; k < VERTICES; k++) {
        disc[cave].v[k] = v[k];
        if (k >= FRAME) {
            widen(&v[k]);
        }
    }
    disc[cave].kept = 1;
    v[CORNER].vx = -1024;
    v[CORNER].vy = 0;
    for (k = 0; k < QUADS; k++) {
        MeshFaceFT4 f = disc[cave].quads[k];
        int at[4] = { f.i0 / 8, f.i1 / 8, f.i2 / 8, f.i3 / 8 }, left[4], m = 0;
        u16 uv[4] = { (u16)f.uv0_clut, (u16)f.uv1_tpage, f.uv2, f.uv3 };

        if (k < RING) {
            quads[n++] = f;
            continue;
        }
        ring_texture(cave, v, at, uv);
        for (c = 0; c < 4; c++) {
            if (!same(&v[at[around[c]]], &v[at[around[(c + 1) & 3]]])) {
                left[m++] = around[c];
            }
        }
        if (m < 3 || (size(&v[at[left[0]]], &v[at[left[1]]], &v[at[left[2]]]) == 0 &&
                      (m == 3 || size(&v[at[left[0]]], &v[at[left[2]]], &v[at[left[3]]]) == 0))) {
            continue;
        }
        if (m == 4) {
            f.uv0_clut = (f.uv0_clut & 0xffff0000u) | uv[0];
            f.uv1_tpage = (f.uv1_tpage & 0xffff0000u) | uv[1];
            f.uv2 = uv[2];
            f.uv3 = uv[3];
            quads[n++] = f;
            continue;
        }
        triangle->uv0_clut = (f.uv0_clut & 0xffff0000u) | uv[left[0]];
        triangle->uv1_tpage = (f.uv1_tpage & 0xffff0000u) | uv[left[1]];
        triangle->uv2 = uv[left[2]];
        triangle->depth_bias = f.depth_bias;
        triangle->code = f.code;
        triangle->normal = f.normal;
        triangle->i0 = (u16)(at[left[0]] * 8);
        triangle->i1 = (u16)(at[left[1]] * 8);
        triangle->i2 = (u16)(at[left[2]] * 8);
        triangle++;
    }
    h->n_ft3 = (u16)(triangle - (MeshFaceFT3 *)faces);
    h->n_ft4 = (u16)n;
    for (k = 0; k < n; k++) {
        ((MeshFaceFT4 *)triangle)[k] = quads[k];
    }
}

static void restore(int cave, MeshHeader *h, SVECTOR *v, u8 *faces) {
    int k;

    for (k = 0; k < VERTICES; k++) {
        v[k] = disc[cave].v[k];
    }
    for (k = 0; k < TRIANGLES; k++) {
        ((MeshFaceFT3 *)faces)[k] = disc[cave].triangles[k];
    }
    for (k = 0; k < QUADS; k++) {
        ((MeshFaceFT4 *)((MeshFaceFT3 *)faces + TRIANGLES))[k] = disc[cave].quads[k];
    }
    h->n_ft3 = TRIANGLES;
    h->n_ft4 = QUADS;
}

void st_seam_cave_frames(void) {
    u8 *model = world_state.area_geometry[0];
    int i;

    for (i = 0; i < CAVES; i++) {
        if (caves[i].area == area_state.area && model != NULL) {
            MeshHeader *h = MODEL_PARTS(model) + caves[i].part;
            SVECTOR *v = (SVECTOR *)(model + MODEL_HEADER_SIZE + h->vertices);
            u8 *faces = model + MODEL_HEADER_SIZE + h->faces;

            if (h->n_vertices != VERTICES) {
                return;
            }
            if (port_seam_available()) {
                if (h->n_ft3 == TRIANGLES && h->n_ft4 == QUADS && v[FRAME].vx == 896 && v[CORNER].vx == -974) {
                    change(i, h, v, faces);
                }
            } else if (disc[i].kept && v[FRAME].vx == 1024 && v[CORNER].vx == -1024) {
                restore(i, h, v, faces);
            }
        }
    }
}
