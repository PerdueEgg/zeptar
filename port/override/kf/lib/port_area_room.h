/*
 * The port's version of the decomp's kf/lib/port_area_room.h (searched first; the guard is the decomp's): an area has room
 * for more creatures and more kinds of them, which the mods add. The disc's keep their numbers, 0 to 63 and 0 to 15.
 */
#ifndef KF_PORT_AREA_ROOM_H
#define KF_PORT_AREA_ROOM_H

#include <port/area_room.h>

#define CREATURE_ROOM PORT_CREATURES_ROOM
#define CREATURE_TYPE_ROOM PORT_CREATURE_TYPES_ROOM
#define CREATURE_SCRIPT_BYTES PORT_CREATURE_SCRIPT_BYTES
#define CREATURES_IN_VIEW 64
#define CREATURES_IN_FILE(src) port_creatures_in_file(src)
/* (one of the mods' is not rationed: how many live at once is for the mod to say) */
#define CREATURE_IS_RATIONED(index) ((index) < 32)
#define CREATURE_IS_COUNTED(creature)                                                                                  \
    ((creature) < &vis_table_a.entries[48] || (creature) >= &vis_table_a.entries[PORT_CREATURES_DISC])
#define CREATURE_COMES_FROM_AFAR(index) ((index) < 56 || (index) >= PORT_CREATURES_DISC)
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
#define ANIM_ROOM 128
#define MODEL_HEAP_BYTES 0x300000
#define FILE_BUFFER_BYTES 0x40000
#define PACKET_WORDS (0x100000 / 4)

#endif
