/* Built twice, for the GBA with the original assembly and for this computer with the C versions. */

#include "cases.h"

#include "../../platform/common/include/platform/routines.h"
#include "system/ram_routines.h"

#ifndef PORT
u8 *gMemRoutines;
u8 *gMathRoutines;
#endif

#define RESULT_COUNT  0x8000
#define PICTURE_WORDS (12 * 8 * 14)

u32 gResults[RESULT_COUNT] __attribute__((section("results")));

static const u32 sEdges[] = {
    0, 1, 2, 3, 7, 10, 0xFF, 0x100, 0xFFFF, 0x10000, 0x3FFFFFFF, 0x40000000, 0x7FFFFFFE, 0x7FFFFFFF,
    0x80000000, 0x80000001, 0xC0000000, 0xFFFF0000, 0xFFFFFF00, 0xFFFFFFF9, 0xFFFFFFFE, 0xFFFFFFFF};

static u32 sSeed;
static u32 sCount;
static u32 sBuffer[96];
static u32 sPictureSpace[PICTURE_WORDS + 8];
static u32 *sPicture; /* 32-byte aligned: tile_rect_fill finds the end of a tile by its address */

u32 next_random(void)
{
    sSeed = sSeed * 1664525 + 1013904223;
    return (sSeed >> 16) | (sSeed << 16);
}

void put(u32 result)
{
    gResults[sCount++] = result;
}

void put_hash(const void *words, u32 count)
{
    const u32 *word = words;
    u32 sum = 0;

    for (; count != 0; count--)
        sum = (sum << 5) + (sum >> 27) + (sum ^ *word++);

    put(sum);
}

static void put_buffer(void)
{
    put_hash(sBuffer, ARRAY_COUNT(sBuffer));
}

static void fill_buffer(void)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sBuffer); i++)
        sBuffer[i] = next_random();
}

static void test_math(u32 a, u32 b)
{
    put(UDIV(a, b));
    put(UMOD(a, b));
}

static void test_bits(void)
{
    uptr start = (uptr)sBuffer;
    uptr pos = start + (next_random() & 7);
    s16 bitsLeft = (next_random() & 7) + 1;
    u32 i;

    for (i = 0; i < 6; i++)
    {
        put(script_read_bits(&pos, &bitsLeft, (next_random() & 31) + 1));
        put((pos - start) << 8 | bitsLeft);
    }
}

static void test_palettes(void)
{
    u16 *colors = (u16 *)sBuffer;
    s32 level = (s32)(next_random() & 63) - 8;
    s32 count = (next_random() & 31) + 1;
    s32 first;
    s32 last;

    palette_blend(colors + 64, colors, colors + 32, count, level);
    put_buffer();
    palette_blend_to_color(colors + 96, colors, colors[0], count, level);
    put_buffer();

    first = next_random() & 15;
    last = first + (next_random() & 15) + 1;
    count = last + 1 + (next_random() & 3);
    level = next_random() & 63;
    palette_rotate(colors + 128, colors, first, last, count, level);
    put_buffer();
    palette_rotate(colors, colors, first, last, count, level);
    put_buffer();
}

static void put_picture(void)
{
    put_hash(sPicture, PICTURE_WORDS);
}

static void test_tiles(void)
{
    s32 x = next_random() & 31;
    s32 y = next_random() & 15;
    s32 stride = 9 + (next_random() & 3);
    s32 n = 2 + (next_random() & 1);
    s32 count = 1 + (next_random() & 1);
    s32 length;
    s32 start;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;

    tile_draw(sPicture, sBuffer, x, y, stride);
    put_picture();
    tile_draw_row(sPicture, sBuffer + 8, x, y + 9, stride, n);
    put_picture();
    tile_draw_row(sPicture, sBuffer + 16, x, y + 3, stride, 1);
    put_picture();
    tile_row_repeat_right(sPicture, sBuffer, x, y + 17, stride, n, count);
    put_picture();
    tile_repeat_right(sPicture, sBuffer + 24, x, y + 30, stride, count + 2);
    put_picture();
    tile_repeat_down(sPicture, sBuffer + 32, x, y, stride, count + 3);
    put_picture();
    tile_column_repeat_down(sPicture, sBuffer + 40, x, y, stride, n, count + 1);
    put_picture();

    length = (next_random() & 127) + 1;
    start = next_random() & 63;
    tile_run_copy(sPicture + y * 4, stride, x * 4 - 20, length, sBuffer, start);
    put_picture();

    x0 = next_random() & 31;
    y0 = next_random() & 31;
    x1 = (x0 & ~7) + 8 + (next_random() & 31);
    y1 = (y0 & ~7) + 8 + (next_random() & 31);
    tile_rect_fill(sPicture, stride, x0, y0, x1, y1, next_random());
    put_picture();
}

int run_cases(void)
{
    u32 i;
    u32 k;

#ifndef PORT
    gMemRoutines = iwram_fill;
    gMathRoutines = iwram_sqrt;
#endif

    sPicture = (u32 *)(((uptr)sPictureSpace + 31) & ~(uptr)31);
    sSeed = 1;
    sCount = 1;

    for (i = 0; i < ARRAY_COUNT(sEdges); i++)
    {
        put(USQRT(sEdges[i]));

        for (k = 0; k < ARRAY_COUNT(sEdges); k++)
            test_math(sEdges[i], sEdges[k]);
    }

    for (i = 0; i < 2000; i++)
    {
        u32 a = next_random();
        u32 b = next_random();

        put(USQRT(a));
        test_math(a, b);
        test_math(a, (s32)b >> (a & 31));
    }

    for (i = 0; i <= 40; i++)
    {
        fill_buffer();
        MEM_FILL(next_random(), sBuffer + 8, i * 4);
        put_buffer();

        if (i == 0)
            continue;

        for (k = 0; k <= 32; k += 4)
        {
            fill_buffer();
            MEM_COPY(sBuffer + 16, sBuffer + k, i * 4);
            put_buffer();
        }
    }

    for (i = 0; i < 500; i++)
    {
        fill_buffer();
        test_bits();
        test_palettes();
    }

    for (i = 0; i < 150; i++)
    {
        fill_buffer();
        test_tiles();
    }

    run_draw_cases();
    run_bios_cases();
    gResults[0] = sCount;
    return sCount;
}
