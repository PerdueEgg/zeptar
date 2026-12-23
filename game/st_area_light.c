/*
 * The light of the area as a mod has it (port/include/port/area_light.h): shares of the game's own lights, by where the player is.
 */
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/core/data.h>
#include <game/world/lighting.h>
#include <port/area_light.h>

#include "st_area_light.h"

#define AREA_LIGHTS 19 /* of lighting.light: those lighting_select picks from */

static int is_changed;

static int part_of(int value, int percent, int most) {
    int now = value * percent / 100;

    return now > most ? most : now;
}

/* The game fills its lights from its defaults again now and then (player_status.c), so this is done every frame */
void st_area_light_frame(int area) {
    const int position[3] = {viewer.position.vx, viewer.position.vy, viewer.position.vz};
    const int was_changed = is_changed;
    PortLit lit;
    int i, colour, lamp;

    is_changed = port_area_lit(area, position, &lit);
    if (!is_changed && !was_changed) {
        return;
    }
    for (i = 0; i < AREA_LIGHTS; i++) {
        const StLightInit *from = &lighting_defaults[i];
        StLight *to = &lighting.light[i];

        for (colour = 0; colour < 3; colour++) {
            for (lamp = 0; lamp < 3; lamp++) {
                to->color.m[colour][lamp] = (s16)part_of(from->color.m[colour][lamp], lit.percent[colour], 0x7fff);
            }
        }
        to->back.r = (u8)part_of(from->back.r, lit.percent[0], 255);
        to->back.g = (u8)part_of(from->back.g, lit.percent[1], 255);
        to->back.b = (u8)part_of(from->back.b, lit.percent[2], 255);
        to->depth_cue_near = (s16)part_of(from->depth_cue_near, lit.sight_percent, 0x7fff);
        to->depth_cue_far = (s16)part_of(from->depth_cue_far, lit.sight_percent, 0x7fff);
    }
}

void st_area_light_state(PortStateIo *io) {
    PORT_STATE(io, is_changed);
}
