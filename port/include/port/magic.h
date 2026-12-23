/* Magic the mods add to the player's (port/mods/new_magic.cpp, docs/MODS.md "New magic"): what the game's code asks of a
 * magic's number (port/override/kf/lib/port_magic.h, game/st_magic.c).
 *
 * The player's magic on the disc is 0 to 17, which is also the kind of effect it casts, a byte. A mod's has a name,
 * "my-mod/frost", and a number given at each start, from PORT_MAGIC_FIRST up without a gap. It is a copy of one of the
 * disc's, its "like", whose kind it casts; its definition, texts, pictures, model and sounds may be its own. Main thread and
 * the game's; nothing here changes after port_mods_open. Safe to include from game code. */
#ifndef PORT_MAGIC_H
#define PORT_MAGIC_H

#include <port/items.h>

#ifdef __cplusplus
extern "C" {
#endif

struct StEffect;

#define PORT_MAGIC_DISC 18   /* the player's on the disc are 0 to 17, six of which have no name */
#define PORT_MAGIC_FIRST 256 /* (past every kind of effect) */
#define PORT_MAGIC_ROOM 512  /* numbers are below this */
#define PORT_MAGIC_OF_RING 12 /* the most one ring gives: the cells of the status screen's grid */

/* One past the last number there is: PORT_MAGIC_DISC without mods' magic */
int port_magic_limit(void);
/* 1 for a mod's magic. Any number may be asked about, 0xFFFF (none) as well */
int port_magic_is_new(int magic);
/* The disc's magic it is a copy of; the number itself for any other */
int port_magic_like(int magic);
/* 1: what flies is a model of the mod's own, which is made to point ahead */
int port_magic_has_own_shot(int magic);

/* "my-mod/frost"; NULL for the disc's */
const char *port_magic_key(int magic);
/* Its number, -1 there is none. A whole number in the text is that number, when there is such magic. */
int port_magic_number(const char *key);

typedef enum {
    PORT_MAGIC_MODEL,    /* COM\FDAT.T: the models of what is cast */
    PORT_MAGIC_PICTURES, /* COM\FDAT.T: their pictures */
    PORT_MAGIC_SOUNDS,   /* COM\FDAT.T: a bank of sounds */
    PORT_MAGIC_WORDS,    /* COM\EQUIP.T: the words about it on the status screen */
    PORT_MAGIC_ICON,     /* COM\EQUIP.T: its picture there, in its slot and the grid */
    PORT_MAGIC_FILES
} PortMagicFile;
/* The number of that file in its archive */
int port_magic_file(int magic, PortMagicFile file);
/* The text as the game draws it, codes of that font up to 0xFFFF; NULL: it is its like's */
const unsigned short *port_magic_text(int magic, PortItemText text, PortItemFont font);

/* The mods' magic that a ring gives beside the disc's, whose bits the game has: into `out`, how many (at most PORT_MAGIC_OF_RING) */
int port_magic_of_ring(int ring, unsigned short *out);

/* ---- What was cast (game/st_magic.c) ---- */

/* The number of the magic in a hand (0 right, 1 left), 0xFFFF none */
int st_magic_in_hand(int hand);
/* That of what an effect came of, for one that is itself what was cast; else its kind */
int st_magic_of_effect(const struct StEffect *e);

#ifdef __cplusplus
}
#endif

#endif
