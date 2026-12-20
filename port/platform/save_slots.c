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

void port_save_slot_folder_of(int slot, char *out, size_t size, const char *sub, int create) {
    char name[64];

    if (create) {
        port_data_folder(out, size, "saves", 1);
    }
    snprintf(name, sizeof name, "saves/slot%02d", slot);
    port_data_folder(out, size, name, create);
    if (sub != NULL && *sub != 0) {
        snprintf(name, sizeof name, "saves/slot%02d/%s", slot, sub);
        port_data_folder(out, size, name, create);
    }
}

void port_save_slot_folder(char *out, size_t size, const char *sub, int create) {
    port_save_slot_folder_of(current, out, size, sub, create);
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

/* slot.ini written: its name (NULL: kept, or the automatic one), created (kept, or now) and last_played (now with
 * played, else kept); 0 when written */
static int slot_ini_write(int slot, const char *new_name, int played) {
    char folder[1000], path[1100], tmp[1110], text[2048] = "", name[256], created[64], last[64], now[64];
    FILE *f;
    size_t n = 0;

    port_save_slot_folder_of(slot, folder, sizeof folder, NULL, 1);
    snprintf(path, sizeof path, "%s/slot.ini", folder);
    if ((f = fopen(path, "r")) != NULL) {
        n = fread(text, 1, sizeof text - 1, f);
        text[n] = 0;
        fclose(f);
    }
    local_time(now, sizeof now, time(NULL));
    ini_value(text, "name", name, sizeof name);
    ini_value(text, "created", created, sizeof created);
    ini_value(text, "last_played", last, sizeof last);
    if (new_name != NULL) {
        snprintf(name, sizeof name, "%s", new_name);
    }
    if (name[0] == 0) {
        snprintf(name, sizeof name, "Slot %d", slot); /* (automatic; renamed from the keyboard on the Load screen) */
    }
    if (created[0] == 0) {
        snprintf(created, sizeof created, "%s", now);
    }
    if (played || last[0] == 0) {
        snprintf(last, sizeof last, "%s", now);
    }
    snprintf(tmp, sizeof tmp, "%s.part", path);
    f = fopen(tmp, "w");
    if (f == NULL || fprintf(f, "# a Zeptar save slot (docs/SAVE_STATES.md, \"Save slots\")\nname = %s\ncreated = %s\n"
                                "last_played = %s\n", name, created, last) < 0) {
        if (f != NULL) {
            fclose(f);
        }
        port_log("[slots] cannot write %s\n", tmp);
        return -1;
    }
    fclose(f);
    remove(path);
    if (rename(tmp, path) != 0) {
        port_log("[slots] cannot replace %s\n", path);
        return -1;
    }
    return 0;
}

void port_save_slot_played(void) {
    slot_ini_write(current, NULL, 1);
}

/* a key of the slot's slot.ini ("" without it) */
static void slot_ini_value(int slot, const char *key, char *out, size_t size) {
    char folder[1000], path[1100], text[2048] = "";
    FILE *f;
    size_t n;

    port_save_slot_folder_of(slot, folder, sizeof folder, NULL, 0);
    snprintf(path, sizeof path, "%s/slot.ini", folder);
    if ((f = fopen(path, "r")) != NULL) {
        n = fread(text, 1, sizeof text - 1, f);
        text[n] = 0;
        fclose(f);
    }
    ini_value(text, key, out, size);
}

void port_save_slot_last_played(int slot, char *out, size_t size) {
    slot_ini_value(slot, "last_played", out, size);
}

void port_save_slot_name(int slot, char *out, size_t size) {
    slot_ini_value(slot, "name", out, size);
    if (out[0] == 0) {
        snprintf(out, size, "Slot %d", slot);
    }
}

int port_save_slot_rename(int slot, const char *name) {
    char clean[64];
    size_t i, k = 0;

    /* one line of printable characters, at most 40 (the file is read line by line; the screens show one line) */
    for (i = 0; name[i] != 0 && k < 40; i++) {
        unsigned char c = (unsigned char)name[i];

        if (c >= 32 && c != 127) {
            clean[k++] = (char)c;
        }
    }
    while (k > 0 && clean[k - 1] == ' ') {
        k--;
    }
    clean[k] = 0;
    i = 0;
    while (clean[i] == ' ') {
        i++;
    }
    port_log("[slots] slot %d renamed: %s\n", slot, clean[i] != 0 ? clean + i : "(the automatic name)");
    return slot_ini_write(slot, clean + i, 0); /* ("" the automatic name, "Slot N") */
}

static int compare_ints(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;

    return x < y ? -1 : x > y;
}

int port_save_slot_list(int *slots, int max) {
    char folder[1000];
    int count = 0;
    PortDirList list;

    port_data_folder(folder, sizeof folder, "saves", 0);
    if (port_dir_open(&list, folder)) {
        const char *name;

        while ((name = port_dir_next(&list)) != NULL) {
            char *end;
            long n;

            if (strncmp(name, "slot", 4) != 0) {
                continue;
            }
            n = strtol(name + 4, &end, 10);
            if (*end == 0 && n >= 1 && n <= PORT_SAVE_SLOT_MAX && end - (name + 4) >= 2 && count < max) {
                slots[count++] = (int)n;
            }
        }
        port_dir_close(&list);
    }
    qsort(slots, (size_t)count, sizeof slots[0], compare_ints);
    return count;
}

/* a folder and what is in it, gone (the save slots' own files only: one level of folders under it) */
static int remove_tree(const char *folder, int depth) {
    PortDirList list;
    const char *name;
    int ok = 1;

    if (port_dir_open(&list, folder)) {
        while ((name = port_dir_next(&list)) != NULL) {
            char path[1100];

            snprintf(path, sizeof path, "%s/%s", folder, name);
            if (remove(path) != 0) {
                ok &= depth > 0 && remove_tree(path, depth - 1);
            }
        }
        port_dir_close(&list);
    }
    return port_dir_remove(folder) && ok;
}

int port_save_slot_delete(int slot) {
    char folder[1000];
    int ok;

    port_save_slot_folder_of(slot, folder, sizeof folder, NULL, 0);
    ok = remove_tree(folder, 2);
    port_log("[slots] slot %d deleted%s: %s\n", slot, ok ? "" : " (not all of it)", folder);
    return ok ? 0 : -1;
}

int port_save_slot_used(int slot) {
    char folder[1000];
    PortDirList list;
    int used = 0;

    port_save_slot_folder_of(slot, folder, sizeof folder, NULL, 0);
    if (port_dir_open(&list, folder)) {
        used = 1;
        port_dir_close(&list);
    }
    return used;
}

int port_save_slot_first_empty(void) {
    int slot;

    for (slot = 1; slot < PORT_SAVE_SLOT_MAX && port_save_slot_used(slot); slot++) {
    }
    return slot;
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

void port_save_slot_make_current(int slot) {
    char text[16];

    if (slot == current) {
        return;
    }
    snprintf(text, sizeof text, "%d", slot);
    if (render_set_option("current_slot", text) == 0) {
        render_settings_save();
    }
    port_log("[saves] slot %d is the current slot\n", current);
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
