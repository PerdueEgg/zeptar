/* Pictures the mods keep on the screen during play (port/scripts/screen_pictures.cpp): a HUD of a mod's own, a map, a page. Drawn with the
 * mods' texts and under them, in every renderer; shown when those are (port/screen_texts.h). The game's thread.
 * Safe to include from game-side code: no host headers, no `long`. */
#ifndef PORT_SCREEN_PICTURES_H
#define PORT_SCREEN_PICTURES_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_SCREEN_PICTURES 64 /* at most, for all mods together */
#define PORT_SCREEN_PICTURE_WHOLE 1000

typedef struct {
    int across, down; /* thousandths of the 4:3 screen: its left edge is at the left at 0, its right edge at the right at 1000 */
    int height;       /* thousandths of the screen's */
    int part;         /* thousandths of its width, from the left, that are shown */
} PortPicturePlace;

/* The mod's picture of that key, new or in place of the one before. `file`: a PNG in the mod's folder. NULL, or why it cannot be */
const char *port_screen_picture_set(const char *mod, const char *key, const char *file, const PortPicturePlace *place);
void port_screen_picture_remove(const char *mod, const char *key);
/* Another game was begun or loaded: no pictures, and the game's HUD again */
void port_screen_pictures_clear(void);

/* How many there are, and a number that is another after each change of them */
int port_screen_pictures_count(void);
unsigned int port_screen_pictures_change(void);
/* All of them blended over rows of w x h RGBA8 that fill the 4:3 screen, the first shown lowest. What was see-through there (alpha 0)
 * and gets a picture has its alpha afterwards */
void port_screen_pictures_draw(unsigned char *rgba, int w, int h);

/* The game's own HUD */
void port_hud_show(int shown);
/* KF_PORT_SKIP(hud_records) (hud_draw_records): 1 while a mod has it hidden */
int port_skip_hud_records(void);

#ifdef __cplusplus
}
#endif

#endif
