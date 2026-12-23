/*
 * The creature book's pages for the kinds of creature mods add (shared.json, "book"). A page's number is its place among them, given
 * out at every start; the game knows it as the kind PORT_BOOK_DISC + that number. Which the player has met, a save keeps by
 * name (port/area_room.h, PORT_THING_PAGE). Safe to include from game code. The game's thread.
 */
#ifndef PORT_BOOK_H
#define PORT_BOOK_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_BOOK_DISC 151 /* the kinds the disc's book has */
#define PORT_BOOK_ROOM 256 /* pages of the mods' */
#define PORT_BOOK_FIGURE_WORDS 11
#define PORT_BOOK_NO_KIND 0xffff /* CreatureType.kind */

typedef struct {
    unsigned figures[PORT_BOOK_FIGURE_WORDS]; /* a CreatureBookEntry (game/menu/menu.h) */
    const unsigned short *name;               /* in the codes of the menus' font, with their end */
    const unsigned short *text;               /* the same, NULL: its pictures have it, as the disc's do */
    int cell, page;                           /* the members of COM/CRT.T with its picture in the list, and those of its page */
} PortBookPage;

int port_book_pages(void);
const PortBookPage *port_book_page(int page); /* NULL: there is none */
int port_book_page_of(int area, int type);    /* -1: its page is that of the disc's kind it is */

/* ---- The game's side (game/st_area_room.c), for kf/lib/port_book.h ---- */

/* (as a creature of the type is drawn) its page of the mods' is met; the kind to be met in the disc's book, or none */
int port_book_meet(int type, int kind);
const PortBookPage *port_book_page_of_kind(int kind); /* NULL: one of the disc's */

/* (kf/lib/port_hook.h) the disc's kinds the player has met are in the list, which has room for the mods' after them */
void port_hook_book_listed(unsigned short *kinds, short *count);
/* the page of `kind` is being drawn, in a colour the game's texts take (a CVECTOR) */
void port_hook_book_text(int kind, void *colour);

#ifdef __cplusplus
}
#endif

#endif
