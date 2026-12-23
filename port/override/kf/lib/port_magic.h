/*
 * The port's version of the decomp's kf/lib/port_magic.h (searched first; the guard is the decomp's): the player can have
 * magic the mods add, and what the game asks of a magic's number is answered by port/include/port/magic.h.
 */
#ifndef KF_PORT_MAGIC_H
#define KF_PORT_MAGIC_H

#include <port/magic.h>
#include <port/magic_hooks.h>

#define MAGIC_ROOM PORT_MAGIC_ROOM
#define MAGIC_LIST_ENTRY u16
#define MAGIC_LIKE(id) port_magic_like(id)
#define MAGIC_FILE(id, kind, part) port_magic_file(id, (PortMagicFile)(PORT_MAGIC_MODEL + (part)))
#define MAGIC_IN_HAND(kind, hand)                                                                                      \
    (port_magic_like(st_magic_in_hand(hand)) == (kind) ? st_magic_in_hand(hand) : (kind))
#define MAGIC_OF_EFFECT(e) st_magic_run(e)
#define MAGIC_IS_IN(bits, id) (port_magic_is_new(id) || (*(bits) & (1u << (id)))) /* (new ones are listed for the ring alone) */
#define MAGIC_TEXT_OR(id, font, own)                                                                                   \
    (port_magic_text(id, PORT_ITEM_NAME, font) != 0 ? (u16 *)port_magic_text(id, PORT_ITEM_NAME, font) : (own))
#define MAGIC_NAME(id, own) MAGIC_TEXT_OR(id, PORT_ITEM_FONT_SMALL, own)
#define MAGIC_NAME_WIDE(id, own) MAGIC_TEXT_OR(id, PORT_ITEM_FONT_WIDE, own)
#define MAGIC_CELL(id) st_magic_cell(id)
#define MAGIC_IN_CELL(cell) st_magic_in_cell(cell)
#define MAGIC_CELL_IS_LIT(bits, cell) st_magic_cell_is_lit(bits, cell)
#define MAGIC_WORDS_FILE(cell) port_magic_file(st_magic_in_cell(cell), PORT_MAGIC_WORDS)
#define MAGIC_SLOT_FILE(id, first) (port_magic_is_new(id) ? port_magic_file(id, PORT_MAGIC_ICON) : (id) + (first))
/* (a mod's magic can have the number of some item) */
#define WORN_CATEGORY(slot, id)                                                                                        \
    ((slot) == EQUIP_SLOT_RIGHT_MAGIC || (slot) == EQUIP_SLOT_LEFT_MAGIC ? 0 : vis_table_c.types[id].category)

#endif
