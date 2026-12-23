/* The port's copy of the decomp's header (decomp/include/kf/lib/port_book.h says what each is): the mods' kinds have pages too. */
#ifndef KF_PORT_BOOK_H
#define KF_PORT_BOOK_H

#include <port/book.h>

#define BookKind u16
#define BOOK_ROOM (PORT_BOOK_DISC + PORT_BOOK_ROOM)
#define BOOK_PAGES (150 + port_book_pages())
#define BOOK_NAME(names, kind)                                                                                         \
    (port_book_page_of_kind(kind) != NULL ? (u16 *)port_book_page_of_kind(kind)->name                                  \
                                          : (u16 *)((names)->text + (names)->offsets[kind]))
#define BOOK_FIGURES(entries, kind)                                                                                    \
    (port_book_page_of_kind(kind) != NULL ? (CreatureBookEntry *)port_book_page_of_kind(kind)->figures : &(entries)[kind])
#define BOOK_CELL(kind) (port_book_page_of_kind(kind) != NULL ? port_book_page_of_kind(kind)->cell : (kind))
#define BOOK_PAGE(kind) (port_book_page_of_kind(kind) != NULL ? port_book_page_of_kind(kind)->page : (kind) + 200)
#define CREATURE_KIND_MET(type, kind) port_book_meet(type, kind)

#endif
