#ifndef ST_AREA_LIGHT_H
#define ST_AREA_LIGHT_H

#include <port/savestate.h>

/* Each frame of play, and when an area is loaded: the lights as the mods have them where the player is in `area` */
void st_area_light_frame(int area);
/* (port_overlay_state) */
void st_area_light_state(PortStateIo *io);

#endif
