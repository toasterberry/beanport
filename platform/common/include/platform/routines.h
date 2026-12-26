#ifndef GUARD_PLATFORM_ROUTINES_H
#define GUARD_PLATFORM_ROUTINES_H

#include "global.h"

u32 script_read_bits(uptr *pos, s16 *bitsLeft, u32 count);
void palette_blend(void *dst, const void *from, const void *to, u32 count, u32 level);
void palette_blend_to_color(void *dst, const void *src, u16 color, u16 count, u16 level);
void palette_rotate(void *dst, const void *src, u32 first, u32 last, u32 count, u32 by);

void tile_draw(u32 *picture, const u32 *tile, s32 x, s32 y, s32 stride);
void tile_draw_row(u32 *picture, const u32 *tiles, s32 x, s32 y, s32 stride, s32 count);
void tile_row_repeat_right(u32 *picture, const u32 *tiles, s32 x, s32 y, s32 stride, s32 n, s32 count);
void tile_repeat_right(u32 *picture, const u32 *tile, s32 x, s32 y, s32 stride, s32 count);
void tile_repeat_down(u32 *picture, const u32 *tile, s32 x, s32 y, s32 stride, s32 count);
void tile_column_repeat_down(u32 *picture, const u32 *tiles, s32 x, s32 y, s32 stride, s32 n, s32 count);

void tile_run_copy(u32 *line, s32 stride, s32 x, s32 length, const u32 *pixels, s32 pixelsX);
void tile_rect_fill(u32 *tiles, s32 stride, s32 x0, s32 y0, s32 x1, s32 y1, u32 pattern);

#endif /* GUARD_PLATFORM_ROUTINES_H */
