/* port/platform/keys.c: the save, load and teleport keys. Host code. */
#ifndef PORT_KEYS_H
#define PORT_KEYS_H

/* F2 saves (the quick save and the exact state beside it, into the save slot's ring), F4 loads (the newest: its state,
 * else the quick save), F9/F10 the teleport (docs/SAVE_STATES.md). Any other key does nothing. */
enum { PORT_KEY_F2 = 2, PORT_KEY_F4 = 4, PORT_KEY_F9 = 9, PORT_KEY_F10 = 10 };

/* a key pressed (the window's, or --press's) */
void port_key(int key, int shift);
/* (each vblank, on the host's stack) the --press keys due */
void port_keys_vblank(void);
/* --press: 1 when taken */
int port_keys_parse_option(int argc, char **argv, int *i);
const char *port_keys_usage(void);

#endif
