/* What the mods' scripts keep, as the last part of a save file of any kind (.stquick, .stsave, .ststate): the text, then
 * its size, a hash of it and "STMODS1". Each kind's reader stops before it, so a build that knows nothing of it, or a
 * run without the mods, loads the save all the same. Host code. */
#ifndef PORT_MODS_PART_H
#define PORT_MODS_PART_H

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* At the end of a save being written; NULL text: nothing is. 0 when it cannot be written */
int mods_part_write(FILE *file, const char *text);
/* malloc'd; NULL when the file has none, or one that is damaged */
char *mods_part_read(const char *path);

#ifdef __cplusplus
}
#endif

#endif
