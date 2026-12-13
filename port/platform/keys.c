/*
 * The save, load and teleport keys (docs/SAVE_STATES.md): the window's
 * (port/platform/platform_sdl.c) and --press's, which presses them at given vblanks so that the
 * tests go through the same path headless.
 */
#include "keys.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <port/host.h>
#include <port/quicksave.h>

#include "saves.h"

#define MAX_PRESSES 32

typedef struct {
    unsigned int vblank;
    int key, shift;
} Press;

static Press presses[MAX_PRESSES];
static int press_count, press_next;

void port_key(int key, int shift) {
    if (port_saves_screen() != 0) {
        port_log("[keys] F%d: not while the %s screen is open\n", key,
            port_saves_screen() == PORT_SAVES_SCREEN_SAVE ? "Save" : "Load");
        return; /* (as during the card screen: the game is inside it) */
    }
    switch (key) {
    case PORT_KEY_F2:
        port_quick_request_save(); /* the quick save and the exact state beside it (port/platform/quicksave.c) */
        break;
    case PORT_KEY_F4:
        port_quick_request_load(); /* the newest: its exact state when this build made it with it, else the quick save */
        break;
    case PORT_KEY_F9:
        port_teleport_cycle(shift ? -1 : 1);
        break;
    case PORT_KEY_F10:
        port_teleport_go();
        break;
    default:
        break;
    }
}

void port_keys_vblank(void) {
    while (press_next < press_count && presses[press_next].vblank <= port_vblank_count) {
        port_log("[keys] F%d%s at vblank %u\n", presses[press_next].key, presses[press_next].shift ? " (shift)" : "",
            port_vblank_count);
        port_key(presses[press_next].key, presses[press_next].shift);
        press_next++;
    }
}

static int compare_presses(const void *a, const void *b) {
    const Press *x = a, *y = b;

    return x->vblank < y->vblank ? -1 : x->vblank > y->vblank;
}

/* --press VBLANK:KEY[,...]: KEY F1..F12 (S-F9 with shift); those without a use here do nothing (the tests show that
 * F6, the slot key until 2026-12-12, is gone) */
int port_keys_parse_option(int argc, char **argv, int *i) {
    char *text, *item;

    if (strcmp(argv[*i], "--press") != 0 || *i + 1 >= argc) {
        return 0;
    }
    text = argv[++*i];
    for (item = strtok(text, ","); item != NULL; item = strtok(NULL, ",")) {
        char *end;
        unsigned long vblank = strtoul(item, &end, 10);
        int shift = 0, key;

        if (end == item || *end != ':' || press_count == MAX_PRESSES) {
            fprintf(stderr, "--press wants VBLANK:KEY[,...] (at most %d), not %s\n", MAX_PRESSES, item);
            exit(1);
        }
        end++;
        if (strncmp(end, "S-", 2) == 0) {
            shift = 1;
            end += 2;
        }
        key = (end[0] == 'F' || end[0] == 'f') ? atoi(end + 1) : 0;
        if (key < 1 || key > 12) {
            fprintf(stderr, "--press: no key %s (F1..F12; F2, F4, F9, F10 do something)\n", end);
            exit(1);
        }
        presses[press_count].vblank = (unsigned int)vblank;
        presses[press_count].key = key;
        presses[press_count].shift = shift;
        press_count++;
    }
    qsort(presses, (size_t)press_count, sizeof(presses[0]), compare_presses);
    return 1;
}

const char *port_keys_usage(void) {
    return "  --press VBLANK:KEY[,...]  press a save, load or teleport key at that vblank (F2 F4 F9 F10, S-F9 with\n"
           "                    shift; tests, headless)\n";
}
