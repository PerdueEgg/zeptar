/*
 * Seamless doors, the host's side (port/include/port/seam.h, docs/SEAMLESS.md): the two games.
 *
 * One is in play: its memory, its stack, its VRAM and sound are where the program has them. The other is a copy of all
 * that in memory (savestate.c, sync_live: about 7 MB). At a vblank's safe point, on the host's stack, the one in play
 * is kept, the other put in its place and run a tick, without pictures, pads or waits, and the first put back: it goes
 * on from the same vblank and never knows. To walk through is to not put it back.
 */
#include <stddef.h>
#include <string.h>
#include <time.h>

#include <audio.h>
#include <port/host.h>
#include <port/platform.h>
#include <port/savestate.h>
#include <port/seam.h>

#include "../render/render.h"
#include "../render/vram_store.h"
#include "fiber.h"

int port_state_live_ready(void); /* savestate.c */
void port_state_live_keep(int which);
void port_state_live_play(int which);
void port_etc_shift(int d); /* port/sdk/etc.c */
extern unsigned int port_frame_hook_calls; /* game/st_overlay.c */

#define OPEN_MAX_VBLANKS 2000
#define TICK_MAX_VBLANKS 24

enum { ASK_NONE, ASK_OPEN, ASK_TICK, ASK_CROSS };

static int asked, result, live;
static int ahead, crossing, seen, stopped, arrived; /* the other game runs; what its side said */
static int frozen;                         /* it stands still until the player comes */
static int other;                          /* where the other game is kept (0, 1); the one in play: the other place */
static unsigned int other_vblank;          /* its clock */
static unsigned int scene;                 /* its last picture's scene */
static struct {
    int ticks;
    double total, worst;
} cost;

static double now_ms(void) {
    struct timespec ts;

#ifdef _WIN32
    timespec_get(&ts, TIME_UTC);
#else
    clock_gettime(CLOCK_MONOTONIC, &ts);
#endif
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}

int port_seam_available(void) {
    return render_settings.seamless_doors > 0 && render_seam_ready() && port_memory_fixed() && port_fiber_fixed();
}

int port_geometry_fixes(void) {
    return render_settings.geometry_fixes > 0 && render_settings.mode == RENDER_NATIVE && !render_settings.ps1_look;
}

int port_seam_sight(int near, int far) {
    return near + (int)((float)(far - near) * render_settings.draw_distance);
}

void port_seam_open(void) {
    port_seam_close();
    asked = ASK_OPEN;
    result = 0;
}

int port_seam_result(void) {
    return result;
}

int port_seam_opening(void) {
    return asked == ASK_OPEN;
}

void port_seam_tick(int cross) {
    asked = cross ? ASK_CROSS : ASK_TICK;
}

void port_seam_close(void) {
    if (ahead) {
        return;
    }
    if (live) {
        port_log("[seam] shut after %d ticks of the other area: %.1f ms each, %.1f at most%s\n", cost.ticks,
            cost.ticks > 0 ? cost.total / cost.ticks : 0.0, cost.worst, frozen ? " (it stood still)" : "");
    }
    asked = ASK_NONE;
    live = result = frozen = 0;
    audio_beside_end();
}

int port_seam_live(void) {
    return live;
}

int port_seam_frozen(void) {
    return frozen;
}

void port_seam_guests(const unsigned int *slots) {
    render_seam_guests(slots);
}

int port_seam_ahead(void) {
    return ahead;
}

int port_seam_crossing(void) {
    return crossing;
}

void port_seam_seen(void) {
    seen = 1;
}

void port_seam_arrived(void) {
    arrived = 1;
}

void port_seam_stop(void) {
    stopped = 1;
}

static void side(RSeamSide *to, const PortSeamSide *from) {
    to->area = from->area;
    to->leaf = from->leaf;
    to->axis[0] = from->ax;
    to->axis[1] = from->az;
    to->at[0] = from->x;
    to->at[1] = from->y;
    to->at[2] = from->z;
    to->height = from->height;
    to->cut = from->cut;
}

void port_seam_show(const PortSeamSide *here, const PortSeamSide *there) {
    RSeamSide h, t;

    if (here == NULL) {
        render_seam_show(NULL, NULL);
        return;
    }
    side(&h, here);
    side(&t, there);
    render_seam_show(&h, &t);
    render_seam_scenes(scene, 0);
}

void port_seam_loaded(void) {
    ahead = crossing = 0;
    port_seam_close();
    render_seam_show(NULL, NULL);
}

/* the other game, in play now, up to where its side says it is done: 1, or 0 when it is not to be */
static int run(int max) {
    int n = 0;

    seen = stopped = arrived = 0;
    while (!seen && !stopped && n < (arrived ? OPEN_MAX_VBLANKS : max)) { /* (arrived: what he holds may have to be read) */
        port_fiber_to_game();
        if (!port_fiber_run_host_call()) {
            n++;
        }
    }
    return seen && !stopped;
}

static void clock_to(unsigned int vblank) {
    int d = (int)(vblank - port_vblank_count);

    if (d != 0) {
        port_etc_shift(d);
        port_seam_clock(d, -1);
    }
}

static void open_door(void) {
    unsigned int from = port_vblank_count;
    double t0 = now_ms();

    if (!port_state_live_ready()) {
        return; /* (a memory card file is open: at a later vblank) */
    }
    asked = ASK_NONE;
    other = 1;
    port_state_live_keep(0);
    vram_store_dirty_keep(0);
    render_records_fork();
    ahead = 1;
    result = run(OPEN_MAX_VBLANKS) ? 1 : -1;
    ahead = 0;
    if (result > 0 && (scene = render_seam_keep()) == 0) {
        result = -1;
    }
    if (result > 0) {
        other_vblank = port_vblank_count;
        port_state_live_keep(1);
        live = 1;
        memset(&cost, 0, sizeof cost);
    }
    port_log("[seam] vblank %u: the other area in %u vblanks, %.1f ms%s\n", from, port_vblank_count - from, now_ms() - t0,
        result > 0 ? "" : ": it could not be opened");
    render_records_swap();
    port_state_live_play(0);
    vram_store_dirty_keep(1);
}

static void tick(int cross) {
    unsigned int from = port_vblank_count, calls = port_frame_hook_calls, mine = 0, kept;
    double t0 = now_ms(), t;
    int ok;

    if (!port_state_live_ready()) {
        return;
    }
    asked = ASK_NONE;
    if (!live || (frozen && !cross)) {
        return;
    }
    if (cross) {
        mine = render_seam_keep();
        render_records_hold();
        audio_beside_lead(); /* (in the state that is kept next) */
    }
    port_state_live_keep(other ^ 1);
    vram_store_dirty_keep(0);
    render_records_swap();
    port_state_live_play(other);
    if (!cross) {
        render_records_backup(0);
    }
    /* its clock: the player's went on alone in a menu */
    if (from - other_vblank > 8) {
        clock_to(from - 3);
    }
    st_seam_enter();
    ahead = 1;
    crossing = cross;
    ok = run(TICK_MAX_VBLANKS);
    ahead = crossing = 0;
    if (cross) {
        /* (not ok: something began in the middle of the tick, and goes on with the player there) */
        kept = render_seam_keep();
        render_records_take();
        render_seam_scenes(mine, kept);
        scene = mine;
        clock_to(from);
        port_seam_clock(0, (int)calls);
        vram_store_touch_all();
        audio_beside_swap();
        other ^= 1;
        other_vblank = from;
        frozen = 0;
        t = now_ms() - t0;
        port_log("[seam] vblank %u: through, %.1f ms%s\n", from, t, ok ? "" : " (held)");
        return;
    }
    if (ok && (kept = render_seam_keep()) != 0) {
        scene = kept;
        other_vblank = port_vblank_count;
        port_state_live_keep(other);
    } else {
        frozen = 1;
        render_records_backup(1);
        audio_beside_end();
        port_log("[seam] vblank %u: the other area stands still until it is walked into (%s)\n", from,
            stopped ? "it would go elsewhere" : seen ? "no picture" : "its tick does not end");
    }
    render_records_swap();
    port_state_live_play(other ^ 1);
    vram_store_dirty_keep(1);
    render_seam_scenes(scene, 0);
    t = now_ms() - t0;
    cost.ticks++;
    cost.total += t;
    cost.worst = t > cost.worst ? t : cost.worst;
}

void port_seam_service(void) {
    if (asked == ASK_OPEN) {
        open_door();
    } else if (asked != ASK_NONE) {
        tick(asked == ASK_CROSS);
    }
}
