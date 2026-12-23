/*
 * The port's version of the decomp's kf/lib/port_area_room.h (searched first; the guard is the decomp's): an area has room
 * for more creatures, kinds of them, objects and items lying about, which the mods add. The disc's keep their numbers.
 */
#ifndef KF_PORT_AREA_ROOM_H
#define KF_PORT_AREA_ROOM_H

#include <port/area_room.h>
#include <port/areas.h>

#define CREATURE_ROOM PORT_CREATURES_ROOM
#define CREATURE_TYPE_ROOM PORT_CREATURE_TYPES_ROOM
#define CREATURE_SCRIPT_BYTES PORT_CREATURE_SCRIPT_BYTES
#define CREATURES_IN_VIEW 64
#define CREATURES_IN_FILE(src) port_creatures_in_file(src)
/* (one of the mods' is not rationed: how many live at once is for the mod to say) */
#define CREATURE_IS_RATIONED(index) ((index) < 32)
#define CREATURE_IS_COUNTED(creature)                                                                                  \
    ((creature) < &vis_table_a.entries[48] || (creature) >= &vis_table_a.entries[PORT_CREATURES_DISC])
#define CREATURE_COMES_FROM_AFAR(index)                                                                                 \
    ((index) < 56 || ((index) >= PORT_CREATURES_DISC && !port_creature_is_there(index)))
#define CREATURE_IS_DOOR_LEAF(creature, left)                                                                          \
    ((creature) >= &vis_table_a.entries[56] && (creature) < &vis_table_a.entries[PORT_CREATURES_DISC])
/* (the disc's kinds have model slots 128 to 143, their second models 112 to 127; 144 to 255 are free) */
#define CREATURE_SECOND_SLOT(slot) ((slot) < 128 + PORT_CREATURE_TYPES_DISC ? (slot)-16 : (slot) + 48)
static inline int creature_effect_model(int type) {
    return CREATURE_SECOND_SLOT(128 + type) - 96;
}
#define CREATURE_EFFECT_MODEL(type) creature_effect_model(type)
/* (a tag for each: more than the PlayStation's scratchpad holds; game/st_area_room.c) */
extern unsigned char port_creature_texture_tags[CREATURE_TYPE_ROOM];
#define CREATURE_TEXTURE_TAGS(scratch) port_creature_texture_tags
extern unsigned char port_creature_model_flags[128]; /* (world_draw_creatures clears as many) */
#define CREATURE_MODEL_FLAGS(scratch) port_creature_model_flags
/* (those of the mods' kinds follow the disc's) */
#define CREATURE_SOUNDS(type)                                                                                          \
    ((type) < PORT_CREATURE_TYPES_DISC ? (type)*10 + 48 : ((type)-PORT_CREATURE_TYPES_DISC) * 10 + PORT_SOUNDS_DISC)
#define CREATURE_BANK(type)                                                                                            \
    ((type) < PORT_CREATURE_TYPES_DISC ? 8 + (type) : (type)-PORT_CREATURE_TYPES_DISC + PORT_SOUND_BANKS_DISC)
#define CREATURE_BANK_LIKE(slot) ((slot) < PORT_SOUND_BANKS_DISC ? (slot) : 8 + ((slot)-PORT_SOUND_BANKS_DISC) % 4)
#define SOUND_ROOM (PORT_SOUNDS_DISC + PORT_CREATURE_TYPES_ADDED * 10)
#define SOUND_BANK_ROOM (PORT_SOUND_BANKS_DISC + PORT_CREATURE_TYPES_ADDED)
#define OBJECT_ROOM PORT_OBJECTS_ROOM
#define OBJECTS_IN_FILE(src) port_objects_in_file(src)
#define OBJECTS_IN_VIEW 255 /* (counted in a byte) */
#define OBJECT_WAS(bits, state, area, i)                                                                               \
    ((i) < PORT_OBJECTS_DISC ? (game_progress.bits[area][(i) / 32] >> ((i) % 32)) & 1                                  \
                             : (unsigned)port_thing_state(PORT_THING_OBJECT, area, i) & (state))
#define OBJECT_WAS_REMOVED(area, i) OBJECT_WAS(objects_removed, PORT_THING_GONE, area, i)
#define OBJECT_WAS_UNLOCKED(area, i) OBJECT_WAS(objects_unlocked, PORT_THING_UNLOCKED, area, i)
#define OBJECT_WAS_FINISHED(area, i) OBJECT_WAS(objects_finished, PORT_THING_FINISHED, area, i)
#define GROUND_ITEM_ROOM PORT_GROUND_ITEMS_ROOM
#define GROUND_ITEM_IS_PLACED(index) ((index) < 32 || (index) >= PORT_GROUND_ITEMS_DISC)
#define ANIM_ROOM 128
#define MODEL_HEAP_BYTES 0x300000
#define FILE_BUFFER_BYTES 0x40000
#define PACKET_WORDS (0x100000 / 4)
#define AREA_ROOM PORT_AREAS_ROOM
/* (those mods add come after the disc's shops, and before AREA_KEEP) */
#define AREA_IS_SHOP(area) ((area) >= AREA_SHOP_BUY && !((area) >= PORT_AREAS_FIRST && (area) < PORT_AREAS_ROOM))
#define AREA_NAME(area)                                                                                                \
    (port_area_letters(area) != 0 ? (u16 *)port_area_letters(area) : MESSAGE(MSG_AREA_NAMES + (area)))
#define AREA_LISTED_AS(area) ((area) < PORT_AREAS_DISC ? (area) : 0)

#endif
