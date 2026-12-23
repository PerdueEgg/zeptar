/*
 * The areas there are to be in: the disc's (one for each of its map overlays) and those the mods add. An area number
 * that is neither has no map: loading it would end the program. Safe to include from game code. Main thread.
 */
#ifndef PORT_AREAS_H
#define PORT_AREAS_H

#ifdef __cplusplus
extern "C" {
#endif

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
