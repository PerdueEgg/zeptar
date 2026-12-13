/* The port's data folder (port/platform/data_dir.h): save states, quick saves. */
#include "data_dir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static void make_folder(const char *path) {
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

static const char *nonempty(const char *name) {
    const char *v = getenv(name);

    return v != NULL && *v != 0 ? v : NULL;
}

void port_data_folder(char *out, size_t size, const char *sub, int create) {
    const char *given = nonempty("ST_DATA_DIR");
    size_t n;

    if (given != NULL) {
        snprintf(out, size, "%s", given);
        if (create) {
            make_folder(out);
        }
    } else {
#ifdef _WIN32
        const char *base = nonempty("APPDATA");

        snprintf(out, size, "%s/zeptar", base != NULL ? base : ".");
#else
        const char *base = nonempty("XDG_DATA_HOME");
        const char *home = nonempty("HOME");

        if (base != NULL) {
            snprintf(out, size, "%s/zeptar", base);
        } else {
            char folder[1024];

            snprintf(folder, sizeof(folder), "%s/.local", home != NULL ? home : ".");
            if (create) {
                make_folder(folder);
            }
            snprintf(folder, sizeof(folder), "%s/.local/share", home != NULL ? home : ".");
            if (create) {
                make_folder(folder);
            }
            snprintf(out, size, "%s/zeptar", folder);
        }
#endif
        if (create) {
            make_folder(out);
        }
    }
    if (sub != NULL && *sub != 0) {
        n = strlen(out);
        snprintf(out + n, size - n, "/%s", sub);
        if (create) {
            make_folder(out);
        }
    }
}

#ifdef _WIN32
_Static_assert(sizeof(WIN32_FIND_DATAA) <= sizeof(((PortDirList *)0)->find_data), "PortDirList holds a find");

int port_dir_open(PortDirList *list, const char *folder) {
    char pattern[1100];
    HANDLE h;

    snprintf(pattern, sizeof pattern, "%s/*", folder);
    h = FindFirstFileA(pattern, (WIN32_FIND_DATAA *)list->find_data);
    if (h == INVALID_HANDLE_VALUE) {
        list->handle = NULL;
        return 0;
    }
    list->handle = h;
    list->first = 1;
    return 1;
}

const char *port_dir_next(PortDirList *list) {
    WIN32_FIND_DATAA *d = (WIN32_FIND_DATAA *)list->find_data;

    if (list->handle == NULL) {
        return NULL;
    }
    for (;;) {
        if (!list->first && !FindNextFileA((HANDLE)list->handle, d)) {
            return NULL;
        }
        list->first = 0;
        if (strcmp(d->cFileName, ".") != 0 && strcmp(d->cFileName, "..") != 0) {
            snprintf(list->name, sizeof list->name, "%s", d->cFileName);
            return list->name;
        }
    }
}

void port_dir_close(PortDirList *list) {
    if (list->handle != NULL) {
        FindClose((HANDLE)list->handle);
        list->handle = NULL;
    }
}

int port_dir_remove(const char *folder) {
    return _rmdir(folder) == 0;
}
#else
int port_dir_open(PortDirList *list, const char *folder) {
    list->handle = opendir(folder);
    return list->handle != NULL;
}

const char *port_dir_next(PortDirList *list) {
    struct dirent *e;

    if (list->handle == NULL) {
        return NULL;
    }
    while ((e = readdir((DIR *)list->handle)) != NULL) {
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) {
            snprintf(list->name, sizeof list->name, "%s", e->d_name);
            return list->name;
        }
    }
    return NULL;
}

void port_dir_close(PortDirList *list) {
    if (list->handle != NULL) {
        closedir((DIR *)list->handle);
        list->handle = NULL;
    }
}

int port_dir_remove(const char *folder) {
    return rmdir(folder) == 0;
}
#endif
