/*
 * The port's version of the decomp's kf/lib/port_items.h (searched first; the guard is the decomp's): the tables have room
 * for the items the mods add, and what the game asks of an item's number is answered by port/include/port/items.h.
 */
#ifndef KF_PORT_ITEMS_H
#define KF_PORT_ITEMS_H

#include <port/items.h>

#define ITEM_ROOM PORT_ITEMS_ROOM
#define ITEM_LIMIT port_items_limit()
#define ITEM_GEAR_LIMIT port_items_limit()
#define ITEM_IS_GEAR(id) port_item_is_gear(id)
#define ITEM_GEAR_ONLY(id)                                                                                             \
    if (!port_item_is_gear(id)) {                                                                                      \
        continue;                                                                                                      \
    }
#define ITEM_LIST_BYTES(n) ((n) + (port_items_limit() - PORT_ITEMS_DISC) * 2)
#define ITEM_LIKE(id) port_item_like(id)
#define ITEM_EQUIP_PICTURE(id, first) port_item_equip_picture(id, first)
#define ITEM_MODEL(type) port_item_model((int)((type) - vis_table_c.types), (type)->model)
#define ITEM_MODEL_ROOM PORT_ITEMS_ROOM
/* (a flag for each: more than the PlayStation's scratchpad holds; game/st_items.c) */
extern unsigned char port_item_model_flags[ITEM_MODEL_ROOM + 4];
#define ITEM_MODEL_FLAGS(scratch) port_item_model_flags
#define ITEM_PICTURE_SLOT(model) port_item_picture_slot(model, &vis_table_c.next_model_slot)
#define ITEM_RING_BITS(table, id)                                                                                      \
    (port_item_spells(id) != 0 ? (u32 *)port_item_spells(id) : &(table)[port_item_like(id) - 196])
#define ITEM_ICON(id) port_item_icon(id, vis_table_c.types[id].icon)
#define ITEM_USE_ICON(id, table) ((table)[port_item_like(id) - 266])
/* (the message's own when the mod gives none; `member` is of STAT.T, whose fonts differ) */
#define ITEM_MESSAGE(messages, member, id, text, first)                                                                \
    (port_item_text(id, text, (member) == STAT_ITEM_NAMES ? PORT_ITEM_FONT_SMALL : PORT_ITEM_FONT_WIDE) != 0           \
            ? (u16 *)port_item_text(id, text, (member) == STAT_ITEM_NAMES ? PORT_ITEM_FONT_SMALL : PORT_ITEM_FONT_WIDE) \
            : MESSAGE_IN(messages, (first) + port_item_like(id)))
#define ITEM_NAME(messages, member, id) ITEM_MESSAGE(messages, member, id, PORT_ITEM_NAME, 0)
#define ITEM_DESCRIPTION(messages, member, id) ITEM_MESSAGE(messages, member, id, PORT_ITEM_DESCRIPTION, 374)
#define ITEM_PLACED_WORDS (ITEM_ROOM / 32)
#define ITEM_COLLECTED_WORDS (ITEM_ROOM / 32)

#endif
