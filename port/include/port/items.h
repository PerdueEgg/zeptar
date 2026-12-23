/* Kinds of item the mods add to the disc's 314 (port/mods/new_items.cpp, docs/MODS.md "New items"): what the game's code
 * asks of an item's number (port/override/kf/lib/port_items.h), and what of theirs a save keeps, by name.
 *
 * A mod's item has a name, "my-mod/moon_blade", and a number given at each start, from PORT_ITEMS_FIRST up without a gap.
 * It is a copy of one of the disc's, its "like", and behaves as that one does. Main thread and the game's; the kinds do not
 * change after port_mods_open. Safe to include from game code. */
#ifndef PORT_ITEMS_H
#define PORT_ITEMS_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_ITEMS_DISC 314   /* the disc's are 0 to 313 */
#define PORT_ITEMS_FIRST 320  /* (a save's image has a bit for each number below) */
#define PORT_ITEMS_ROOM 4096  /* numbers are below this, and so are those of their models */
#define PORT_ITEM_NO_PICTURE 0xFF /* the icon of an item the menus do not show */

/* One past the last number there is: PORT_ITEMS_DISC without mods' items */
int port_items_limit(void);
/* 1 for a mod's item */
int port_item_is_new(int item);
/* The disc's item it is a copy of; the number itself for any other */
int port_item_like(int item);
/* 1: worn or wielded, and collected once in a game. Any number may be asked about, 0xFFFF (none) as well */
int port_item_is_gear(int item);

/* "my-mod/moon_blade"; NULL for the disc's */
const char *port_item_key(int item);
/* Its number, -1 there is none. A whole number in the text is that number, when there is such an item. */
int port_item_number(const char *key);

/* The durability of one that was never used */
int port_item_durability(int item);

/* The number of its model (COM\ITEM.T) and of its pictures (COM\ICON.T). `own`: the byte in the game's record, which is
 * what the disc's items go by. */
int port_item_model(int item, int own);
int port_item_icon(int item, int own);
/* Where the three files of an item of equipment are in COM\EQUIP.T, a third of the first one's number: the words and the
 * picture of the equip info page, and the picture in its slot. `first`: what the game adds to an item's number for its kind */
int port_item_equip_picture(int item, int first);
/* The place in video memory an item model's picture is loaded to, of the disc's 16 for an area; *next: how many are taken.
 * A model whose picture the port keeps itself takes none. Past the last they are shared, and pictures get mixed up. */
int port_item_picture_slot(int model, int *next);
/* Its picture for the use page: how many bytes, then a TIM file, as that page's own lie; NULL: it is its like's */
const unsigned int *port_item_use_picture(int item);

typedef enum { PORT_ITEM_NAME, PORT_ITEM_DESCRIPTION, PORT_ITEM_TEXTS } PortItemText;
typedef enum { PORT_ITEM_FONT_SMALL, PORT_ITEM_FONT_WIDE, PORT_ITEM_FONTS } PortItemFont; /* STAT.T members 3 and 4 */
/* The text as the game draws it, codes of that font up to 0xFFFF; NULL: it is its like's */
const unsigned short *port_item_text(int item, PortItemText text, PortItemFont font);
/* A ring's word of spells (bit n: magic n); NULL: it is its like's */
const unsigned int *port_item_spells(int item);

/* ---- In a save: the image has room for the disc's items only, so the mods' lie beside it, by their names ---- */
typedef enum {
    PORT_KEPT_CARRIED, /* how many, 1 in the bag, durability, 1 collected, 1 placed */
    PORT_KEPT_WORN,    /* the equipment's slot */
    PORT_KEPT_GROUND,  /* 0 dropped by a creature or 1 by the player, block, position x y z, rotation x y z, state, area */
    PORT_KEPT_SHOP,    /* the shop's place, how many it has */
    PORT_KEPT_MAGIC,   /* `item` is magic (port/magic.h), as a hand has it: the equipment's slot */
    PORT_KEPT_KINDS
} PortKeptKind;
#define PORT_KEPT_NUMBERS 10
typedef struct {
    PortKeptKind kind;
    int item;
    int numbers[PORT_KEPT_NUMBERS]; /* as the kind says; the rest 0 */
} PortKeptItem;

/* A save's image is being made: what was kept is dropped, but for what belongs to mods that are not here */
void port_items_keep_none(void);
void port_items_keep(const PortKeptItem *item);
/* What the save that was loaded last had (or what was kept since) of the items there are now: 1 and *out, 0 past the last */
int port_items_kept(int index, PortKeptItem *out);

#ifdef __cplusplus
}
#endif

#endif
