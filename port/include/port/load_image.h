/* A picture of the port's in place of one a program of the game's loads (port/sdk/gpu.c, LoadImage). The game's thread. */
#ifndef PORT_LOAD_IMAGE_H
#define PORT_LOAD_IMAGE_H

/* The next picture loaded to exactly this place in video memory is `pixels` (w * h, 16 bits each, which must last until then). One is
 * kept at a time; NULL: none. */
void port_load_image_instead(int x, int y, int w, int h, const unsigned short *pixels);

#endif
