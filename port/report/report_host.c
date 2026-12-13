/* What the update notice reads of the port's C side (port/include/port/update_notice.h), and its vblank. Host code,
 * main thread. */
#include <stdlib.h>

#include <port/host.h>
#include <port/savestate.h>
#include <port/update_notice.h>

extern unsigned int port_frame_hook_calls; /* port/include/port/overlays.h */

/* 1: open no browser (headless, or ZEPTAR_REPORT_NO_OPEN=1: tests) */
int port_report_no_open(void);

int port_report_no_open(void) {
    const char *no_open = getenv("ZEPTAR_REPORT_NO_OPEN");

    return port_options.headless || (no_open != NULL && no_open[0] == '1');
}

/* the update notice's line on the screen: once a run, a few seconds into play */
#define UPDATE_LINE_AFTER_FRAMES 120

void port_update_vblank(void) {
    static int line_shown;

    if (port_update_quit_wanted()) {
        port_exit(0, "Update was chosen: the launcher updates");
    }
    if (!line_shown && port_frame_hook_calls >= UPDATE_LINE_AFTER_FRAMES) {
        const char *newer = port_update_newer();

        line_shown = 1;
        if (newer[0] != 0) {
            port_state_notify("Zeptar %s is out: F1 > Updates", newer);
        }
    }
}
