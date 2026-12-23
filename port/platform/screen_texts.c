#include <port/screen_texts.h>

#include <stdio.h>
#include <string.h>

#define SHOWN_VBLANKS 12 /* a frame of play is 3, and may be late */

static PortScreenText texts[PORT_SCREEN_TEXTS];
static int text_count;
static unsigned int play_vblank;
static int played;

static int limited(int thousandths) {
    return thousandths < 0 ? 0 : thousandths > PORT_SCREEN_TEXT_WHOLE ? PORT_SCREEN_TEXT_WHOLE : thousandths;
}

static int place_of(const char *mod, const char *key) {
    int i;

    for (i = 0; i < text_count; i++) {
        if (strcmp(texts[i].mod, mod) == 0 && strcmp(texts[i].key, key) == 0) {
            return i;
        }
    }
    return -1;
}

int port_screen_text_set(const char *mod, const char *key, const char *text, int across, int down) {
    int at = place_of(mod, key);

    if (*text == 0) {
        if (at >= 0) {
            text_count--;
            memmove(&texts[at], &texts[at + 1], (size_t)(text_count - at) * sizeof texts[0]);
        }
        return 1;
    }
    if (at < 0) {
        if (text_count == PORT_SCREEN_TEXTS || strlen(mod) >= sizeof texts[0].mod || strlen(key) >= sizeof texts[0].key) {
            return 0;
        }
        at = text_count++;
        snprintf(texts[at].mod, sizeof texts[at].mod, "%s", mod);
        snprintf(texts[at].key, sizeof texts[at].key, "%s", key);
    }
    snprintf(texts[at].text, sizeof texts[at].text, "%s", text);
    texts[at].across = limited(across);
    texts[at].down = limited(down);
    return 1;
}

void port_screen_texts_clear(void) {
    text_count = 0;
}

void port_screen_texts_in_play(unsigned int vblank) {
    play_vblank = vblank;
    played = 1;
}

int port_screen_texts_in_view(unsigned int vblank) {
    return played && vblank - play_vblank <= SHOWN_VBLANKS;
}

const PortScreenText *port_screen_texts_shown(unsigned int vblank, int *count) {
    *count = port_screen_texts_in_view(vblank) ? text_count : 0;
    return texts;
}
