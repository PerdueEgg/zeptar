/*
 * Installing an FDAT overlay. On the PS1, ST.EXE reads FDAT.T member
 * area * 10 + 2 to the overlay area (overlay_area_start) and then calls through
 * the handler table at overlay_area_start + 4 (area_load.c). Here all 36
 * overlays are linked into the program (CMakeLists.txt, port/include/port/
 * overlays.h). The read still happens, so the CD layer reports the first
 * sector; its id word names the overlay. Then, as a load from disc would:
 * - the overlay's .data and .bss start over (port_image_reset), and
 * - ST.EXE's handler-table pointer (overlay_area_hooks, which area_load_update
 *   copies to area_state.hooks once the read is done) is pointed at the
 *   overlay's native table (64-bit pointers to its renamed functions) instead
 *   of the bytes read from disc. Those bytes are left alone: the read's
 *   checksum covers them.
 */
#include <kf/lib/types.h>
#include <kf/lib/null.h>
#include <game/area/area.h>
#include <game/area/hooks.h>
#include <game/core/data.h>
#include <maps/fdat_header.h>
#include <MEMORY.H>
#include <port/host.h>
#include <port/images.h>
#include <port/overlays.h>
#include <port/gameplay.h>
#include <port/cheats.h>
#include <port/cinematic.h>
#include <port/fx_test.h>
#include <port/stats.h>
#include <port/replay.h>
#include <port/seam.h>
#include <port/savestate.h>

unsigned int port_frame_hook_calls;
unsigned int port_frame_hook_vblank;
static AreaHook frame_hook;
/* the overlay's own creature handlers, behind the Enemies Ignore You cheat (game/st_cheats.c) */
static AreaHook pick_move_hook, step_script_hook;
static AreaHooks overlay_hooks;
int port_overlay_area = -1; /* the area whose overlay is installed (-1: none yet) */
int port_program_current = -1; /* PSX.EXE's index of the program running (game/st_programs.c) */

/* the current overlay's frame handler, counted: one call per main-loop frame. The comparison
 * build counts (and captures) at area_run_frame_hook's entry instead (port/sdk/timing.c), as
 * PCSX-Redux does: while an area loads, area_state.hooks can be another table (area_hook_none). */
int st_quick_frame(void); /* game/st_quicksave.c */
void st_render_fix_floors(void); /* game/render/st_render_fix.c */

static void counted_frame_hook(void) {
    int flying, put_back;

#ifndef PORT_STATE_COMPARE
    port_frame_hook_calls++;
#endif
    port_frame_hook_vblank = port_vblank_count;
    /* a quick save, quick load or teleport asked for (game/st_quicksave.c): the frame's point in
     * play where the game's own doors and loads run; after an area change the hook of the area
     * left is not called */
    if (!port_seam_ahead() && st_quick_frame()) {
        return;
    }
    st_render_fix_floors(); /* a geometry fix's floors, in the collision (game/render/st_render_fix.c) */
    /* what follows is done on the player's own health and equipment, not those the cinematic camera lends them in flight
     * (game/st_cinematic.c), or Repair and Restore would be undone and the lent ones go through a door */
    flying = st_cinematic_harm_pause();
    /* a seamless door (game/st_seam.c); none: nothing. The other area's game: what follows is the player's */
    st_seam_frame();
    if (port_seam_ahead() && !port_seam_crossing()) {
        frame_hook();
        st_seam_frame_done();
        return;
    }
    /* the cheats (game/st_cheats.c); none on or asked for: nothing */
    put_back = st_cheats_frame();
    st_cinematic_harm_resume(flying);
    if (put_back) {
        return; /* (the player was put back on firm ground) */
    }
    st_auto_key_frame(); /* --auto-key-test's steps (game/st_auto_key.c); none: nothing */
    st_stats_frame();    /* --stats-test's steps and durations (game/st_stats.c); none: nothing */
    st_fx_test_frame();  /* --fx-test's steps (game/st_fx_test.c); none: nothing */
    frame_hook();
}

static void cheats_pick_move(void) {
    st_cheats_creature(pick_move_hook);
}

static void cheats_step_script(void) {
    st_cheats_creature(step_script_hook);
}

void port_overlay_copied(void *dest, unsigned int bytes) {
    const PortOverlay *overlay = NULL;
    const FdatHeader *header;
    s32 id;
    int i;

    if ((u8 *)dest != overlay_area_start || bytes < 4) {
        return;
    }
    memcpy(&id, dest, sizeof id);
    for (i = 0; i < port_overlay_count; i++) {
        if (((const FdatHeader *)port_overlays[i].header)->id == id) {
            overlay = &port_overlays[i];
            break;
        }
    }
    if (overlay == NULL) {
        port_log("[overlay] no linked overlay has id %d\n", id);
        port_exit(1, "unknown FDAT overlay");
    }
    port_log("[overlay] %s (area %d) loaded at vblank %u\n", overlay->file, overlay->area, port_vblank_count);
    port_image_reset(overlay->image);
    port_overlay_area = overlay->area;
    header = (const FdatHeader *)overlay->header;
    overlay_hooks = header->hooks;
    frame_hook = overlay_hooks.frame;
    overlay_hooks.frame = counted_frame_hook;
    pick_move_hook = overlay_hooks.creature_pick_move;
    step_script_hook = overlay_hooks.creature_step_script;
    overlay_hooks.creature_pick_move = cheats_pick_move;
    overlay_hooks.creature_step_script = cheats_step_script;
    overlay_area_hooks = (u8 *)&overlay_hooks;
}

/* (port/platform/seam.c) */
void port_seam_clock(int shift, int calls) {
    port_frame_hook_vblank += (unsigned int)shift;
    if (calls >= 0) {
        port_frame_hook_calls = (unsigned int)calls;
    }
}

/* save states (port/include/port/savestate.h): the overlay installed and its counted frame hook,
 * the program running */
void port_overlay_state(PortStateIo *io) {
    PORT_STATE(io, port_frame_hook_calls);
    PORT_STATE(io, port_frame_hook_vblank);
    PORT_STATE(io, frame_hook);
    PORT_STATE(io, pick_move_hook);
    PORT_STATE(io, step_script_hook);
    PORT_STATE(io, overlay_hooks);
    PORT_STATE(io, port_overlay_area);
    PORT_STATE(io, port_program_current);
    st_seam_state(io);
}
