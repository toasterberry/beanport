#ifndef GUARD_PLATFORM_SAVE_FILE_H
#define GUARD_PLATFORM_SAVE_FILE_H

#include <stdbool.h>
#include <stdio.h>
#include "gba/types.h"

/* The save files of emulators: .sav with the EEPROM alone, or .srm with it at the end; the bytes of its blocks in
 * either order. */

/* Fills data as in a .sav of mGBA, the bytes of each block reversed. False if there is no save of this game. */
bool save_file_read(const char *path, u8 *data);

/* The end of `path` decides on the kind of file. */
bool save_file_write(FILE *file, const char *path, const u8 *data);

/* The game saves in blocks, over many frames: the file is due once some frames went by without another. */
void save_file_changed(void);
bool save_file_is_due(void);    /* asked once per frame */
bool save_file_is_behind(void); /* for the end of the program */

#endif /* GUARD_PLATFORM_SAVE_FILE_H */
