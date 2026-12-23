/* port/platform/osd.c: the on-screen message line. Host code. */
#ifndef PORT_OSD_H
#define PORT_OSD_H

/* there is something to draw; and whether the mods' pictures (port/screen_pictures.h) are part of it */
int port_osd_wanted(void);
int port_osd_has_pictures(void);
/* draws the current message (port_state_osd_text) and the mods' texts (port/screen_texts.h) into RGBA8 rows of w x h */
void port_osd_draw_texts(unsigned char *rgba, int w, int h);
/* the mods' pictures, and those over them; the rows are what is under them, their alpha 255 */
void port_osd_draw(unsigned char *rgba, int w, int h);

#endif
