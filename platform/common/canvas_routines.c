/* C versions of minigame/tile_canvas_routines.s, minigame/dialog_frame.s and gfx/canvas_routines.s */

#include "global.h"
#include "platform/draw_routines.h"
#include "struct/dialog_window.h"

#define CANVAS_SIZE     128
#define CANVAS_TILES    16
#define TILE_WORDS      8
#define FRAME_ROW_WORDS (32 * TILE_WORDS)

typedef void PlotFn(void *target, s32 x, s32 y, u32 color);

static s32 sFirstRow;
static s32 sLastRow;

static u32 *canvas_word(u32 *tiles, s32 x, s32 y)
{
    return tiles + (y >> 3) * CANVAS_TILES * TILE_WORDS + (x & ~7) + (y & 7);
}

static void fill_row(u32 *tiles, s32 x0, s32 x1, s32 y, u32 color)
{
    u32 pattern = ALL_PIXELS(color & 15);

    while (x0 <= x1)
    {
        s32 end = (x0 | 7) < x1 ? (x0 | 7) : x1;
        u32 mask = 0xFFFFFFFF << ((x0 & 7) * 4) & 0xFFFFFFFF >> ((7 - (end & 7)) * 4);
        u32 *word = canvas_word(tiles, x0, y);

        *word = PIXEL_WORD((PIXEL_WORD(*word) & ~mask) | (pattern & mask));
        x0 = end + 1;
    }
}

static s32 clamp_to_canvas(s32 place)
{
    if (place < 0)
        return 0;

    return place < CANVAS_SIZE ? place : CANVAS_SIZE - 1;
}

void fill_rect_4bpp_clip(u32 *tiles, const s32 *rect, u32 color)
{
    s32 left = rect[0] < rect[2] ? rect[0] : rect[2];
    s32 right = rect[0] < rect[2] ? rect[2] : rect[0];
    s32 top = rect[1] < rect[3] ? rect[1] : rect[3];
    s32 bottom = rect[1] < rect[3] ? rect[3] : rect[1];
    s32 y;

    if (left >= CANVAS_SIZE || top >= CANVAS_SIZE || right < 0 || bottom < 0)
        return;

    for (y = clamp_to_canvas(top); y <= clamp_to_canvas(bottom); y++)
        fill_row(tiles, clamp_to_canvas(left), clamp_to_canvas(right), y, color);
}

static bool32 is_inside(s32 x, s32 y)
{
    return x >= 1 && x < CANVAS_SIZE - 1 && y >= 1 && y < CANVAS_SIZE - 1;
}

void dot3x3_4bpp_clip(u32 *tiles, s32 x, s32 y, u32 color)
{
    s32 row;

    if (is_inside(x, y))
    {
        for (row = y - 1; row <= y + 1; row++)
            fill_row(tiles, x - 1, x + 1, row, color);
    }
}

void dot2x2_4bpp_clip(u32 *tiles, s32 x, s32 y, u32 color)
{
    if (is_inside(x, y))
    {
        fill_row(tiles, x, x + 1, y, color);
        fill_row(tiles, x, x + 1, y + 1, color);
    }
}

void pixel_4bpp_clip(u32 *tiles, s32 x, s32 y, u32 color)
{
    if (is_inside(x, y))
    {
        u32 *word = canvas_word(tiles, x, y);
        u32 shift = (x & 7) * 4;

        *word = PIXEL_WORD((PIXEL_WORD(*word) & ~(15u << shift)) | color << shift);
    }
}

static void walk_line(PlotFn *plot, void *target, const struct Vec2 *line, u32 color)
{
    s32 x = line[0].x;
    s32 y = line[0].y;
    s32 width = line[1].x - x;
    s32 height = line[1].y - y;
    s32 stepX = width < 0 ? -1 : 1;
    s32 stepY = height < 0 ? -1 : 1;
    s32 error;
    s32 left;

    width *= stepX;
    height *= stepY;

    if (width >= height)
    {
        error = -width;

        for (left = width; left >= 0; left--)
        {
            plot(target, x, y, color);
            x += stepX;
            error += height * 2;

            if (error >= 0)
            {
                error -= width * 2;
                y += stepY;
            }
        }
    }
    else
    {
        error = -height;

        for (left = height; left >= 0; left--)
        {
            plot(target, x, y, color);
            y += stepY;
            error += width * 2;

            if (error >= 0)
            {
                error -= height * 2;
                x += stepX;
            }
        }
    }
}

static void plot_dot(void *target, s32 x, s32 y, u32 color)
{
    dot3x3_4bpp_clip(target, x, y, color);
}

static void plot_pixel(void *target, s32 x, s32 y, u32 color)
{
    pixel_4bpp_clip(target, x, y, color);
}

static void plot_span(void *target, s32 x, s32 y, u32 color)
{
    s32 *span = (s32 *)target + y * 2;

    if (y < 0 || y >= CANVAS_SIZE)
        return;

    if (span[0] >= x)
        span[0] = x;

    if (span[1] < x)
        span[1] = x;
}

void line_3px_4bpp(u32 *tiles, const struct Vec2 *line, u32 color)
{
    walk_line(plot_dot, tiles, line, color);
}

void line_1px_4bpp(u32 *tiles, const struct Vec2 *line, u32 color)
{
    walk_line(plot_pixel, tiles, line, color & 15);
}

void span_clear_rows(s32 *spans, s32 left, s32 right)
{
    s32 i;

    sFirstRow = CANVAS_SIZE;
    sLastRow = -1;

    for (i = 0; i < CANVAS_SIZE; i++)
    {
        spans[i * 2] = left;
        spans[i * 2 + 1] = right;
    }
}

void span_extents_line(s32 *spans, const struct Vec2 *line)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (sFirstRow > line[i].y)
            sFirstRow = line[i].y;

        if (sLastRow < line[i].y)
            sLastRow = line[i].y;
    }

    walk_line(plot_span, spans, line, 0);
}

void span_fill_rows(u32 *tiles, const s32 *spans, u32 color)
{
    s32 y;

    for (y = sFirstRow < 0 ? 0 : sFirstRow; y <= sLastRow && y < CANVAS_SIZE; y++)
        fill_row(tiles, clamp_to_canvas(spans[y * 2]), clamp_to_canvas(spans[y * 2 + 1]), y, color);
}

static void put_tiles(u32 *place, const u32 *tile, s32 columns, s32 rows)
{
    s32 x;
    s32 y;
    s32 i;

    for (y = 0; y < rows; y++)
    {
        for (x = 0; x < columns; x++)
        {
            for (i = 0; i < TILE_WORDS; i++)
                place[y * FRAME_ROW_WORDS + x * TILE_WORDS + i] = tile[i];
        }
    }
}

void dialog_frame_draw(struct DialogFrame *frame)
{
    u32 *tiles = (u32 *)frame->tiles;
    s32 width = (frame->width < 3 ? 3 : frame->width) - 2;
    s32 height = (frame->height < 3 ? 3 : frame->height) - 2;
    u32 *right = tiles + (width + 1) * TILE_WORDS;
    u32 *bottom = tiles + (height + 1) * FRAME_ROW_WORDS;

    put_tiles(tiles + TILE_WORDS, frame->frameTiles[0], width, 1);
    put_tiles(bottom + TILE_WORDS, frame->frameTiles[1], width, 1);
    put_tiles(tiles + FRAME_ROW_WORDS, frame->frameTiles[2], 1, height);
    put_tiles(right + FRAME_ROW_WORDS, frame->frameTiles[3], 1, height);

    put_tiles(tiles, frame->frameTiles[4], 1, 1);
    put_tiles(bottom, frame->frameTiles[5], 1, 1);
    put_tiles(right, frame->frameTiles[6], 1, 1);
    put_tiles(right + (height + 1) * FRAME_ROW_WORDS, frame->frameTiles[7], 1, 1);

    put_tiles(tiles + FRAME_ROW_WORDS + TILE_WORDS, frame->frameTiles[8], width, height);
}

/* The bitmap of gfx/canvas.c has its lines one after the other; in both a pixel row of a tile is 4 bytes. */
void canvas_bitmap_to_tiles(u8 *bitmap, u8 *tiles, u8 *unused)
{
    const u32 *src = (const u32 *)bitmap;
    u32 *dst = (u32 *)tiles;
    u32 x;
    u32 y;

    for (y = 0; y < SCREEN_HEIGHT; y++)
        for (x = 0; x < 32; x++)
            dst[((y >> 3) * 32 + x) * TILE_WORDS + (y & 7)] = *src++;
}

void canvas_empty_spans(s16 *spans)
{
    u32 y;

    for (y = 0; y < SCREEN_HEIGHT; y++)
    {
        *spans++ = 0x7FFF;
        *spans++ = -0x8000;
    }
}
