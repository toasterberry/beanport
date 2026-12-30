#ifndef GUARD_PLATFORM_VIDEO_H
#define GUARD_PLATFORM_VIDEO_H

#include "gba/types.h"

/* The GBA's picture hardware, a line at a time, from gHwIo, gHwVram, gHwPltt and gHwOam, and what the view
 * (gViewShown) has around it */

void video_start_frame(void);

/* y: of the GBA's screen; the first and the last line also draw what is above and below. picture: gViewWidth x
 * gViewHeight colours of 15 bits, red lowest */
void video_draw_line(u32 y, u16 *picture);
void video_end_picture(u16 *picture);

struct ViewSprite;

bool32 video_sprite_is_on_screen(const struct ViewSprite *sprite);

/* The picture is one between two frames, so that what changes slowly from one picture to the next doesn't. */
extern bool8 gDrawsBetween;

/* Keeps the room that is on the screen as the backdrop of a menu: soft, dim and without the icons. */
void video_keep_room(void);

#endif /* GUARD_PLATFORM_VIDEO_H */
