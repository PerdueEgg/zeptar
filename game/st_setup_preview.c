/* The setup's hidden run, the game's side (port/include/port/setup_preview.h). Only that run calls it: a process of
 * its own whose game is thrown away. */
#include <kf/lib/types.h>
#include <sys/types.h>
#include <LIBGTE.H>
#include <game/core/data.h>
#include <game/player/player.h>
#include <game/world/vis.h>
#include <port/setup_preview.h>

void st_setup_preview_hold(const int position[3], const int rotation[3]) {
    viewer.position.vx = position[0];
    viewer.position.vy = position[1];
    viewer.position.vz = position[2];
    viewer.view_rot.vx = rotation[0];
    viewer.view_rot.vy = rotation[1];
    viewer.view_rot.vz = rotation[2];
}
