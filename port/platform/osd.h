/* port/platform/osd.c: the on-screen message line. Host code. */
#ifndef PORT_OSD_H
#define PORT_OSD_H

/* draws the current message (port_state_osd_text) and the mods' texts (port/screen_texts.h) into RGBA8 rows of w x h */
/* there is something to draw */
int port_osd_wanted(void);
void port_osd_draw(unsigned char *rgba, int w, int h);

#endif
