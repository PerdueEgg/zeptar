/* The decomp's hooks for the mods' items (kf/lib/port_hook.h; game/st_items.c). Safe to include from game code. */
#ifndef PORT_ITEM_HOOKS_H
#define PORT_ITEM_HOOKS_H

#ifdef __cplusplus
extern "C" {
#endif

/* (cd_archive_open) its table was read, which the port has a longer one of when mods have added many files */
void port_hook_archive_opened(int archive, const char *name);
/* (port/mods/disc_files.cpp) the table of an archive that has more members than a sector's can name: the sector each starts at and the last one's end,
 * into `starts`, which has room for `room`. How many there are, 0 for an archive the game can read the table of itself. */
int port_disc_long_table(const char *archive, unsigned short *starts, int room);

/* (menu_use_item_run) *picture: what the page is about to show of `item` */
void port_hook_use_item_picture(int item, unsigned int **picture);
/* (menu_equip_info_draw_item) the words of a mod's item, where the disc has a picture of them */
void port_hook_equip_info_words(int item);
/* (save_pack_data, save_unpack_data) the image, an StSaveData, is made; the game has what an image had */
void port_hook_save_packed(void *image);
void port_hook_save_unpacked(void);

#ifdef __cplusplus
}
#endif

#endif
