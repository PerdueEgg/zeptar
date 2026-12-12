/*
 * Is it the disc the game plays (port/platform/disc_check.c): the image opened with the game's own reader
 * (port/disc.h), its SYSTEM.CNF read and its BOOT line's program checked against the release the port plays,
 * North American Shadow Tower (SLUS-00863), and the game's data archive (ST\COM\FDAT.T) found on it. The
 * launcher asks through `zeptar --check-disc PATH` (docs/LAUNCHER.md). Host code.
 *
 * And the disc remembered for the next start: the one --check-disc last accepted, kept in disc.txt in the data
 * folder (port/platform/data_dir.h), which the game plays when it is given no --disc or ST_DISC.
 */
#ifndef PORT_DISC_CHECK_H
#define PORT_DISC_CHECK_H

#include <stddef.h>

/* The release the port plays, as SYSTEM.CNF's BOOT line names its program */
#define PORT_DISC_BOOT_PROGRAM "SLUS_008.63"

/* 0 when `path` is the disc the game plays; else -1 and why, in a sentence for the player, in `why`. Opens the image
 * as the game does (port_disc_open), so the check leaves it open: call it before the game opens its own. */
int port_disc_check(const char *path, char *why, size_t why_size);

/* The program SYSTEM.CNF's text boots ("SLUS_008.63"), into `out`; 0 when it names one */
int port_disc_boot_program(const char *system_cnf, size_t size, char *out, size_t out_size);

/* The remembered disc (disc.txt), into `out`; 0 when there is one */
int port_disc_remembered(char *out, size_t size);
/* `path` remembered for the next start; 0 when written */
int port_disc_remember(const char *path);

#endif
