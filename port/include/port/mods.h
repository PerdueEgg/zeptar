/* Mods (port/mods/mods.cpp, docs/MODS.md): the folders in <data>/mods, or --mods DIR (--mods none: no mods), applied to
 * the game's disc at start. Main thread. */
#ifndef PORT_MODS_H
#define PORT_MODS_H

#ifdef __cplusplus
extern "C" {
#endif

/* --mods DIR|none: 1 when taken */
int port_mods_parse_option(int argc, char **argv, int *i);
const char *port_mods_usage(void);

/* Reads the mods and puts the files of those that are used on the disc. After port_disc_open, before the game or
 * anything else reads it. A headless run (the tests) has no mods unless --mods names a folder. */
void port_mods_open(int headless);

/* --mod-changes ARCHIVE:MEMBER:FILE:OUT: FILE, made to go in place of a member ("CHR1/M17.T:5:model.bin:0005.delta"),
 * written as its differences from the disc's, for a mod to share (port/mods/delta.hpp). After port_disc_open, without
 * mods. 0 when written; else -1, said on stderr. */
int port_mods_make_changes(const char *what);

/* What is over the disc, as a number: 0 without mods, and the same for the same files whatever the mods are called. An
 * exact save state holds what the game had read, so it loads only with the same (port/platform/savestate.c). */
unsigned long long port_mods_fingerprint(void);

/* A mod's package (NAME.stmod, port/mods/mod_package.hpp) given while the game runs: checked, and put in the mods
 * folder for the next start to install. What to tell the player; good until the next call. */
const char *port_mods_take_package(const char *path);
/* 1 when `path` is named as one */
int port_mods_is_package(const char *path);

/* The mods folder, as this start read it; "" with --mods none */
const char *port_mods_folder(void);

/* The list, for the Mods page: in the order they are applied */
typedef struct {
    const char *id, *name, *version, *author, *description;
    int on;                  /* the player's choice now */
    int used;                /* it was applied at this start */
    int can_use;             /* 0: it is for another game, or cannot be read; `problem` says so */
    const char *problem;     /* why it is not used although it is on, "" when it is or is off */
    const char *replaced_by; /* a later mod whose files are used in place of some of its own, "" none */
} PortMod;
int port_mods_count(void);
/* good until port_mods_set_on */
PortMod port_mods_get(int index);
/* The choice kept in <data>/mods.json, for the next start; 0 when written */
int port_mods_set_on(int index, int on);
/* 1 when a choice differs from what this start used */
int port_mods_restart_needed(void);

#ifdef __cplusplus
}
#endif

#endif
