/*
 * The mods' areas with a name (port/include/port/areas.h) in the game's memory. A save has 48 areas and knows them by
 * number: what has happened in the mods' is kept beside it, by name, and the numbers a save has are made this start's when
 * it is loaded.
 */
#include <kf/lib/types.h>
#include <kf/lib/null.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <LIBCD.H>
#include <game/area/area.h>
#include <game/area/area_ids.h>
#include <game/core/data.h>
#include <game/menu/menu.h>
#include <game/world/lighting.h>
#include <game/world/vis.h>
#include <port/areas.h>
#include <port/host.h>

#define NO_SAVE_POINT 0xff
#define COUNTED_CREATURES 48 /* (as save_unpack_data counts an area's kills) */

/* game_progress's words for an area, in the order PortKeptArea has them in */
typedef struct {
    u32 *words;
    int count;
} List;
#define LISTS 5

static void lists_of(int area, List *out) {
    const List all[LISTS] = {
        {game_progress.creatures_gone[area], 2},
        {game_progress.ground_items_gone[area], 1},
        {game_progress.objects_removed[area], 8},
        {game_progress.objects_unlocked[area], 8},
        {game_progress.objects_finished[area], 8},
    };

    _Static_assert(2 + 1 + 8 + 8 + 8 == PORT_AREA_BITS, "a save keeps every word");
    memcpy(out, all, sizeof all);
}

static int any_bit(const PortKeptArea *area) {
    int i;

    for (i = 0; i < PORT_AREA_BITS; i++) {
        if (area->bits[i] != 0) {
            return 1;
        }
    }
    return 0;
}

void port_new_areas_save_packed(void) {
    int area, list, i;

    port_areas_keep_none();
    for (area = PORT_AREAS_FIRST; area < AREA_ROOM; area++) {
        PortKeptArea kept = {area, game_progress.areas_visited[area] & 1, {0}};
        List lists[LISTS];
        unsigned *to = kept.bits;

        lists_of(area, lists);
        for (list = 0; list < LISTS; list++) {
            for (i = 0; i < lists[list].count; i++) {
                *to++ = lists[list].words[i];
            }
        }
        if (kept.visited || any_bit(&kept)) {
            port_areas_keep(&kept);
        }
    }
}

static void put_back(const PortKeptArea *kept) {
    const unsigned *from = kept->bits;
    List lists[LISTS];
    int list, i;

    lists_of(kept->area, lists);
    for (list = 0; list < LISTS; list++) {
        for (i = 0; i < lists[list].count; i++) {
            lists[list].words[i] = *from++;
        }
    }
    game_progress.areas_visited[kept->area] = (u8)kept->visited;
    for (i = 0; i < COUNTED_CREATURES; i++) {
        game_progress.area_kills[kept->area] += (kept->bits[i / 32] >> (i % 32)) & 1;
    }
}

static void forget_all(void) {
    int area, list, i;

    for (area = PORT_AREAS_DISC; area < AREA_ROOM; area++) {
        List lists[LISTS];

        lists_of(area, lists);
        for (list = 0; list < LISTS; list++) {
            for (i = 0; i < lists[list].count; i++) {
                lists[list].words[i] = 0;
            }
        }
        game_progress.areas_visited[area] = 0;
        game_progress.area_kills[area] = 0;
    }
}

static void stand_at(const StWarp *place) {
    area_state.loaded_area = place->area;
    area_state.loaded_world = place->area;
    area_state.loaded_images = place->area;
    area_state.loaded_sound_bank = place->area;
    area_state.unk8 = place->area;
    viewer.position.vx = (place->x << 12) + place->dx;
    viewer.position.vy = (place->y << 12) + place->dy;
    viewer.position.vz = (place->z << 12) + place->dz;
    viewer.view_rot.vx = 0;
    viewer.view_rot.vy = (s16)place->yaw;
    viewer.view_rot.vz = 0;
}

/* The area the player saved in is not there: a mod is off, or no longer has it */
static void leave_missing_area(void) {
    static const StWarp start = {.area = AREA_SHADOW_TOWER_START, .x = 64, .y = 65, .z = 63, .dy = 1472, .yaw = 3072}; /* (a new game's) */
    const int has_point = viewer.save_point.area != NO_SAVE_POINT;

    port_log("[mods] the area this game was saved in is not here now: it goes on %s\n", has_point ? "at the last save point" : "at the start");
    stand_at(has_point ? &viewer.save_point : &start);
}

/* The game chooses the light of the area it begins in before it loads any of it, and stops for good at one with none */
void port_new_areas_light(void) {
    int i;

    for (i = 0; i < port_areas_count(); i++) {
        const PortAddedArea *added = port_areas_added(port_areas_at(i));

        if (added != NULL) {
            lighting.area_mode[added->area] = (s16)added->light;
        }
    }
}

void port_new_areas_save_unpacked(void) {
    PortKeptArea kept;
    int i, number;

    port_new_areas_light();
    forget_all();
    for (i = 0; port_areas_kept(i, &kept) != 0; i++) {
        put_back(&kept);
    }
    for (i = PORT_GROUND_ITEMS_DISC / 2; i < PORT_GROUND_ITEMS_DISC; i++) { /* (what was dropped, wherever it was) */
        GroundItem *item = &vis_table_c.entries[i];

        if (item->area >= PORT_AREAS_FIRST) {
            number = port_area_from_save(item->area);
            item->area = number >= 0 ? (u8)number : AREA_NONE;
        }
    }
    if (viewer.save_point.area != NO_SAVE_POINT) {
        number = port_area_from_save(viewer.save_point.area);
        viewer.save_point.area = number >= 0 ? (u8)number : NO_SAVE_POINT;
    }
    if (area_state.loaded_area < PORT_AREAS_FIRST) {
        return;
    }
    number = port_area_from_save(area_state.loaded_area);
    if (number < 0) {
        leave_missing_area();
        return;
    }
    area_state.loaded_area = (u8)number;
    area_state.loaded_world = (u8)number;
    area_state.loaded_images = (u8)number;
    area_state.loaded_sound_bank = (u8)number;
    area_state.unk8 = (u8)number;
}
