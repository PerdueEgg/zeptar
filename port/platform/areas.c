/* The disc's areas and the mods' (port/include/port/areas.h) */
#include <port/areas.h>

#include <port/overlays.h>

#include <stdio.h>


static PortAddedArea added[PORT_AREAS_ROOM];
static int added_count;
static unsigned switched_off[PORT_AREAS_ROOM];

int port_areas_count(void) { return port_overlay_count + added_count; }

int port_areas_at(int index) {
    return index < port_overlay_count ? port_overlays[index].area : added[index - port_overlay_count].area;
}

int port_areas_has(int area) {
    int i;

    for (i = 0; i < port_areas_count(); i++) {
        if (port_areas_at(i) == area) {
            return 1;
        }
    }
    return 0;
}

void port_areas_add(const PortAddedArea *area) {
    if (added_count < PORT_AREAS_ROOM && !port_areas_has(area->area)) {
        added[added_count++] = *area;
    }
}

const PortAddedArea *port_areas_added(int area) {
    int i;

    for (i = 0; i < added_count; i++) {
        if (added[i].area == area) {
            return &added[i];
        }
    }
    return 0;
}

void port_area_archive(int area, char *name) {
    if (area < PORT_AREAS_FIRST) {
        snprintf(name, PORT_AREA_ARCHIVE_BYTES, "CHR%d\\M%02d.T", area / 10 % 10, area % 100);
    } else {
        snprintf(name, PORT_AREA_ARCHIVE_BYTES, "CHRX\\M%02X.T", (unsigned)area & 0xffu);
    }
}

void port_hook_area_archive_named(char *name, int area) { port_area_archive(area, name); }

void port_areas_switch_off(int area, unsigned parts) {
    if (area >= 0 && area < PORT_AREAS_ROOM) {
        switched_off[area] |= parts;
    }
}

unsigned port_areas_switched_off(int area) { return area >= 0 && area < PORT_AREAS_ROOM ? switched_off[area] : 0; }
