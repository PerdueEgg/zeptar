/*
 * Room in an area for more than the disc puts there: how many creatures and kinds of them the tables hold, and what has
 * become of the things mods add, which a save keeps by name. A thing's number is its place in its area's list, the
 * disc's first; the mods' are given out at every start, in the order of the mods. Safe to include from game code. Main
 * thread and the game's.
 */
#ifndef PORT_AREA_ROOM_H
#define PORT_AREA_ROOM_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_CREATURES_DISC 64 /* in an area; 48 to 55 are people, 56 to 63 the leaves of doors */
#define PORT_CREATURES_ROOM 256
#define PORT_CREATURE_TYPES_DISC 16
#define PORT_CREATURE_TYPES_ROOM 64
#define PORT_CREATURE_TYPES_ADDED (PORT_CREATURE_TYPES_ROOM - PORT_CREATURE_TYPES_DISC)
#define PORT_CREATURE_SCRIPT_BYTES 0x10000 /* what all an area's kinds can do; the disc's 0x2000 are the first of them */
#define PORT_CREATURE_FILE_BYTES 4800      /* the disc's list of creatures: longer than the 64 that are used */
#define PORT_SOUNDS_DISC 1232
#define PORT_SOUND_BANKS_DISC 322

/* (creatures_load) how many the list at `src`, a section of an area file, has */
int port_creatures_in_file(const void *src);

/* ---- What a save keeps of the things mods add (game/st_area_room.c gives it and takes it back) ---- */

typedef enum { PORT_THING_CREATURE, PORT_THING_KINDS } PortThingKind;
typedef struct {
    PortThingKind kind;
    int area, number;
    int state; /* 1: a creature that is dead or gone. Not 0: a thing as its mod put it there is not kept */
} PortKeptThing;
void port_things_keep_none(void); /* but those of mods that are not on: a save is about to be made */
void port_things_keep(const PortKeptThing *thing);
int port_things_kept(int index, PortKeptThing *out); /* 0: no more */

/* ---- What mods call them ---- */

const char *port_thing_id(PortThingKind kind, int area, int number);         /* "my-mod/guard"; "" the disc's own */
int port_thing_number(PortThingKind kind, int area, const char *id);         /* -1: there is none */
const char *port_creature_type_key(int area, int type);                      /* "my-mod/stone_maid"; "" the disc's own */
const char *port_creature_type_name(int area, int type);                     /* its mod's "name" for it; "" none */

/* ---- The decomp's hooks (kf/lib/port_hook.h; game/st_area_room.c) ---- */

void port_hook_creatures_load(void);            /* the table is about to be filled */
void port_hook_creature_bank_wanted(int type);  /* its sounds are about to take the buffer it shares */
void port_hook_creature_banks_closed(void);     /* the area's are closed: those of the mods' kinds too */
void port_hook_area_kept(int area);             /* the player leaves it, or saves in it */
void port_hook_area_restored(int area);         /* it was loaded, and what had happened in it made so */
/* (game/st_items.c's of the same) */
void port_area_room_save_packed(void);
void port_area_room_save_unpacked(void);

#ifdef __cplusplus
}
#endif

#endif
