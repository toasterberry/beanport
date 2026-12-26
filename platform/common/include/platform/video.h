#ifndef GUARD_PLATFORM_VIDEO_H
#define GUARD_PLATFORM_VIDEO_H

#include "gba/types.h"

/* The GBA's picture hardware, a line at a time, from gHwIo, gHwVram, gHwPltt and gHwOam. */

void video_start_frame(void);
void video_draw_line(u32 y, u16 *pixels); /* 240 colours of 15 bits, red lowest */

#endif /* GUARD_PLATFORM_VIDEO_H */
