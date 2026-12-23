/*
 * The areas there are to be in: the disc's (one for each of its map overlays) and those the mods add. An area number
 * that is neither has no map: loading it would end the program. Safe to include from game code. Main thread.
 */
#ifndef PORT_AREAS_H
#define PORT_AREAS_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_AREAS_DISC 48   /* the disc's numbers; a mod can also add those of them it has no area for */
#define PORT_AREAS_FIRST 100 /* of the areas mods add by name, whose numbers are given out at every start */
#define PORT_AREAS_ROOM 252  /* one past the last; (99 and 255 mean something else to the game) */

int port_areas_count(void);
int port_areas_at(int index); /* 0 <= index < port_areas_count(): the disc's first, in their order */
int port_areas_has(int area);

/* An area of the mods' (port/mods/mods.cpp, before the game starts) */
typedef struct {
    int area;
    int light;     /* its lighting.area_mode */
    int light_percent[3]; /* of that light's red, green and blue: 100 as it is */
    int sight_percent;    /* of how far one sees in it */
    int has_start; /* whether it says where one comes into it: */
    int start[3];  /* where the feet are, in the game's units */
    int heading;   /* 4096 to a turn */
} PortAddedArea;
void port_areas_add(const PortAddedArea *area);
/* NULL: it is not one of the mods' */
const PortAddedArea *port_areas_added(int area);

/* ---- Areas with a name (port/mods/new_areas.cpp) ---- */

const char *port_area_key(int area);                 /* "my-mod/sunken_hall"; "" an area that only has a number */
int port_area_number(const char *name);              /* "17" too; -1: there is none */
const unsigned short *port_area_letters(int area);   /* its title in the codes the menus draw; NULL: as port_area_key's "" */

/* What a save keeps of one, by name (game/st_new_areas.c gives it and takes it back) */
#define PORT_AREA_BITS 27
typedef struct {
    int area;
    int visited;
    unsigned bits[PORT_AREA_BITS]; /* game_progress's words for it, one list after another */
} PortKeptArea;
void port_areas_keep_none(void); /* but those of mods that are not on: a save is about to be made */
void port_areas_keep(const PortKeptArea *area);
int port_areas_kept(int index, PortKeptArea *out); /* 0: no more */
void port_new_areas_save_packed(void);  /* (of game/st_items.c's hooks) */
void port_new_areas_save_unpacked(void);
void port_new_areas_light(void); /* before a game begins in one of them: the light each has */
/* The number now of the area that had `number` in the save that was loaded (or in the one whose mods' part is `text`); -1:
 * there is no such area now. The disc's keep theirs. */
int port_area_from_save(int number);
int port_area_in_text(const char *text, int number);

/* Where the models of its creatures are: "CHR1\\M17.T", "CHRX\\M64.T" for one with a name. The end is written too. */
#define PORT_AREA_ARCHIVE_BYTES 11
void port_area_archive(int area, char *name);
void port_hook_area_archive_named(char *name, int area); /* (the decomp's, area_load.c: `name` is the disc's for it) */

/* What an area's own code does, in parts a mod can switch off (docs/MODS.md "events_off"); before the game starts */
enum {
    PORT_AREA_ARRIVAL = 1 << 0,   /* once, when it is loaded */
    PORT_AREA_FRAME = 1 << 1,     /* every frame */
    PORT_AREA_EXAMINE = 1 << 2,   /* the player examines something */
    PORT_AREA_ITEMS = 1 << 3,     /* an item is picked up or used */
    PORT_AREA_OBJECTS = 1 << 4,   /* kinds of object only it has */
    PORT_AREA_DEATH = 1 << 5,     /* the player dies */
    PORT_AREA_CREATURES = 1 << 6  /* rules of its own for creatures; off: they do as in any area */
};
void port_areas_switch_off(int area, unsigned parts); /* besides those that are off already */
unsigned port_areas_switched_off(int area);

#ifdef __cplusplus
}
#endif

#endif
