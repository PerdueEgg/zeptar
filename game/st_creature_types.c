/* The area file's creature type records, from the PS1's layout to the port's
 * (port/override/game/creature/creature_types_load.h). */
#include <kf/lib/null.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <LIBGPU.H>
#include <MEMORY.H>
#include <game/world/vis.h>
#include <port/area_room.h>
#include <game/creature/creature_types_load.h>

#define RAW_RECORD_BYTES 192 /* the PS1's sizeof(CreatureType) */
#define RAW_SCRIPTS 0x60 /* the PS1's offsetof(CreatureType, scripts): the same here */
#define RAW_TYPES PORT_CREATURE_TYPES_DISC
#define RAW_SCRIPT_BYTES 0x2000
#define RAW_BYTES (RAW_TYPES * RAW_RECORD_BYTES + RAW_SCRIPT_BYTES)

typedef u8 RawType[RAW_RECORD_BYTES];

_Static_assert(__builtin_offsetof(CreatureType, scripts) == RAW_SCRIPTS, "CreatureType's fields before scripts");

/* `has_scripts` 0: retail links the records up to the first whose first byte is 0xff (creature_types_link_scripts); those
 * after it are unused, and left with none */
static void load_type(CreatureType *t, const u8 *record, int has_scripts) {
    s32 offsets[24];
    int i;

    memcpy(t, record, RAW_SCRIPTS);
    memcpy(offsets, record + RAW_SCRIPTS, sizeof(offsets));
    for (i = 0; i < 24 && has_scripts; i++) {
        t->scripts[i] = offsets[i] < 0 || offsets[i] >= CREATURE_SCRIPT_BYTES ? NULL : (CreatureScript *)(vis_table_a.script_data + offsets[i]);
    }
}

/* What mods add follows the disc's (port/area_file/area_file.cpp): how many kinds, their records, more bytes of scripts */
static void load_added(const u8 *added, u32 bytes) {
    const u32 count_bytes = sizeof(u32);
    const RawType *records = (const RawType *)(added + count_bytes);
    u32 kinds, script_bytes, i;

    if (bytes < count_bytes) {
        return;
    }
    memcpy(&kinds, added, count_bytes);
    if (kinds > PORT_CREATURE_TYPES_ADDED || kinds * RAW_RECORD_BYTES > bytes - count_bytes) {
        return;
    }
    script_bytes = bytes - count_bytes - kinds * RAW_RECORD_BYTES;
    if (script_bytes > CREATURE_SCRIPT_BYTES - RAW_SCRIPT_BYTES) {
        script_bytes = CREATURE_SCRIPT_BYTES - RAW_SCRIPT_BYTES;
    }
    memcpy(vis_table_a.script_data + RAW_SCRIPT_BYTES, records[kinds], script_bytes);
    for (i = 0; i < kinds; i++) {
        load_type(&vis_table_a.types[RAW_TYPES + i], records[i], 1);
    }
}

void port_creature_types_load(const void *src) {
    const RawType *records = (const RawType *)src;
    const u32 bytes = ((const u32 *)src)[-1]; /* (a section's length is before it) */
    int linking = 1;
    int i;

    memset(vis_table_a.types, 0, sizeof(vis_table_a.types));
    memset(vis_table_a.script_data, 0, sizeof(vis_table_a.script_data));
    memcpy(vis_table_a.script_data, records[RAW_TYPES], RAW_SCRIPT_BYTES);
    for (i = 0; i < RAW_TYPES; i++) {
        const u8 *record = records[i];

        if (record[0] == 0xff) {
            linking = 0;
        }
        load_type(&vis_table_a.types[i], record, linking);
    }
    if (bytes > RAW_BYTES + sizeof(u32)) {
        load_added((const u8 *)src + RAW_BYTES, bytes - RAW_BYTES);
    }
}
