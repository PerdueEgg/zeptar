/*
 * The setup's hidden run (port/platform/setup_preview_child.h), its game side (game/st_setup_preview.c).
 *
 * Safe to include from game-side code: no host headers, no `long`.
 */
#ifndef PORT_SETUP_PREVIEW_H
#define PORT_SETUP_PREVIEW_H

/* the player put at that viewer.position, looking along that viewer.view_rot, for the next tick */
void st_setup_preview_hold(const int position[3], const int rotation[3]);

#endif
