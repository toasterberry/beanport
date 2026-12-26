#ifndef GUARD_PLATFORM_VIDEO_H
#define GUARD_PLATFORM_VIDEO_H

#include "gba/types.h"

/* The GBA's picture hardware, a line at a time, from gHwIo, gHwVram, gHwPltt and gHwOam, and what the view
 * (gViewShown) has around it */

void video_start_frame(void);

/* y: of the GBA's screen; the first and the last line also draw what is above and below. picture: gViewWidth x
 * gViewHeight colours of 15 bits, red lowest */
void video_draw_line(u32 y, u16 *picture);

#endif /* GUARD_PLATFORM_VIDEO_H */
