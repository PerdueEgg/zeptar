/* port/platform/save_slots.c: the save slots (one folder per playthrough). Host code. */
#ifndef PORT_SAVE_SLOTS_H
#define PORT_SAVE_SLOTS_H

#include <stddef.h>

#define PORT_SAVE_SLOT_DEFAULT 1
#define PORT_SAVE_SLOT_MAX 9999

/* the current slot (1..PORT_SAVE_SLOT_MAX): the settings file's current_slot (port/render/render.c), 1 without it */
int port_save_slot(void);
/* sets it (no file is written); -1 when out of range */
int port_save_slot_set(int slot);
/* <data>/saves/slotNN, or with sub <data>/saves/slotNN/<sub>; create: make the missing folders */
void port_save_slot_folder(char *out, size_t size, const char *sub, int create);
/* something was saved or loaded in the current slot: slot.ini's last_played now (its name and created written when
 * the file is new) */
void port_save_slot_played(void);

/* --save-slot N: 1 when taken */
int port_save_slot_parse_option(int argc, char **argv, int *i);
/* (once the settings file is read, port/platform/main.c) --save-slot's slot made current and remembered */
void port_save_slot_options_done(void);
const char *port_save_slot_usage(void);

#endif
