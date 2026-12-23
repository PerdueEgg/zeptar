/*
 * Geometry fixes (docs/GEOMETRY_FIXES.md): faces the game's models lack, vertices put where they belong and textures laid
 * on as they should be, in what the renderer is given of a part (st_render_world.c, st_render_model.c). The models
 * themselves are left alone. Where a fix moves what one walks on, the collision of that block is moved with it: the block
 * is given a copy of its collision part, with the vertices moved, in a part slot the area leaves empty
 * (st_render_fix_floors).
 */
#ifndef ST_RENDER_FIX_H
#define ST_RENDER_FIX_H

#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/model/mesh.h>
#include <port/render_record.h>

typedef struct {
    u8 corner[4]; /* the part's own vertices, in the FT4's order (0 1 / 2 3) */
    u8 uv[4][2];
    s16 normal[3];
} StFixFace;

typedef struct {
    u8 vertex;
    s16 at[3]; /* where it is drawn, in the part's space */
} StFixMove;

typedef struct {
    u8 kind;         /* 3: an FT3, 4: an FT4 */
    u8 face;         /* the part's own, counted among those of its kind */
    u8 uv[4][2];     /* its corners' texture coordinates, in its own order (an FT3's first three) */
} StFixUv;

typedef struct {
    s16 area, type;  /* a part of this area's level, or of this type of object; the other is -1 */
    u8 part;
    u8 n_vertices;   /* (the part is the one meant) */
    u8 like;         /* the new faces are of this FT4's make: texture page, palette, depth */
    u8 n_faces;
    const StFixFace *faces;
    u8 n_moves;      /* (the level's parts only) */
    const StFixMove *moves;
    u8 n_uvs;
    const StFixUv *uvs;
    s16 block;       /* the level's block whose copy of the part alone is meant (-1: every copy) */
    u8 floor_vertices; /* (with `block` only) the block's collision part, which has so many vertices: */
    u8 n_floor;        /* those moved */
    const StFixMove *floor;
} StFix;

/* at most this many fixes for one block's copy of a part: the renderer keeps a mesh for each besides the parts' */
#define ST_RENDER_FIX_BLOCKS 16

/* what is added to the part, or NULL */
const StFix *st_render_fix_world(int part, const MeshHeader *h);
const StFix *st_render_fix_object(int type, int part, const MeshHeader *h);
/* the fix (0 .. ST_RENDER_FIX_BLOCKS - 1) for this block of the level (whose model is `model`), or -1; that fix */
int st_render_fix_block(int block, const u8 *model);
const StFix *st_render_fix_block_fix(int which);
/* a level part as the renderer takes it: a block's own collision slot gives its fix's part */
int st_render_fix_part(int part);
/* once a frame, in play (game/st_overlay.c): the blocks whose floors a fix moves given their own collision, with Geometry
 * Fixes on; given back their part's, with it off (or in another area: nothing) */
void st_render_fix_floors(void);

/* the sizes with the fix (or without: NULL) of a part's normals and faces, which have `nb` and `fb` bytes */
r_u32 st_render_fix_normal_bytes(const StFix *fix, r_u32 nb);
r_u32 st_render_fix_face_bytes(const StFix *fix, r_u32 fb);
/* the part's `n` vertices copied, those the fix moves put where it says */
void st_render_fix_vertices(const StFix *fix, SVECTOR *to, const SVECTOR *from, int n);
/* both copied, with the new ones: the normals after the others, the faces after the FT4s */
void st_render_fix_copy(const StFix *fix, const MeshHeader *h, u8 *to_normals, const u8 *normals, r_u32 nb, u8 *to_faces,
    const u8 *faces);

#endif
