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
    int has_start; /* whether it says where one comes into it: */
    int start[3];  /* where the feet are, in the game's units */
    int heading;   /* 4096 to a turn */
} PortAddedArea;
void port_areas_add(const PortAddedArea *area);
/* NULL: it is not one of the mods' */
const PortAddedArea *port_areas_added(int area);

#ifdef __cplusplus
}
#endif

#endif
