/* Mods' files on the game's disc (port/mods/disc_files.cpp): members of the disc's archives (\ST\COM\FDAT.T,
 * \ST\CHR1\M17.T, ...) replaced or added, larger ones too (port/mods/archive.hpp).
 *
 * An archive with a change is put, whole, after the disc's last sector, and the disc's directory (port_disc_find)
 * gives its new place, so the game, the menus and the names read it as any other file. Members that no mod changed are
 * still read off the disc.
 *
 * Main thread. Changes are made at start, after port_disc_open and before the game or anything else reads the disc:
 * the places of files are kept by those who asked for them. */
#ifndef PORT_DISC_FILES_H
#define PORT_DISC_FILES_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Puts data in place of a member of `archive`, "CHR1/M17.T" under \ST\ (either slash, either case), or after its last
 * (member == port_disc_member_count). A checksum is written where the member it replaces has one; an added member gets
 * one when `checksum_added` is 1. 0 when done; else -1 with why. */
int port_disc_put_member(const char *archive, int member, const void *data, size_t size, int checksum_added, char *why,
                         size_t why_size);

/* An archive the disc does not have, "CHRX/M64.T", with no members yet; one that is there stays as it is */
void port_disc_make_archive(const char *archive);

/* How many members an archive has now, -1: it is not on the disc, or not an archive */
int port_disc_member_count(const char *archive);

/* A member as it is now, malloc'd, whole sectors (*size 0 and NULL for an empty one, or when it cannot be read) */
unsigned char *port_disc_read_member(const char *archive, int member, size_t *size);

/* A member as the disc has it, whatever was put in its place; as port_disc_read_member */
unsigned char *port_disc_read_original(const char *archive, int member, size_t *size);

/* Every change undone (tests) */
void port_disc_files_forget(void);

#ifdef __cplusplus
}
#endif

#endif
