/*
 * The mods' creatures in the game's tables (port/include/port/area_room.h): the lists of an area file that go on after
 * the disc's, the sounds of their kinds, and which of them are dead. The game remembers that for the disc's 64 of every
 * area in game_progress, whose layout is the save's; the mods' are remembered here, and kept in a save by name.
 */
#include <kf/lib/types.h>
#include <kf/lib/null.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <LIBSND.H>
#include <game/area/area_ids.h>
#include <game/cd/cd.h>
#include <game/core/data.h>
#include <game/creature/creature.h>
#include <game/menu/menu.h>
#include <game/world/vis.h>
#include <game/world/world_ids.h>
#include <port/area_room.h>

#define ADDED (PORT_CREATURES_ROOM - PORT_CREATURES_DISC)
#define SOUNDS_EACH 10

unsigned char port_creature_texture_tags[CREATURE_TYPE_ROOM];
unsigned char port_creature_model_flags[128] __attribute__((aligned(4)));

static u8 creatures_gone[AREAS][ADDED]; /* by area and place after the disc's */

int port_creatures_in_file(const void *src) {
    const u32 bytes = ((const u32 *)src)[-1]; /* (a section's length is before it) */
    const u32 count = bytes / sizeof(CreatureFileEntry);

    return bytes == PORT_CREATURE_FILE_BYTES ? PORT_CREATURES_DISC : count < CREATURE_ROOM ? (int)count : CREATURE_ROOM;
}

/* An empty place looks as creatures_load leaves the disc's */
void port_hook_creatures_load(void) {
    int i;

    for (i = 0; i < CREATURE_ROOM; i++) {
        vis_table_a.entries[i].spawn_chance = 0xff;
        vis_table_a.entries[i].state = CREATURE_STATE_WAITING;
    }
}

/* ---- Sounds: a kind has ten, all the same but for the bank they are in ---- */

static void fill_sounds(void) {
    int type, i;

    for (type = PORT_CREATURE_TYPES_DISC; type < CREATURE_TYPE_ROOM; type++) {
        for (i = 0; i < SOUNDS_EACH; i++) {
            StSound *sound = &sound_state.sounds[CREATURE_SOUNDS(type) + i];

            *sound = sound_state.sounds[CREATURE_SOUNDS(0) + i];
            sound->slot = (s16)CREATURE_BANK(type);
        }
    }
}

static void close_bank(int type) {
    StVabSlot *slot = &sound_state.slots[CREATURE_BANK(type)];

    if (slot->buf == NULL) {
        return;
    }
    while (slot->buf->state == ST_SOUND_BUF_LOADING) {
        cd_wait_frame();
    }
    SsVabClose(slot->vab);
    slot->vab = -1;
    slot->buf = NULL;
}

/* (the disc's that share its buffer are closed by creature_model_load itself) */
void port_hook_creature_bank_wanted(int type) {
    int other;

    for (other = PORT_CREATURE_TYPES_DISC; other < CREATURE_TYPE_ROOM; other++) {
        if (other != type && other % 4 == type % 4) {
            close_bank(other);
        }
    }
}

void port_hook_creature_banks_closed(void) {
    int type;

    for (type = PORT_CREATURE_TYPES_DISC; type < CREATURE_TYPE_ROOM; type++) {
        close_bank(type);
    }
    fill_sounds();
}

/* ---- The dead ---- */

void port_hook_area_kept(int area) {
    int i;

    for (i = 0; i < ADDED; i++) {
        const Creature *e = &vis_table_a.entries[PORT_CREATURES_DISC + i];

        creatures_gone[area][i] = e->spawn_chance != 0xff && (e->state == CREATURE_STATE_GONE || e->state == CREATURE_STATE_DYING);
    }
}

void port_hook_area_restored(int area) {
    int i;

    for (i = 0; i < ADDED; i++) {
        if (creatures_gone[area][i]) {
            vis_table_a.entries[PORT_CREATURES_DISC + i].state = CREATURE_STATE_GONE;
        }
    }
}

void port_area_room_save_packed(void) {
    int area, i;

    port_things_keep_none();
    for (area = 0; area < AREAS; area++) {
        for (i = 0; i < ADDED; i++) {
            const PortKeptThing thing = { PORT_THING_CREATURE, area, PORT_CREATURES_DISC + i, creatures_gone[area][i] };

            if (thing.state != 0) {
                port_things_keep(&thing);
            }
        }
    }
}

void port_area_room_save_unpacked(void) {
    PortKeptThing thing;
    int area, i;

    for (area = 0; area < AREAS; area++) {
        for (i = 0; i < ADDED; i++) {
            creatures_gone[area][i] = 0;
        }
    }
    for (i = 0; port_things_kept(i, &thing) != 0; i++) {
        if (thing.area >= 0 && thing.area < AREAS && thing.number >= PORT_CREATURES_DISC && thing.number < CREATURE_ROOM) {
            creatures_gone[thing.area][thing.number - PORT_CREATURES_DISC] = 1;
            game_progress.area_kills[thing.area]++; /* (as save_unpack_data counts the disc's) */
        }
    }
}
