/* port/platform/quicksave.c: quick saves and the teleport, the host's side. Host code. */
#ifndef PORT_QUICKSAVE_HOST_H
#define PORT_QUICKSAVE_HOST_H

#include <stdint.h>

/* (each vblank, on the host's stack) moves the command line's requests on, drops stale ones */
void port_quick_vblank(void);
/* a save state was loaded: a request under way belongs to the game left behind, dropped */
void port_quick_forget(void);
/* the exact state of a quick save (F4) could not be loaded after all (damaged, another build's): `why`, briefly; the
 * quick load goes on with the save image */
void port_quick_exact_failed(const char *why);
/* the exact state of a quick load was loaded (the current slot's last_played is set) */
void port_quick_exact_loaded(void);
/* 1 when the exact state beside the quick save `quick` (.stquick) is the one this build took with it (F4 then loads
 * it); else 0 and why not into why ("" no quick save there) */
int port_quick_exact_check(const char *quick, char *why, int size);
/* --quick-image-only was given: quick loads use the save image */
int port_quick_image_only(void);

/* port/platform/savestate.c, for the quick saves. A quick save's exact state, beside it: saved at the end of this
 * vblank with the quick save's stamp (QuickHeader.time) as its time, which ties the pair; loaded with "Loaded: name"
 * on the screen ("Loaded" when name is ""), or handed back to port_quick_exact_failed when the file cannot be loaded. */
void port_state_request_quick_save(const char *path, int64_t stamp);
void port_state_request_quick_load(const char *path, const char *name);
/* waits for a state being written in the background (its file is then complete) */
void port_state_flush(void);

/* --quick-save-at, --quick-load, --quick-image-only, --teleport: 1 when taken */
int port_quick_parse_option(int argc, char **argv, int *i);
const char *port_quick_usage(void);

#endif
