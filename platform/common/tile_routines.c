/* C versions of gfx/tile_draw.s and the used part of gfx/tile_shapes.s */

#include "global.h"
#include "platform/routines.h"

#define TILE_WORDS 8
#define ALL_ONES   0xFFFFFFFF

/* A shift of 0 to 32 bits, as on the ARM */
static u32 shift_right(u32 word, u32 bits)
{
    return bits < 32 ? word >> bits : 0;
}

static u32 *picture_line(u32 *picture, s32 x, s32 y, s32 stride)
{
    return picture + (y & ~7) * stride + (x & ~7) + (y & 7);
}

void tile_draw(u32 *picture, const u32 *tile, s32 x, s32 y, s32 stride)
{
    u32 shift = (x & 7) * 4;
    s32 i;

    for (i = 0; i < 8; i++)
    {
        u32 *line = picture_line(picture, x, y + i, stride);

        line[TILE_WORDS] = PIXEL_WORD(shift_right(PIXEL_WORD(tile[i]), 32 - shift));
        line[0] = PIXEL_WORD(PIXEL_WORD(tile[i]) << shift);
    }
}

void tile_draw_row(u32 *picture, const u32 *tiles, s32 x, s32 y, s32 stride, s32 count)
{
    u32 shift = (x & 7) * 4;
    s32 i;
    s32 k;

    for (i = 0; i < 8; i++)
    {
        u32 *line = picture_line(picture, x, y + i, stride);
        u32 carry = 0;

        for (k = 0; k < count; k++)
        {
            u32 word = PIXEL_WORD(tiles[k * TILE_WORDS + i]);

            line[k * TILE_WORDS] = PIXEL_WORD(carry | word << shift);
            carry = shift_right(word, 32 - shift);
        }

        line[count * TILE_WORDS] = PIXEL_WORD(carry);
    }
}

/* The pattern begins with the end of its first tile, so its last column is drawn once less. */
void tile_row_repeat_right(u32 *picture, const u32 *tiles, s32 x, s32 y, s32 stride, s32 n, s32 count)
{
    u32 shift = (x & 7) * 4;
    s32 i;
    s32 k;
    s32 column;

    for (i = 0; i < 8; i++)
    {
        u32 *line = picture_line(picture, x, y + i, stride);

        for (column = 0; column < n; column++)
        {
            u32 word = PIXEL_WORD(tiles[column * TILE_WORDS + i]);
            u32 next = PIXEL_WORD(tiles[(column + 1) % n * TILE_WORDS + i]);
            u32 out = shift_right(word, 32 - shift) | next << shift;

            for (k = 0; k < (column < n - 1 ? count : count - 1); k++)
                line[(k * n + column) * TILE_WORDS] = PIXEL_WORD(out);
        }
    }
}

void tile_repeat_right(u32 *picture, const u32 *tile, s32 x, s32 y, s32 stride, s32 count)
{
    s32 i;
    s32 k;

    for (i = 0; i < 8; i++)
    {
        u32 *line = picture_line(picture, x, y + i, stride);

        for (k = 0; k < count; k++)
            line[k * TILE_WORDS] = tile[i];
    }
}

void tile_repeat_down(u32 *picture, const u32 *tile, s32 x, s32 y, s32 stride, s32 count)
{
    tile_column_repeat_down(picture, tile, x, y, stride, 1, count);
}

void tile_column_repeat_down(u32 *picture, const u32 *tiles, s32 x, s32 y, s32 stride, s32 n, s32 count)
{
    u32 shift = (x & 7) * 4;
    s32 i;
    s32 k;

    for (i = 0; i < n * 8; i++)
    {
        u32 *line = picture_line(picture, x, y + i, stride);

        for (k = 0; k < count; k++)
        {
            line[TILE_WORDS] = PIXEL_WORD(shift_right(PIXEL_WORD(tiles[i]), 32 - shift));
            line[0] = PIXEL_WORD(PIXEL_WORD(tiles[i]) << shift);
            line += n * stride * TILE_WORDS;
        }
    }
}

void tile_run_copy(u32 *line, s32 stride, s32 x, s32 length, const u32 *pixels, s32 pixelsX)
{
    s32 width = stride * 8;
    u32 word;
    u32 start;
    u32 end;
    s32 up;
    s32 words;

    if (x + length <= 0 || x >= width)
        return;

    if (x < 0)
    {
        length += x;
        pixelsX -= x;
        x = 0;
    }

    if (length > width - x)
        length = width - x;

    line += (x >> 3) * TILE_WORDS;
    pixels += pixelsX >> 3;
    start = (x & 7) * 4;
    end = start + length * 4;
    up = start - (pixelsX & 7) * 4;

    word = (PIXEL_WORD(*line) & ~(ALL_ONES << start)) | PIXEL_WORD(*pixels) >> ((pixelsX & 7) * 4) << start;

    if (up < 0)
    {
        up += 32;
        pixels++;
        word |= PIXEL_WORD(*pixels) << up;
    }

    for (words = end >> 5; words > 0; words--)
    {
        *line = PIXEL_WORD(word);
        line += TILE_WORDS;
        word = shift_right(PIXEL_WORD(pixels[0]), 32 - up) | PIXEL_WORD(pixels[1]) << up;
        pixels++;
    }

    end &= 28;
    *line = PIXEL_WORD((word & ~(ALL_ONES << end)) | (PIXEL_WORD(*line) & ALL_ONES << end));
}

void tile_rect_fill(u32 *tiles, s32 stride, s32 x0, s32 y0, s32 x1, s32 y1, u32 pattern)
{
    u32 left = (x0 & 7) * 4;
    u32 right = (8 - (x1 & 7)) * 4;
    s32 x;
    s32 y;

    for (y = y0; y < y1; y++)
    {
        u32 *line = picture_line(tiles, x0, y, stride);
        u32 *last = picture_line(tiles, x1, y, stride);

        *line = PIXEL_WORD((PIXEL_WORD(*line) & ~(ALL_ONES << left)) | pattern << left);

        for (x = TILE_WORDS; line + x < last; x += TILE_WORDS)
            line[x] = PIXEL_WORD(pattern);

        *last = PIXEL_WORD((PIXEL_WORD(*last) & ~shift_right(ALL_ONES, right)) | shift_right(pattern, right));
    }
}
