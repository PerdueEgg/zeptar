/* Is it the disc the game plays, and the disc remembered for the next start (port/include/port/disc_check.h) */
#include <port/disc_check.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <port/disc.h>

#include "data_dir.h"

static void say(char *why, size_t why_size, const char *text) {
    if (why != NULL && why_size > 0) {
        snprintf(why, why_size, "%s", text);
    }
}

static int ends_with(const char *text, const char *end) {
    size_t n = strlen(text), m = strlen(end);
    size_t i;

    if (n < m) {
        return 0;
    }
    for (i = 0; i < m; i++) {
        if (tolower((unsigned char)text[n - m + i]) != tolower((unsigned char)end[i])) {
            return 0;
        }
    }
    return 1;
}

int port_disc_boot_program(const char *cnf, size_t size, char *out, size_t out_size) {
    size_t at = 0;

    /* "BOOT = cdrom:\SLUS_008.63;1": the program after "cdrom:" and its backslashes, up to ';' or the line's end */
    while (at < size) {
        size_t line_end = at;
        size_t i;

        while (line_end < size && cnf[line_end] != '\n' && cnf[line_end] != '\r') {
            line_end++;
        }
        for (i = at; i + 4 <= line_end && (cnf[i] == ' ' || cnf[i] == '\t'); i++) {
        }
        if (i + 4 <= line_end && strncmp(cnf + i, "BOOT", 4) == 0) {
            size_t p;

            for (p = i + 4; p + 6 <= line_end; p++) {
                if (strncmp(cnf + p, "cdrom:", 6) == 0) {
                    size_t start = p + 6, end, n;

                    while (start < line_end && (cnf[start] == '\\' || cnf[start] == '/')) {
                        start++;
                    }
                    for (end = start; end < line_end && cnf[end] != ';' && cnf[end] != ' '; end++) {
                    }
                    n = end - start;
                    if (n == 0 || n + 1 > out_size) {
                        return -1;
                    }
                    memcpy(out, cnf + start, n);
                    out[n] = '\0';
                    return 0;
                }
            }
        }
        at = line_end + 1;
    }
    return -1;
}

/* a file's first 2048 bytes (SYSTEM.CNF is a few dozen), 0 on success */
static int read_small_file(const char *name, char *out, size_t *size) {
    unsigned int lba, bytes;
    unsigned char raw[2340];

    if (port_disc_find(name, &lba, &bytes) != 0 || port_disc_read_raw(lba, raw) != 0) {
        return -1;
    }
    if (bytes > 2048) {
        bytes = 2048;
    }
    memcpy(out, raw + 12, bytes);
    *size = bytes;
    return 0;
}

/* "SLUS_008.63" as a disc's label writes it: "SLUS-00863" */
static void serial_text(const char *program, char *out, size_t size) {
    size_t n = 0;

    for (; *program != '\0' && n + 1 < size; program++) {
        if (*program == '_') {
            out[n++] = '-';
        } else if (*program != '.') {
            out[n++] = *program;
        }
    }
    out[n] = '\0';
}

int port_disc_check(const char *path, char *why, size_t why_size) {
    char cnf[2048];
    char program[64], serial[64], text[256];
    size_t size = 0;
    unsigned int lba, bytes;
    FILE *f;

    if (path == NULL || *path == '\0') {
        say(why, why_size, "No disc was given.");
        return -1;
    }
    if (ends_with(path, ".chd")) {
        say(why, why_size, "Zeptar cannot read a .chd yet. Use the disc as a .cue with its .bin "
                           "(chdman extractcd makes them from the .chd).");
        return -1;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        say(why, why_size, "That file cannot be opened. Is it still there?");
        return -1;
    }
    fclose(f);
    if (port_disc_open(path) != 0) {
        say(why, why_size, ends_with(path, ".cue")
                               ? "The .bin this .cue names cannot be opened. Keep the .cue beside its .bin."
                               : "That is not a disc image Zeptar can read: a .cue with its .bin, a .bin or an .iso.");
        return -1;
    }
    if (read_small_file("\\SYSTEM.CNF;1", cnf, &size) != 0) {
        say(why, why_size, "That disc has no SYSTEM.CNF, so it is not a PlayStation game disc.");
        return -1;
    }
    if (port_disc_boot_program(cnf, size, program, sizeof program) != 0) {
        say(why, why_size, "That disc's SYSTEM.CNF names no program, so it is not a PlayStation game disc.");
        return -1;
    }
    if (strcmp(program, PORT_DISC_BOOT_PROGRAM) != 0) {
        serial_text(program, serial, sizeof serial);
        snprintf(text, sizeof text,
                 "That disc is %s, not the one Zeptar plays: it needs Shadow Tower for North America (SLUS-00863).",
                 serial);
        say(why, why_size, text);
        return -1;
    }
    if (port_disc_find("\\ST\\COM\\FDAT.T", &lba, &bytes) != 0 || bytes == 0) {
        say(why, why_size, "That disc has no ST\\COM\\FDAT.T: the image is not the whole disc.");
        return -1;
    }
    say(why, why_size, "");
    return 0;
}

static void remembered_file(char *out, size_t size, int create) {
    size_t n;

    port_data_folder(out, size - 16, NULL, create);
    n = strlen(out);
    snprintf(out + n, size - n, "/disc.txt");
}

int port_disc_remembered(char *out, size_t size) {
    char file[1100];
    FILE *f;
    size_t n;

    remembered_file(file, sizeof file, 0);
    f = fopen(file, "rb");
    if (f == NULL) {
        return -1;
    }
    n = fread(out, 1, size - 1, f);
    fclose(f);
    out[n] = '\0';
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r')) {
        out[--n] = '\0';
    }
    return n > 0 ? 0 : -1;
}

int port_disc_remember(const char *path) {
    char file[1100];
    FILE *f;
    int ok;

    remembered_file(file, sizeof file, 1);
    f = fopen(file, "wb");
    if (f == NULL) {
        return -1;
    }
    ok = fprintf(f, "%s\n", path) > 0;
    return fclose(f) == 0 && ok ? 0 : -1;
}
