/* What the mods change that the game reads in its own code (port/mods/mods.cpp has the mods themselves). */
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/gfx/gfx.h>
#include <game/model/mesh.h>
#include <port/script_hooks.h>

#include "../port/render/vram_store.h"

void port_hook_held_model(int item, unsigned char *model) {
    *model = (unsigned char)port_mods_held_model(item, *model);
}

void port_hook_held_model_read(int item, void *hand, int room) {
    port_mods_hold(item, (unsigned char *)hand, room);
}

/* Every face of such a model says so: the first one of the first part is asked */
int port_skip_model_offset_textures(const void *model) {
    const MeshHeader *part = MODEL_PARTS(model);
    const MeshFaceFT3 *face = (const MeshFaceFT3 *)((const u8 *)model + MODEL_HEADER_SIZE + part->faces);

    if (part->n_ft3 + part->n_gt3 + part->n_ft4 + part->n_gt4 == 0) {
        return 0;
    }
    return (face->uv1_tpage >> 16 & VRAM_ADDED_PAGE) != 0; /* (all four kinds begin alike) */
}
