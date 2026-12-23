/*
 * Seamless doors (docs/SEAMLESS.md): a door that leads to another area opens onto that area, seen through the
 * doorway and walked into, with no black screen and no jump. Both areas run while the door is open.
 *
 * Two whole games are kept: the one with the player, and the other area's, a copy that went through the door when it
 * opened and runs a tick for each of the player's, with nobody in it. As the player walks through, the two change
 * places. game/st_seam.c is the game's side (the door, the walk, what belongs to the player and goes with him),
 * port/platform/seam.c the host's (the two games in memory, whose tick it is), port/render the doorway's picture
 * (render.h, "seamless doors").
 *
 * Safe to include from game-side code: no host headers, no `long`.
 */
#ifndef PORT_SEAM_H
#define PORT_SEAM_H

#include <port/savestate.h>

#ifdef __cplusplus
extern "C" {
#endif

/* one side of a doorway: the area, the door's leaf (table A), the way out (x, z: a unit axis), the point the two areas are
 * joined at (the shut leaf's middle, on the floor), the doorway's height, and how far past that point the areas are seen
 * to change */
typedef struct {
    int area, leaf;
    int ax, az;
    int x, y, z;
    int height;
    int cut;
} PortSeamSide;

/* ---- host side, called by the game's ---- */

/* the setting is on and the renderer can draw a doorway (native, not the PS1 look, a backend that has it) */
int port_seam_available(void);
/* render_settings.geometry_fixes, with the native renderer and not the PS1 look (game/render/st_render_fix.c) */
int port_geometry_fixes(void);
/* how far the world is drawn with the player's draw distance, from the game's own depth cue range */
int port_seam_sight(int near, int far);
/* the other area's game, asked for now and made at the next vblank: a copy of this one that goes on from here
 * (port_seam_ahead is 1 in it). port_seam_result is then 1, or -1 when it could not be made */
void port_seam_open(void);
int port_seam_result(void);
int port_seam_opening(void); /* asked for, not made yet */
/* the player's game, every tick with the door open: the other one runs a tick too, at the next vblank; with cross it
 * is the player's from the middle of that tick on (port_seam_crossing is 1 in it), and this one is the other */
void port_seam_tick(int cross);
/* the door is shut: the other game is dropped */
void port_seam_close(void);
/* there is another game (0 after a save state's load: it is not in a state) */
int port_seam_live(void);
/* the other game stands still (its tick could not be done) until the player comes */
int port_seam_frozen(void);
/* this is the other area's game, running beside the player's */
int port_seam_ahead(void);
int port_seam_crossing(void);
/* the other game's tick is done; or it must not be done (it would hold a speech or leave the area with nobody there):
 * it is taken back, and that game stands still until the player comes */
void port_seam_seen(void);
void port_seam_stop(void);
/* (crossing) the player is here now; port_seam_seen follows */
void port_seam_arrived(void);
/* the doorway drawn from the next picture on: `here` this area's side, `there` the other's; here NULL: none */
void port_seam_show(const PortSeamSide *here, const PortSeamSide *there);

/* (the other area's game) its effects (effects.slots, a bit each) that have come through the doorway: drawn on this side
 * of it too. NULL: none */
void port_seam_guests(const unsigned int *slots);

/* ---- the game's side ---- */

/* every main-loop frame, after the game's updates (game/st_overlay.c); in the other area's game, after the area's own
 * frame hook too */
void st_seam_frame(void);
void st_seam_frame_done(void);
/* (host) this is now the other area's game, about to run a tick: the player's things as they are */
void st_seam_enter(void);
/* ST.EXE starts: no door */
void st_seam_reset(void);
/* a seamless door is opening, open or shutting */
int st_seam_active(void);
void st_seam_state(PortStateIo *io);
void port_seam_clock(int shift, int calls); /* game/st_overlay.c: the main-loop frame's vblank moved, its count set (< 0: kept) */

/* ---- the platform's ---- */

void port_seam_service(void);  /* at each vblank's safe point, on the host's stack: what was asked for */
void port_seam_loaded(void);   /* a save state was loaded */

#ifdef __cplusplus
}
#endif

#endif
