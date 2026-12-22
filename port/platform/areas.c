/* The disc's areas and the mods' (port/include/port/areas.h) */
#include <port/areas.h>

#include <port/overlays.h>

#define MOST_ADDED 48
#define MOST_AREAS 48

static PortAddedArea added[MOST_ADDED];
static int added_count;
static unsigned switched_off[MOST_AREAS];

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
    if (added_count < MOST_ADDED && !port_areas_has(area->area)) {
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

void port_areas_switch_off(int area, unsigned parts) {
    if (area >= 0 && area < MOST_AREAS) {
        switched_off[area] |= parts;
    }
}

unsigned port_areas_switched_off(int area) { return area >= 0 && area < MOST_AREAS ? switched_off[area] : 0; }
