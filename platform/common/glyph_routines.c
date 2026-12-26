/* C versions of text/glyph_routines.s, which describes the format of the glyphs */

#include "global.h"
#include "platform/draw_routines.h"

#define TILE_WORDS 8

struct GlyphPen
{
    u32 *line;
    u32 color;
    u32 shift;
    u32 nextRow;
    u32 mask;
};

/* Draws eight pixels: cover is 15 in each one that is drawn. */
static void draw_eight(u32 *line, u32 shift, u32 cover, u32 pixels)
{
    line[0] = PIXEL_WORD((PIXEL_WORD(line[0]) & ~(cover << shift)) | pixels << shift);

    if (shift != 0)
        line[TILE_WORDS] =
            PIXEL_WORD((PIXEL_WORD(line[TILE_WORDS]) & ~(cover >> (32 - shift))) | pixels >> (32 - shift));
}

static void next_line(struct GlyphPen *pen)
{
    pen->line++;

    if (((uptr)pen->line & 31) == 0)
        pen->line = (u32 *)((u8 *)pen->line + pen->nextRow);
}

/* Draws a row of one or two times eight pixels: drawn and next hold the two bits of each. */
static void draw_row(struct GlyphPen *pen, const u32 *drawn, const u32 *next, u32 parts, u32 lines)
{
    for (; lines != 0; lines--)
    {
        u32 i;

        for (i = 0; i < parts; i++)
        {
            u32 cover = drawn[i] * 15;

            draw_eight(pen->line + i * TILE_WORDS, pen->shift, cover, (pen->color & cover) + next[i]);
        }

        next_line(pen);
    }
}

static void draw_plain(struct GlyphPen pen, u32 height, const u32 *bitmap, u32 width, u32 lines)
{
    const u32 *right = bitmap + height / 2;
    u32 row;

    for (row = 0; row < height; row++)
    {
        const u32 *left = bitmap + row / 4 * 2;
        u32 bit = row & 3;
        u32 drawn[2];
        u32 next[2];

        drawn[0] = (left[0] >> bit) & pen.mask;
        next[0] = (left[1] >> bit) & pen.mask;

        if (width == 12)
        {
            u32 pixels = (right[row / 4] >> bit) & pen.mask;

            drawn[1] = pixels & 0xFFFF;
            next[1] = pixels >> 16;
        }
        else if (width == 16)
        {
            drawn[1] = (right[row / 4 * 2] >> bit) & pen.mask;
            next[1] = (right[row / 4 * 2 + 1] >> bit) & pen.mask;
        }

        draw_row(&pen, drawn, next, width == 8 ? 1 : 2, lines);
    }
}

/* Four of the eight pixels in a word, each twice */
static u32 double_pixels(u32 word)
{
    u32 out = 0;
    s32 i;

    for (i = 0; i < 4; i++)
        out |= ((word >> (i * 4)) & 0xF) * 0x11 << (i * 8);

    return out;
}

/* The left eight pixels in all rows, then the right ones */
static void draw_wide(struct GlyphPen pen, u32 height, const u32 *bitmap, u32 width, u32 lines)
{
    struct GlyphPen start = pen;
    u32 part;
    u32 row;

    for (part = 0; part < width; part += 8)
    {
        u32 isFour = width - part == 4;

        pen = start;
        pen.line += part * 2;

        for (row = 0; row < height; row++)
        {
            u32 drawn[2];
            u32 next[2];

            if (isFour)
            {
                drawn[0] = (double_pixels(bitmap[0]) >> (row & 3)) & pen.mask;
                next[0] = (double_pixels(bitmap[0] >> 16) >> (row & 3)) & pen.mask;
            }
            else
            {
                drawn[0] = (double_pixels(bitmap[0]) >> (row & 3)) & pen.mask;
                drawn[1] = (double_pixels(bitmap[0] >> 16) >> (row & 3)) & pen.mask;
                next[0] = (double_pixels(bitmap[1]) >> (row & 3)) & pen.mask;
                next[1] = (double_pixels(bitmap[1] >> 16) >> (row & 3)) & pen.mask;
            }

            draw_row(&pen, drawn, next, isFour ? 1 : 2, lines);

            if ((row & 3) == 3)
                bitmap += isFour ? 1 : 2;
        }
    }
}

#define DEFINE_GLYPH_ROUTINE(name, draw, width, lines)      \
    GLYPH_ROUTINE_PROTO(name)                               \
    {                                                       \
        struct GlyphPen pen;                                \
                                                            \
        pen.line = line;                                    \
        pen.color = color;                                  \
        pen.shift = shift;                                  \
        pen.nextRow = nextRow;                              \
        pen.mask = mask;                                    \
        draw(pen, height, bitmap, width, lines);            \
    }

DEFINE_GLYPH_ROUTINE(glyph_draw_8, draw_plain, 8, 1)
DEFINE_GLYPH_ROUTINE(glyph_draw_8_tall, draw_plain, 8, 2)
DEFINE_GLYPH_ROUTINE(glyph_draw_8_wide, draw_wide, 8, 1)
DEFINE_GLYPH_ROUTINE(glyph_draw_8_big, draw_wide, 8, 2)
DEFINE_GLYPH_ROUTINE(glyph_draw_12, draw_plain, 12, 1)
DEFINE_GLYPH_ROUTINE(glyph_draw_12_tall, draw_plain, 12, 2)
DEFINE_GLYPH_ROUTINE(glyph_draw_12_wide, draw_wide, 12, 1)
DEFINE_GLYPH_ROUTINE(glyph_draw_12_big, draw_wide, 12, 2)
DEFINE_GLYPH_ROUTINE(glyph_draw_16, draw_plain, 16, 1)
DEFINE_GLYPH_ROUTINE(glyph_draw_16_tall, draw_plain, 16, 2)
DEFINE_GLYPH_ROUTINE(glyph_draw_16_wide, draw_wide, 16, 1)
DEFINE_GLYPH_ROUTINE(glyph_draw_16_big, draw_wide, 16, 2)
