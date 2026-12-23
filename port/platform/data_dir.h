/* port/platform/data_dir.c: the folder the port keeps its own files in. Host code. */
#ifndef PORT_DATA_DIR_H
#define PORT_DATA_DIR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

/* <data>/<sub> into out (sub NULL or "": <data> itself), where <data> is $ST_DATA_DIR when set, else
 * %APPDATA%\zeptar on Windows, $XDG_DATA_HOME/zeptar (or ~/.local/share/zeptar)
 * elsewhere. create: make the folders that are missing. */
void port_data_folder(char *out, size_t size, const char *sub, int create);

/* A folder's entries, one at a time (not "." or ".."; files and folders alike, in no particular order) */
typedef struct {
    void *handle;
    int first;
    char name[260];
#ifdef _WIN32
    char find_data[600]; /* (a WIN32_FIND_DATAA: windows.h stays out of the header) */
#endif
} PortDirList;
/* 1 when the folder could be opened (then port_dir_close it) */
int port_dir_open(PortDirList *list, const char *folder);
/* the next entry's name, or NULL at the end */
const char *port_dir_next(PortDirList *list);
void port_dir_close(PortDirList *list);
/* an empty folder removed: 1 when gone */
int port_dir_remove(const char *folder);

#ifdef __cplusplus
}
#endif

#endif
