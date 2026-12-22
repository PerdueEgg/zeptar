/* An area as files the editor opens (port/area_file/area_export.cpp, docs/AREA_FILES.md). They hold the game's own data:
 * for the person whose disc it is, never in a mod. Main thread, after port_disc_open. */
#ifndef PORT_AREA_EXPORT_H
#define PORT_AREA_EXPORT_H

#ifdef __cplusplus
extern "C" {
#endif

/* --area-export AREA:DIR writes DIR/area.json (its lists) and DIR/area.glb (its models); list:DIR writes DIR/areas.json,
 * every area there is with its title. DIR is there already. 0 when written; else -1, said on stderr. */
int port_area_export(const char *what);

#ifdef __cplusplus
}
#endif

#endif
