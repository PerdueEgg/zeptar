/*
 * Geometry fixes: see st_render_fix.h. To add faces: the part's own vertices as corners, each face seen from the side from
 * which its corners 0, 1, 3, 2 go round clockwise.
 */
#include <kf/lib/null.h>
#include <game/core/data.h>
#include <game/area/area.h>
#include <game/world/vis.h>
#include <port/seam.h>
#include "st_render_fix.h"
#include "st_render_mesh.h"

#define DOWN { 0, 4096, 0 }
#define COUNT(a) ((u8)(sizeof(a) / sizeof((a)[0])))

/* The graves that open in the Solitary Region (objects 12 and 19): no part has an underside. Under 12 is the way down, and
 * one can come to it from below. The two halves of the lid have the stone of their upper side there, the headstone its */
static const StFixFace lid_right[] = {
    { { 2, 3, 25, 26 }, { { 126, 158 }, { 96, 158 }, { 126, 135 }, { 96, 135 } }, DOWN },
    { { 25, 26, 22, 20 }, { { 126, 135 }, { 96, 135 }, { 126, 112 }, { 96, 112 } }, DOWN },
};
static const StFixFace lid_left[] = {
    { { 0, 4, 3, 7 }, { { 96, 158 }, { 126, 158 }, { 96, 135 }, { 126, 135 } }, DOWN },
    { { 3, 7, 8, 10 }, { { 96, 135 }, { 126, 135 }, { 96, 112 }, { 126, 112 } }, DOWN },
};
static const StFixFace headstone[] = {
    { { 22, 0, 23, 4 }, { { 96, 111 }, { 126, 111 }, { 96, 96 }, { 126, 96 } }, DOWN },
    { { 0, 2, 4, 6 }, { { 126, 111 }, { 96, 111 }, { 126, 96 }, { 96, 96 } }, DOWN },
};

/* The altar of the Solitary Region, in two halves: its top stands out 64 over the box all round, with no underside there.
 * It has the box's upper edge, as wide as that, carried on. And the
 * panel sunk 64 into its front, whose upper edge is open: the same strip again (the lower one's is bright, and
 * looks like a gap still) */
static const StFixFace altar_a[] = {
    { { 9, 18, 4, 7 }, { { 46, 94 }, { 46, 64 }, { 40, 94 }, { 40, 64 } }, DOWN },
    { { 5, 6, 11, 15 }, { { 40, 94 }, { 40, 64 }, { 46, 94 }, { 46, 64 } }, DOWN },
    { { 9, 4, 11, 5 }, { { 46, 64 }, { 40, 64 }, { 46, 94 }, { 40, 94 } }, DOWN },
    { { 24, 20, 26, 21 }, { { 46, 94 }, { 46, 64 }, { 40, 94 }, { 40, 64 } }, DOWN },
};
static const StFixFace altar_b[] = {
    { { 5, 1, 26, 24 }, { { 46, 64 }, { 46, 95 }, { 40, 64 }, { 40, 95 } }, DOWN },
    { { 33, 32, 34, 0 }, { { 40, 64 }, { 40, 95 }, { 46, 64 }, { 46, 95 } }, DOWN },
    { { 24, 1, 32, 0 }, { { 40, 64 }, { 46, 64 }, { 40, 95 }, { 46, 95 } }, DOWN },
    { { 27, 25, 30, 28 }, { { 46, 64 }, { 46, 95 }, { 40, 64 }, { 40, 95 } }, DOWN },
};

/* The Sunken River Area's two stairs (parts 50 and 53, the same model; 50 twice): the ceiling over them has a ridge 412
 * over its sides, as the halls above and below. Three of its corners on the ridge lie some 200 further down the slope than
 * the sides' (z 194, 1218, 2246, not 0, 1024, 2048), and one at the side 19 out: at the foot of the stairs the ridge ends
 * past the hall's, and one sees through between. Put on the grid, as the halls' are */
static const StFixMove stair_ceiling[] = {
    { 28, { 0, -3484, 1024 } },
    { 29, { 0, -2460, 2048 } },
    { 31, { -1024, -4096, 0 } },
    { 32, { 0, -4508, 0 } },
};

/* The stairs' skirting (parts 8 and 9 here, 21 down the other stairs): on its left, the triangle beside each step has its
 * texture corners in another order than the right's, so the texture is stretched across it. The right's, mirrored */
static const StFixUv stair_sides_8[] = {
    { 3, 1, { { 31, 29 }, { 0, 29 }, { 0, 39 }, { 0, 0 } } },
    { 3, 3, { { 31, 28 }, { 31, 37 }, { 63, 28 }, { 0, 0 } } },
    { 3, 5, { { 0, 28 }, { 0, 38 }, { 31, 28 }, { 0, 0 } } },
    { 3, 7, { { 31, 29 }, { 31, 39 }, { 63, 29 }, { 0, 0 } } },
};
static const StFixUv stair_sides_9[] = {
    { 3, 1, { { 0, 28 }, { 0, 37 }, { 31, 28 }, { 0, 0 } } },
    { 3, 3, { { 32, 27 }, { 32, 37 }, { 63, 27 }, { 0, 0 } } },
    { 3, 5, { { 0, 27 }, { 0, 37 }, { 32, 27 }, { 0, 0 } } },
    { 3, 7, { { 31, 28 }, { 31, 37 }, { 63, 28 }, { 0, 0 } } },
};
static const StFixUv stair_sides_21[] = {
    { 3, 3, { { 64, 165 }, { 95, 175 }, { 95, 165 }, { 0, 0 } } },
};

/* The False Eye Area's stairs down (blocks 36 and 37, part 8 twice, then 38, part 9): twelve step fronts each a sixteenth
 * of a block (256) high, between floors only eleven of them apart (263168 and 265984). The pictures have the top step level
 * with the room above, its front standing up out of the floor; the collision has the two upper pieces a step lower than
 * drawn, so that one sank into each step there, and where they meet the lower piece two steps are one. Evened out: twelve
 * steps of 2816 / 12 (234.67), in the picture and in the collision, the front at the top a step down from the room. The
 * handrail and the skirting under it run down with them, from the rooms' own at the top and at the foot (where the lower
 * piece had it level for a step) */
static const StFixMove stairs_36[] = {
    { 11, { 1024, 469, 0 } }, { 12, { 896, 469, 0 } }, { 13, { 1024, 725, 0 } },
    { 14, { 896, 725, 0 } }, { 15, { 1024, 1259, 2048 } }, { 16, { 1024, 1493, 1024 } },
    { 17, { -896, 469, 0 } }, { 18, { -1024, 469, 0 } }, { 19, { -1024, 725, 0 } },
    { 20, { -896, 725, 0 } }, { 21, { -1024, 1493, 1024 } }, { 22, { -1024, 1259, 2048 } },
    { 26, { 1024, 1728, 0 } }, { 27, { -1024, 1728, 0 } }, { 28, { 1024, 939, -2048 } },
    { 29, { 896, 939, -2048 } }, { 30, { 1024, 1195, -2048 } }, { 31, { 896, 1195, -2048 } },
    { 32, { 1024, 1963, -1024 } }, { 33, { -896, 939, -2048 } }, { 34, { -1024, 939, -2048 } },
    { 35, { -1024, 1195, -2048 } }, { 36, { -896, 1195, -2048 } }, { 37, { -1024, 1963, -1024 } },
    { 41, { 0, 1728, 0 } }, { 42, { 0, 1259, 2048 } }, { 43, { 1024, 1493, 0 } },
    { 44, { 0, 1493, 1024 } }, { 45, { 0, 1493, 0 } }, { 46, { -1024, 1493, 0 } },
    { 47, { 1024, 1963, -2048 } }, { 48, { 1024, 1024, 2048 } }, { 49, { 0, 1963, -1024 } },
    { 50, { 0, 1024, 2048 } }, { 51, { 0, 1963, -2048 } }, { 52, { -1024, 1024, 2048 } },
    { 53, { -1024, 1963, -2048 } }, { 54, { 1024, 1259, 1024 } }, { 55, { 0, 1259, 1024 } },
    { 56, { -1024, 1259, 1024 } }, { 57, { 1024, 1728, -1024 } }, { 58, { 0, 1728, -1024 } },
    { 59, { -1024, 1728, -1024 } },
};
static const StFixMove stairs_37[] = {
    { 0, { 1024, -85, 2048 } }, { 1, { 896, -85, 2048 } }, { 2, { 1024, 171, 2048 } },
    { 3, { 896, 171, 2048 } }, { 4, { -1024, -85, 2048 } }, { 5, { -896, -85, 2048 } },
    { 6, { -1024, 171, 2048 } }, { 7, { -896, 171, 2048 } }, { 11, { 1024, 384, 0 } },
    { 12, { 896, 384, 0 } }, { 13, { 1024, 640, 0 } }, { 14, { 896, 640, 0 } },
    { 15, { 1024, 1173, 2048 } }, { 16, { 1024, 1408, 1024 } }, { 17, { -896, 384, 0 } },
    { 18, { -1024, 384, 0 } }, { 19, { -1024, 640, 0 } }, { 20, { -896, 640, 0 } },
    { 21, { -1024, 1408, 1024 } }, { 22, { -1024, 1173, 2048 } }, { 26, { 1024, 1643, 0 } },
    { 27, { -1024, 1643, 0 } }, { 28, { 1024, 853, -2048 } }, { 29, { 896, 853, -2048 } },
    { 30, { 1024, 1109, -2048 } }, { 31, { 896, 1109, -2048 } }, { 32, { 1024, 1877, -1024 } },
    { 33, { -896, 853, -2048 } }, { 34, { -1024, 853, -2048 } }, { 35, { -1024, 1109, -2048 } },
    { 36, { -896, 1109, -2048 } }, { 37, { -1024, 1877, -1024 } }, { 41, { 0, 1643, 0 } },
    { 42, { 0, 1173, 2048 } }, { 43, { 1024, 1408, 0 } }, { 44, { 0, 1408, 1024 } },
    { 45, { 0, 1408, 0 } }, { 46, { -1024, 1408, 0 } }, { 47, { 1024, 1877, -2048 } },
    { 48, { 1024, 939, 2048 } }, { 49, { 0, 1877, -1024 } }, { 50, { 0, 939, 2048 } },
    { 51, { 0, 1877, -2048 } }, { 52, { -1024, 939, 2048 } }, { 53, { -1024, 1877, -2048 } },
    { 54, { 1024, 1173, 1024 } }, { 55, { 0, 1173, 1024 } }, { 56, { -1024, 1173, 1024 } },
    { 57, { 1024, 1643, -1024 } }, { 58, { 0, 1643, -1024 } }, { 59, { -1024, 1643, -1024 } },
};
static const StFixMove stairs_38[] = {
    { 0, { 1024, -171, 2048 } }, { 1, { 1024, 64, 1024 } }, { 2, { 896, 64, 1024 } },
    { 3, { 896, -171, 2048 } }, { 4, { 1024, 320, 1024 } }, { 5, { 1024, 85, 2048 } },
    { 6, { 896, 85, 2048 } }, { 7, { 896, 320, 1024 } }, { 8, { -1024, -171, 2048 } },
    { 9, { -896, -171, 2048 } }, { 10, { -896, 64, 1024 } }, { 11, { -1024, 64, 1024 } },
    { 12, { -1024, 320, 1024 } }, { 13, { -896, 320, 1024 } }, { 14, { -896, 85, 2048 } },
    { 15, { -1024, 85, 2048 } }, { 26, { 1024, 299, 0 } }, { 27, { 896, 299, 0 } },
    { 28, { 1024, 555, 0 } }, { 29, { 896, 555, 0 } }, { 30, { 1024, 1323, 1024 } },
    { 31, { -896, 299, 0 } }, { 32, { -1024, 299, 0 } }, { 33, { -1024, 555, 0 } },
    { 34, { -896, 555, 0 } }, { 35, { -1024, 1323, 1024 } }, { 41, { 1024, 533, -1024 } },
    { 42, { 896, 533, -1024 } }, { 43, { 1024, 789, -1024 } }, { 44, { 896, 789, -1024 } },
    { 45, { 1024, 1557, 0 } }, { 46, { -896, 533, -1024 } }, { 47, { -1024, 533, -1024 } },
    { 48, { -1024, 789, -1024 } }, { 49, { -896, 789, -1024 } }, { 50, { -1024, 1557, 0 } },
    { 71, { 0, 1557, 0 } }, { 72, { 1024, 1323, 0 } }, { 73, { 0, 1323, 1024 } },
    { 74, { 0, 1323, 0 } }, { 75, { -1024, 1323, 0 } }, { 80, { 1024, 1088, 2048 } },
    { 81, { 1024, 1088, 1024 } }, { 82, { 0, 1088, 2048 } }, { 83, { 0, 1088, 1024 } },
    { 84, { -1024, 1088, 1024 } }, { 85, { -1024, 1088, 2048 } }, { 86, { 1024, 1557, -1024 } },
    { 87, { 0, 1557, -1024 } }, { 88, { -1024, 1557, -1024 } }, { 89, { 1024, 853, 2048 } },
    { 90, { -1024, 853, 2048 } }, { 91, { 0, 853, 2048 } },
};
/* (their collision: the floors and the step fronts) */
static const StFixMove stairs_36_floor[] = {
    { 13, { 768, 1259, 2048 } }, { 14, { 768, 1493, 1024 } }, { 15, { -768, 1493, 1024 } },
    { 16, { -768, 1259, 2048 } }, { 17, { 768, 1728, 0 } }, { 18, { -768, 1728, 0 } },
    { 23, { 768, 1963, -1024 } }, { 28, { -768, 1963, -1024 } }, { 33, { 768, 1493, 0 } },
    { 34, { -768, 1493, 0 } }, { 35, { 768, 1963, -2048 } }, { 38, { -768, 1963, -2048 } },
    { 40, { 768, 1259, 1024 } }, { 41, { -768, 1259, 1024 } }, { 42, { 768, 1728, -1024 } },
    { 43, { -768, 1728, -1024 } },
};
static const StFixMove stairs_37_floor[] = {
    { 12, { 768, 939, 2048 } }, { 13, { 768, 1173, 2048 } }, { 14, { 768, 1408, 1024 } },
    { 15, { -768, 1408, 1024 } }, { 16, { -768, 1173, 2048 } }, { 17, { 768, 1643, 0 } },
    { 18, { -768, 1643, 0 } }, { 23, { 768, 1877, -1024 } }, { 28, { -768, 1877, -1024 } },
    { 33, { 768, 1408, 0 } }, { 34, { -768, 1408, 0 } }, { 35, { 768, 1877, -2048 } },
    { 37, { -768, 939, 2048 } }, { 38, { -768, 1877, -2048 } }, { 40, { 768, 1173, 1024 } },
    { 41, { -768, 1173, 1024 } }, { 42, { 768, 1643, -1024 } }, { 43, { -768, 1643, -1024 } },
};
static const StFixMove stairs_38_floor[] = {
    { 12, { 768, 1323, 1024 } }, { 13, { -768, 1323, 1024 } }, { 18, { 768, 1557, 0 } },
    { 23, { -768, 1557, 0 } }, { 42, { 768, 1323, 0 } }, { 43, { -768, 1323, 0 } },
    { 46, { 768, 1088, 2048 } }, { 47, { 768, 1088, 1024 } }, { 48, { -768, 1088, 1024 } },
    { 49, { -768, 1088, 2048 } }, { 50, { 768, 1557, -1024 } }, { 51, { -768, 1557, -1024 } },
};

/* The other stairs down (block 134, part 21, from the hall of block 136): drawn in even steps, but the collision has
 * every step of part 21 a step lower than drawn and its step edges 256 further on, with a step down in the hall where none
 * is drawn (part 22, block 136). So one sank into the steps, and where part 21 meets part 9 (block 133) two steps were
 * one. The collision put where the steps are drawn */
static const StFixMove stairs_134_floor[] = {
    { 1, { 768, 512, 768 } }, { 2, { 640, 512, 768 } }, { 5, { 640, 768, 768 } },
    { 15, { 1024, 1280, 1024 } }, { 16, { 768, 1024, 2048 } }, { 17, { -768, 1280, 1024 } },
    { 18, { -768, 1024, 2048 } }, { 19, { -768, 1280, 2048 } }, { 20, { 768, 512, 640 } },
    { 21, { 768, 768, 640 } }, { 22, { 1024, 512, -640 } }, { 23, { -640, 512, -640 } },
    { 24, { -768, 512, -768 } }, { 25, { 1024, 512, -768 } }, { 26, { 1024, 768, -640 } },
    { 27, { -640, 768, -640 } }, { 33, { 2048, 768, 768 } }, { 34, { 2048, 768, 640 } },
    { 35, { 2048, 1024, 640 } }, { 36, { 1024, 1536, 768 } }, { 37, { 2048, 768, -640 } },
    { 38, { 2048, 768, -768 } }, { 39, { 2048, 1024, -640 } }, { 40, { 1024, 1536, -768 } },
    { 46, { 768, 768, 2048 } }, { 47, { 2048, 1536, 768 } }, { 48, { 2048, 1536, -768 } },
    { 49, { -768, 768, 2048 } }, { 50, { 768, 1024, 1024 } }, { 51, { -768, 1024, 1024 } },
    { 52, { 1024, 1280, -768 } }, { 53, { -768, 1536, -768 } }, { 54, { -768, 1280, -768 } },
    { 55, { 1024, 512, -640 } }, { 56, { 1024, 768, -640 } }, { 57, { 640, 512, 640 } },
    { 58, { 640, 768, 640 } }, { 59, { -768, 512, 1024 } }, { 61, { -640, 512, 1024 } },
    { 62, { -640, 768, 1024 } },
};
static const StFixMove stairs_136_floor[] = {
    { 30, { 768, 1024, -2048 } }, { 44, { 768, 1024, -1536 } }, { 48, { -768, 1024, -2048 } },
    { 49, { -768, 1024, -1536 } },
};
static const StFixMove stairs_136_shut_floor[] = {
    { 22, { 768, 1024, -2048 } }, { 33, { 768, 1024, -1536 } }, { 37, { -768, 1024, -2048 } },
    { 38, { -768, 1024, -1536 } },
};

/* The Lingering Curse Layer's railings (parts 10, 11, 42, 53): the bars are a texture 64 wide over 2048. Some sides
 * take only 63 of its columns (u 0..62), so their bars sit a pixel off those on the other side and the next panel's; and
 * parts 11 and 42, and part 53 on one side, stop short of the texture's bottom rows, its rail along the walkway's edge
 * (v 61 for 63 or 62, as the panels beside them). Laid on as the others */
static const StFixUv railing_10[] = {
    { 4, 0, { { 0, 63 }, { 0, 32 }, { 63, 63 }, { 63, 32 } } },
    { 4, 1, { { 63, 32 }, { 63, 63 }, { 0, 32 }, { 0, 63 } } },
};
static const StFixUv railing_11[] = {
    { 4, 21, { { 0, 32 }, { 0, 63 }, { 63, 32 }, { 63, 63 } } },
    { 4, 31, { { 0, 63 }, { 63, 63 }, { 0, 32 }, { 63, 32 } } },
    { 4, 40, { { 0, 32 }, { 63, 32 }, { 0, 63 }, { 63, 63 } } },
    { 4, 41, { { 0, 63 }, { 0, 32 }, { 63, 63 }, { 63, 32 } } },
};
static const StFixUv railing_53[] = {
    { 4, 0, { { 0, 32 }, { 63, 32 }, { 0, 62 }, { 63, 62 } } },
};

static const StFix fixes[] = {
    { -1, 28, 1, 27, 8, COUNT(lid_right), lid_right, 0, NULL, 0, NULL, -1 },
    { -1, 28, 2, 27, 0, COUNT(lid_left), lid_left, 0, NULL, 0, NULL, -1 },
    { -1, 28, 3, 24, 3, COUNT(headstone), headstone, 0, NULL, 0, NULL, -1 },
    { 4, -1, 15, 52, 2, COUNT(altar_a), altar_a, 0, NULL, 0, NULL, -1 },
    { 4, -1, 16, 52, 2, COUNT(altar_b), altar_b, 0, NULL, 0, NULL, -1 },
    { 21, -1, 50, 76, 0, 0, NULL, COUNT(stair_ceiling), stair_ceiling, 0, NULL, -1 },
    { 21, -1, 53, 76, 0, 0, NULL, COUNT(stair_ceiling), stair_ceiling, 0, NULL, -1 },
    { 2, -1, 8, 66, 0, 0, NULL, 0, NULL, COUNT(stair_sides_8), stair_sides_8, -1 },
    { 2, -1, 9, 92, 0, 0, NULL, 0, NULL, COUNT(stair_sides_9), stair_sides_9, -1 },
    { 2, -1, 21, 95, 0, 0, NULL, 0, NULL, COUNT(stair_sides_21), stair_sides_21, -1 },
    { 14, -1, 10, 49, 0, 0, NULL, 0, NULL, COUNT(railing_10), railing_10, -1 },
    { 14, -1, 11, 62, 0, 0, NULL, 0, NULL, COUNT(railing_11), railing_11, -1 },
    { 14, -1, 42, 62, 0, 0, NULL, 0, NULL, COUNT(railing_11), railing_11, -1 }, /* (part 11's make) */
    { 14, -1, 53, 58, 0, 0, NULL, 0, NULL, COUNT(railing_53), railing_53, -1 },
};

/* fixes for one block's copy of a part (StFix.block), in place of any for every copy */
static const StFix block_fixes[] = {
    { 2, -1, 8, 66, 0, 0, NULL, COUNT(stairs_36), stairs_36, COUNT(stair_sides_8), stair_sides_8, 36, 44,
        COUNT(stairs_36_floor), stairs_36_floor },
    { 2, -1, 8, 66, 0, 0, NULL, COUNT(stairs_37), stairs_37, COUNT(stair_sides_8), stair_sides_8, 37, 44,
        COUNT(stairs_37_floor), stairs_37_floor },
    { 2, -1, 9, 92, 0, 0, NULL, COUNT(stairs_38), stairs_38, COUNT(stair_sides_9), stair_sides_9, 38, 52,
        COUNT(stairs_38_floor), stairs_38_floor },
    { 2, -1, 21, 95, 0, 0, NULL, 0, NULL, COUNT(stair_sides_21), stair_sides_21, 134, 65,
        COUNT(stairs_134_floor), stairs_134_floor },
    /* (block 136 is one of a door's: the game swaps its part, 22 open and 27 shut, with block 149's) */
    { 2, -1, 22, 81, 0, 0, NULL, 0, NULL, 0, NULL, 136, 65, COUNT(stairs_136_floor), stairs_136_floor },
    { 2, -1, 27, 81, 0, 0, NULL, 0, NULL, 0, NULL, 136, 60, COUNT(stairs_136_shut_floor), stairs_136_shut_floor },
};

typedef char block_fixes_fit[(int)(sizeof block_fixes / sizeof block_fixes[0]) <= ST_RENDER_FIX_BLOCKS ? 1 : -1];

static const StFix *find(int area, int type, int part, const MeshHeader *h) {
    int i;

    for (i = 0; i < (int)(sizeof fixes / sizeof fixes[0]); i++) {
        const StFix *f = &fixes[i];

        if (f->part == part && f->area == area && f->type == type) {
            return f->n_vertices == h->n_vertices && f->like < h->n_ft4 && port_geometry_fixes() ? f : NULL;
        }
    }
    return NULL;
}

const StFix *st_render_fix_world(int part, const MeshHeader *h) {
    return find(area_state.area, -1, part, h);
}

const StFix *st_render_fix_object(int type, int part, const MeshHeader *h) {
    return find(-1, type, part, h);
}

#define FLOOR_SLOT(i) (255 - (i)) /* (below: the blocks' own collision) */

int st_render_fix_block(int block, const u8 *model) {
    int i;

    for (i = 0; i < (int)(sizeof block_fixes / sizeof block_fixes[0]); i++) {
        const StFix *f = &block_fixes[i];

        if (f->block == block && f->area == area_state.area &&
            (vis_records[block].part == f->part || (f->n_floor > 0 && vis_records[block].part == FLOOR_SLOT(i)))) {
            return f->n_vertices == MODEL_PARTS(model)[f->part].n_vertices && port_geometry_fixes() ? i : -1;
        }
    }
    return -1;
}

const StFix *st_render_fix_block_fix(int which) {
    return &block_fixes[which];
}

int st_render_fix_part(int part) {
    int i;

    for (i = 0; i < (int)(sizeof block_fixes / sizeof block_fixes[0]); i++) {
        if (part == FLOOR_SLOT(i) && block_fixes[i].n_floor > 0 && block_fixes[i].area == area_state.area) {
            return block_fixes[i].part;
        }
    }
    return part;
}

/* ---- the blocks' own collision ---------------------------------------------------------------------------------- */

/* block_fixes[i]'s block is given part slot 255 - i, which the area leaves empty in its model and its collision, and
 * the copy of its collision part's vertices is put at the end of the collision's buffer, past the file (0x9800 bytes:
 * bss_heap_arena.c's area_collision_buffer). Whether it has them is in the block's own record, so that nothing is lost
 * across a load, a quick load or the setting changed */
#define FLOOR_BYTES 1024
#define COLLISION_BYTES 0x9800

static const CollisionPart no_part;

static int floor_at(int i) {
    return COLLISION_BYTES - 12 - (i + 1) * FLOOR_BYTES;
}

/* the end of the collision file's parts (offsets from its start + 12), the blocks' own slots apart */
static int collision_end(const CollisionPart *parts) {
    int k, end = 0;

    for (k = 0; k < FLOOR_SLOT((int)(sizeof block_fixes / sizeof block_fixes[0]) - 1); k++) {
        const CollisionPart *c = &parts[k];
        int faces = c->faces + c->n18 * 20 + c->n1c * 28 + c->n1a * 24 + c->n1e * 32 + c->n_tris * 12 + c->n_quads * 16;

        if (c->n_vertices > 0) {
            end = c->vertices + c->n_vertices * 8 > end ? c->vertices + c->n_vertices * 8 : end;
            end = faces > end ? faces : end;
        }
    }
    return end;
}

void st_render_fix_floors(void) {
    u8 *base = (u8 *)area_collision_buffer + 12;
    CollisionPart *parts = (CollisionPart *)base;
    const u8 *model = (const u8 *)world_state.area_geometry[0];
    int i, k;

    if (area_state.loading != 0 || model == NULL) {
        return;
    }
    /* a door swaps its blocks' parts (objects_update.c, object_load.c, save.c): a copy's slot that went to the other
     * block is the fix's part there */
    for (i = 0; i < (int)(sizeof block_fixes / sizeof block_fixes[0]); i++) {
        const StFix *f = &block_fixes[i];

        if (f->n_floor > 0 && f->area == area_state.area) {
            for (k = 0; k < 512; k++) {
                if (k != f->block && vis_records[k].part == FLOOR_SLOT(i)) {
                    vis_records[k].part = f->part;
                }
            }
        }
    }
    for (i = 0; i < (int)(sizeof block_fixes / sizeof block_fixes[0]); i++) {
        const StFix *f = &block_fixes[i];
        MapBlock *r = &vis_records[f->block];
        const MeshHeader *empty = MODEL_PARTS(model) + FLOOR_SLOT(i);
        int slot = FLOOR_SLOT(i), at = floor_at(i);
        SVECTOR *to;
        const SVECTOR *from;

        if (f->n_floor == 0 || f->area != area_state.area) {
            continue;
        }
        if (r->part == slot) {
            if (!port_geometry_fixes()) {
                r->part = f->part;
                parts[slot] = no_part;
            }
            continue;
        }
        if (!port_geometry_fixes() || r->part != f->part || r->cell_x == 255 ||
            parts[f->part].n_vertices != f->floor_vertices || f->floor_vertices * 8 > FLOOR_BYTES ||
            empty->n_vertices != 0 || empty->n_ft3 + empty->n_ft4 + empty->n_gt3 + empty->n_gt4 != 0 ||
            parts[slot].n_vertices != 0 || collision_end(parts) > at) {
            continue;
        }
        to = (SVECTOR *)(base + at);
        from = (const SVECTOR *)(base + parts[f->part].vertices);
        for (k = 0; k < f->floor_vertices; k++) {
            to[k] = from[k];
        }
        for (k = 0; k < f->n_floor; k++) {
            const StFixMove *m = &f->floor[k];

            if (m->vertex < f->floor_vertices) {
                to[m->vertex].vx = m->at[0];
                to[m->vertex].vy = m->at[1];
                to[m->vertex].vz = m->at[2];
            }
        }
        parts[slot] = parts[f->part];
        parts[slot].vertices = at;
        r->part = (u8)slot;
    }
}

void st_render_fix_vertices(const StFix *fix, SVECTOR *to, const SVECTOR *from, int n) {
    int i;

    st_render_copy(to, from, (r_u32)n * sizeof(SVECTOR));
    for (i = 0; fix != NULL && i < fix->n_moves; i++) {
        const StFixMove *m = &fix->moves[i];

        if (m->vertex < n) {
            to[m->vertex].vx = m->at[0];
            to[m->vertex].vy = m->at[1];
            to[m->vertex].vz = m->at[2];
        }
    }
}

r_u32 st_render_fix_normal_bytes(const StFix *fix, r_u32 nb) {
    return fix != NULL ? nb + fix->n_faces * (r_u32)sizeof(SVECTOR) : nb;
}

r_u32 st_render_fix_face_bytes(const StFix *fix, r_u32 fb) {
    return fix != NULL ? fb + fix->n_faces * (r_u32)sizeof(MeshFaceFT4) : fb;
}

/* the faces copied, the fix's new FT4s after the part's own */
static void copy_faces(const StFix *fix, const MeshHeader *h, u8 *to_normals, r_u32 nb, u8 *to_faces, const u8 *faces,
    r_u32 before, r_u32 all) {
    const MeshFaceFT4 *like;
    MeshFaceFT4 *face;
    SVECTOR *normal;
    int i;

    st_render_copy(to_faces, faces, before);
    like = (const MeshFaceFT4 *)(faces + h->n_ft3 * sizeof(MeshFaceFT3)) + fix->like;
    face = (MeshFaceFT4 *)(to_faces + before);
    normal = (SVECTOR *)(to_normals + nb);
    for (i = 0; i < fix->n_faces; i++, face++, normal++) {
        const StFixFace *f = &fix->faces[i];

        *face = *like;
        face->uv0_clut = (face->uv0_clut & 0xffff0000u) | (u32)(f->uv[0][0] | f->uv[0][1] << 8);
        face->uv1_tpage = (face->uv1_tpage & 0xffff0000u) | (u32)(f->uv[1][0] | f->uv[1][1] << 8);
        face->uv2 = (u_short)(f->uv[2][0] | f->uv[2][1] << 8);
        face->uv3 = (u_short)(f->uv[3][0] | f->uv[3][1] << 8);
        face->i0 = (u_short)(f->corner[0] * 8);
        face->i1 = (u_short)(f->corner[1] * 8);
        face->i2 = (u_short)(f->corner[2] * 8);
        face->i3 = (u_short)(f->corner[3] * 8);
        face->normal = (u_short)(nb + (r_u32)i * 8u);
        normal->vx = f->normal[0];
        normal->vy = f->normal[1];
        normal->vz = f->normal[2];
        normal->pad = 0;
    }
    st_render_copy(face, faces + before, all - before);
}

void st_render_fix_copy(const StFix *fix, const MeshHeader *h, u8 *to_normals, const u8 *normals, r_u32 nb, u8 *to_faces,
    const u8 *faces) {
    r_u32 before = h->n_ft3 * (r_u32)sizeof(MeshFaceFT3) + h->n_ft4 * (r_u32)sizeof(MeshFaceFT4), all = st_render_face_bytes(h);
    int i;

    st_render_copy(to_normals, normals, nb);
    if (fix == NULL) {
        st_render_copy(to_faces, faces, all);
        return;
    }
    copy_faces(fix, h, to_normals, nb, to_faces, faces, before, all);
    /* the textures laid on anew */
    for (i = 0; i < fix->n_uvs; i++) {
        const StFixUv *u = &fix->uvs[i];

        if (u->kind == 3 && u->face < h->n_ft3) {
            MeshFaceFT3 *t = (MeshFaceFT3 *)to_faces + u->face;

            t->uv0_clut = (t->uv0_clut & 0xffff0000u) | (u32)(u->uv[0][0] | u->uv[0][1] << 8);
            t->uv1_tpage = (t->uv1_tpage & 0xffff0000u) | (u32)(u->uv[1][0] | u->uv[1][1] << 8);
            t->uv2 = (u_short)(u->uv[2][0] | u->uv[2][1] << 8);
        } else if (u->kind == 4 && u->face < h->n_ft4) {
            MeshFaceFT4 *q = (MeshFaceFT4 *)(to_faces + h->n_ft3 * sizeof(MeshFaceFT3)) + u->face;

            q->uv0_clut = (q->uv0_clut & 0xffff0000u) | (u32)(u->uv[0][0] | u->uv[0][1] << 8);
            q->uv1_tpage = (q->uv1_tpage & 0xffff0000u) | (u32)(u->uv[1][0] | u->uv[1][1] << 8);
            q->uv2 = (u_short)(u->uv[2][0] | u->uv[2][1] << 8);
            q->uv3 = (u_short)(u->uv[3][0] | u->uv[3][1] << 8);
        }
    }
}
