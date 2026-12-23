/* Texts the mods keep on the picture during play (port/platform/screen_texts.c): a timer, a count. Drawn by the on-screen line's
 * code (port/platform/osd.c), so in every renderer. Hidden while the game shows a menu of its own or loads. The game's thread.
 * Safe to include from game-side code: no host headers, no `long`. */
#ifndef PORT_SCREEN_TEXTS_H
#define PORT_SCREEN_TEXTS_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_SCREEN_TEXTS 32 /* at most, for all mods together */
#define PORT_SCREEN_TEXT_WHOLE 1000

typedef struct {
    char mod[64], key[48], text[128];
    int across, down; /* thousandths of the picture: 0, 0 its top left corner; the text's own left, middle or right goes there
                         as `across` does (1000: it ends at the right edge) */
} PortScreenText;

/* The mod's text of that key, new or in place of the one before; "" takes it away. 0 when there are too many already or a name
 * is too long. A text is cut off at 127 bytes. */
int port_screen_text_set(const char *mod, const char *key, const char *text, int across, int down);
/* Another game was begun or loaded */
void port_screen_texts_clear(void);
/* A frame of play at that vblank: they show until a few vblanks later */
void port_screen_texts_in_play(unsigned int vblank);
/* 1 while they show, and the mods' pictures (port/screen_pictures.h) */
int port_screen_texts_in_view(unsigned int vblank);
/* Those to draw at that vblank */
const PortScreenText *port_screen_texts_shown(unsigned int vblank, int *count);

#ifdef __cplusplus
}
#endif

#endif
