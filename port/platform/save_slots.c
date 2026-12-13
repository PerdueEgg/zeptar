/*
 * The save slots (docs/SAVE_STATES.md, "Save slots"): one folder per playthrough, <data>/saves/slotNN/, holding
 * slot.ini (its name, when it was created and last played) and quick/, the quick-save ring (port/platform/quicksave.c).
 * F2 and F4 save and load in the current slot, which the settings file remembers (current_slot); a first start is in
 * slot 1. --save-slot N changes it (and remembers it) until the screens that choose a slot exist.
 *
 * A slot's folder is made by its first save: a slot nothing was saved in has none.
 */
#include "save_slots.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <port/host.h>

#include "data_dir.h"
#include "../render/render.h"

static int current = PORT_SAVE_SLOT_DEFAULT;
static const char *wanted; /* --save-slot's */

int port_save_slot(void) {
    return current;
}

int port_save_slot_set(int slot) {
    if (slot < 1 || slot > PORT_SAVE_SLOT_MAX) {
        return -1;
    }
    current = slot;
    return 0;
}

void port_save_slot_folder(char *out, size_t size, const char *sub, int create) {
    char name[64];

    if (create) {
        port_data_folder(out, size, "saves", 1);
    }
    snprintf(name, sizeof name, "saves/slot%02d", current);
    port_data_folder(out, size, name, create);
    if (sub != NULL && *sub != 0) {
        snprintf(name, sizeof name, "saves/slot%02d/%s", current, sub);
        port_data_folder(out, size, name, create);
    }
}

static void local_time(char *out, size_t size, time_t t) {
    struct tm *tm = localtime(&t);

    if (tm == NULL || strftime(out, size, "%Y-%m-%d %H:%M:%S", tm) == 0) {
        snprintf(out, size, "%lld", (long long)t);
    }
}

/* key's value in slot.ini's text into out ("" without) */
static void ini_value(const char *text, const char *key, char *out, size_t size) {
    const char *p = text;
    size_t k = strlen(key);

    out[0] = 0;
    while (p != NULL && *p != 0) {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (strncmp(p, key, k) == 0) {
            const char *v = p + k;

            while (*v == ' ' || *v == '\t') {
                v++;
            }
            if (*v == '=') {
                size_t n;

                v++;
                while (*v == ' ' || *v == '\t') {
                    v++;
                }
                n = strcspn(v, "\r\n");
                while (n > 0 && (v[n - 1] == ' ' || v[n - 1] == '\t')) {
                    n--;
                }
                snprintf(out, size, "%.*s", (int)n, v);
                return;
            }
        }
        p = strchr(p, '\n');
        p = p != NULL ? p + 1 : NULL;
    }
}

void port_save_slot_played(void) {
    char folder[1000], path[1100], tmp[1110], text[2048] = "", name[256], created[64], now[64];
    FILE *f;
    size_t n = 0;

    port_save_slot_folder(folder, sizeof folder, NULL, 1);
    snprintf(path, sizeof path, "%s/slot.ini", folder);
    if ((f = fopen(path, "r")) != NULL) {
        n = fread(text, 1, sizeof text - 1, f);
        text[n] = 0;
        fclose(f);
    }
    local_time(now, sizeof now, time(NULL));
    ini_value(text, "name", name, sizeof name);
    ini_value(text, "created", created, sizeof created);
    if (name[0] == 0) {
        snprintf(name, sizeof name, "Slot %d", current); /* (automatic; renamed from the keyboard later) */
    }
    if (created[0] == 0) {
        snprintf(created, sizeof created, "%s", now);
    }
    snprintf(tmp, sizeof tmp, "%s.part", path);
    f = fopen(tmp, "w");
    if (f == NULL || fprintf(f, "# a Zeptar save slot (docs/SAVE_STATES.md, \"Save slots\")\nname = %s\ncreated = %s\n"
                                "last_played = %s\n", name, created, now) < 0) {
        if (f != NULL) {
            fclose(f);
        }
        port_log("[slots] cannot write %s\n", tmp);
        return;
    }
    fclose(f);
    remove(path);
    if (rename(tmp, path) != 0) {
        port_log("[slots] cannot replace %s\n", path);
    }
}

int port_save_slot_parse_option(int argc, char **argv, int *i) {
    if (strcmp(argv[*i], "--save-slot") != 0 || *i + 1 >= argc) {
        return 0;
    }
    wanted = argv[++*i];
    {
        char *end;
        long n = strtol(wanted, &end, 10);

        if (*wanted == 0 || *end != 0 || n < 1 || n > PORT_SAVE_SLOT_MAX) {
            fprintf(stderr, "--save-slot wants a slot 1..%d, not %s\n", PORT_SAVE_SLOT_MAX, wanted);
            exit(1);
        }
    }
    return 1;
}

void port_save_slot_options_done(void) {
    char folder[1000];

    if (wanted != NULL && render_set_option("current_slot", wanted) == 0) {
        render_settings_save(); /* (remembered, as a choice on the screens will be; no settings file: nothing) */
    }
    port_save_slot_folder(folder, sizeof folder, NULL, 0);
    port_log("[slots] slot %d: %s\n", current, folder);
}

const char *port_save_slot_usage(void) {
    return "  --save-slot N     play in save slot N (1..9999: <data>/saves/slotNN, F2/F4's quick saves); remembered in\n"
           "                    the settings file, as current_slot\n";
}
