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
/* made the current slot, and remembered (the settings file), when it is another: something was saved in it or loaded
 * from it, or a new game starts in it, so that playthrough is the one played now */
void port_save_slot_make_current(int slot);
/* <data>/saves/slotNN, or with sub <data>/saves/slotNN/<sub>; create: make the missing folders */
void port_save_slot_folder(char *out, size_t size, const char *sub, int create);
/* the same for any slot */
void port_save_slot_folder_of(int slot, char *out, size_t size, const char *sub, int create);
/* slot.ini's name ("Slot N" without one) */
void port_save_slot_name(int slot, char *out, size_t size);
/* slot.ini's last_played ("YYYY-MM-DD HH:MM:SS", local time; "" without one) */
void port_save_slot_last_played(int slot, char *out, size_t size);
/* slot.ini's name set (one line, at most 40 characters; "" back to the automatic "Slot N"); 0 when written */
int port_save_slot_rename(int slot, const char *name);
/* the slots that have a folder, in order: how many (at most max) */
int port_save_slot_list(int *slots, int max);
/* 1 when the slot has a folder (something was saved in it) */
int port_save_slot_used(int slot);
/* the first slot without a folder */
int port_save_slot_first_empty(void);
/* the slot's folder and everything in it removed, for good; 0 when all of it went */
int port_save_slot_delete(int slot);
/* something was saved or loaded in the current slot: slot.ini's last_played now (its name and created written when
 * the file is new) */
void port_save_slot_played(void);

/* --save-slot N: 1 when taken */
int port_save_slot_parse_option(int argc, char **argv, int *i);
/* (once the settings file is read, port/platform/main.c) --save-slot's slot made current and remembered */
void port_save_slot_options_done(void);
const char *port_save_slot_usage(void);

#endif
