#ifndef GUARD_PLATFORM_HOST_H
#define GUARD_PLATFORM_HOST_H

/* What the main programs of the platforms share */

#include <stdbool.h>
#include "gba/types.h"

#define WIDTH        240
#define HEIGHT       160
#define ROM_SIZE     0x1000000
#define ROM_CHECKSUM 0x170CC574u
#define KEY_COUNT    11     /* those of REG_KEYINPUT and the one for skipping */
#define KEYS_GAME    0x3FF
#define KEY_SKIP     0x400

extern u32 gFrame;

u32 checksum(const u8 *data, u32 size);

/* Takes the keys from a file for tools/emu/capture.py; pictures go to the folder. */
bool play_load(const char *inputs, const char *outDir);

/* Whether a picture of this frame is wanted */
bool play_captures(void);

/* The keys of this frame. pixels may be NULL. Exits after the last one. */
u32 play_frame(const u16 *pixels);

#endif /* GUARD_PLATFORM_HOST_H */
