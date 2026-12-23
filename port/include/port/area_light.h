/* How a mod lights an area (docs/MODS.md "Light"): shares of what the game has, one for the whole area and others for places in it.
 * Set before the game starts; then any thread. Safe to include from game code. */
#ifndef PORT_AREA_LIGHT_H
#define PORT_AREA_LIGHT_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int percent[3];    /* of the light's red, green and blue: 100 as the game has it */
    int sight_percent; /* of how far one sees */
} PortLit;

/* How it is lit where the player is, in the game's units; 0: as the game has it, and `out` says so */
int port_area_lit(int area, const int position[3], PortLit *out);

#ifdef __cplusplus
}
#endif

#endif
