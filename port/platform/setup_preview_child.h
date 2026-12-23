/*
 * The hidden run behind the setup's Lighting page (port/platform/setup_preview_child.c; docs/PRESETS.md "The
 * lighting preview"): `zeptar --setup-preview DISC`, started by port/ui/setup_preview.cpp. A process of its own, with
 * no window, sound, memory card, settings or files, that plays up to the preview's spot, writes the scene there to
 * its output (render_record_pack) and ends.
 */
#ifndef PORT_SETUP_PREVIEW_CHILD_H
#define PORT_SETUP_PREVIEW_CHILD_H

#define PORT_SETUP_PREVIEW_CHILD "--setup-preview"

/* main()'s, when it is the hidden run. Returns only when the run cannot start */
int port_setup_preview_run(const char *disc, void (*programs)(void));
/* the end of each vblank, on the host's stack: nothing in any other run */
void port_setup_preview_vblank(void);

#endif
