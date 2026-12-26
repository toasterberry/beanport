#ifndef GUARD_PLATFORM_DRAW_ROUTINES_H
#define GUARD_PLATFORM_DRAW_ROUTINES_H

#include "global.h"
#include "struct/vec.h"

struct DialogFrame;
struct Rope;

/* line is that of the leftmost tile, shift is in bits, nextRow in bytes from behind a tile to the one below. */
#define GLYPH_ROUTINE_PROTO(name) \
    void name(u32 *line, u32 height, u32 color, u32 shift, u32 nextRow, const u32 *bitmap, u32 mask)

GLYPH_ROUTINE_PROTO(glyph_draw_8);
GLYPH_ROUTINE_PROTO(glyph_draw_8_tall);
GLYPH_ROUTINE_PROTO(glyph_draw_8_wide);
GLYPH_ROUTINE_PROTO(glyph_draw_8_big);
GLYPH_ROUTINE_PROTO(glyph_draw_12);
GLYPH_ROUTINE_PROTO(glyph_draw_12_tall);
GLYPH_ROUTINE_PROTO(glyph_draw_12_wide);
GLYPH_ROUTINE_PROTO(glyph_draw_12_big);
GLYPH_ROUTINE_PROTO(glyph_draw_16);
GLYPH_ROUTINE_PROTO(glyph_draw_16_tall);
GLYPH_ROUTINE_PROTO(glyph_draw_16_wide);
GLYPH_ROUTINE_PROTO(glyph_draw_16_big);

void fill_rect_4bpp_clip(u32 *tiles, const s32 *rect, u32 color);
void dot3x3_4bpp_clip(u32 *tiles, s32 x, s32 y, u32 color);
void dot2x2_4bpp_clip(u32 *tiles, s32 x, s32 y, u32 color);
void pixel_4bpp_clip(u32 *tiles, s32 x, s32 y, u32 color);
void line_3px_4bpp(u32 *tiles, const struct Vec2 *line, u32 color);
void line_1px_4bpp(u32 *tiles, const struct Vec2 *line, u32 color);
void span_clear_rows(s32 *spans, s32 left, s32 right);
void span_extents_line(s32 *spans, const struct Vec2 *line);
void span_fill_rows(u32 *tiles, const s32 *spans, u32 color);

void dialog_frame_draw(struct DialogFrame *frame);

void rope_move(struct Rope *rope);
u32 rope_stop_points_near(struct Rope *rope, const s32 *point, s32 distanceSquared);

void canvas_bitmap_to_tiles(u8 *bitmap, u8 *tiles, u8 *unused);
void canvas_empty_spans(s16 *spans);

void decompress(const void *packed, void *unpacked);

#endif /* GUARD_PLATFORM_DRAW_ROUTINES_H */
