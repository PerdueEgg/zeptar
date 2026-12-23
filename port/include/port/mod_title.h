/* What is seen and heard before the game begins as a mod has it (title.json: docs/MODS.md "The title"; read by port/mods/mods.cpp).
 * Main thread and the game's; it does not change after port_mods_open. */
#ifndef PORT_MOD_TITLE_H
#define PORT_MOD_TITLE_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_TITLE_WIDTH 320
#define PORT_TITLE_HEIGHT 240

typedef struct {
    const unsigned short *picture; /* PORT_TITLE_WIDTH * PORT_TITLE_HEIGHT pixels of 15 bits; NULL: the disc's */
    const char *music;             /* "my-mod/music/title.ogg"; NULL: the disc's */
    float loudness;                /* of the music, 1 as the file has it */
    int skips_logos;               /* the movies and logos before the title */
    int skips_opening;             /* the text after New Game */
    int skips_ending;              /* the movie and the names after the end */
} PortModTitle;

/* Never NULL. Where several mods have a title.json, the last mod's */
const PortModTitle *port_mod_title(void);

/* The title is on the screen: its music, if a mod has some (port/scripts/mod_sounds.cpp) */
void port_mod_title_music_begin(void);
void port_mod_title_music_end(void);

#ifdef __cplusplus
}
#endif

#endif
