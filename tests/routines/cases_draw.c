/* The routines for texts, minigames and packed data */

#include "cases.h"

#ifndef PORT
#define PORT /* the routines are declared with their types */
#endif

#include "../../platform/common/include/platform/draw_routines.h"
#include "struct/dialog_window.h"
#include "struct/rope_jump.h"

#define PICTURE_WORDS (32 * 12 * 8)

typedef GLYPH_ROUTINE_PROTO((*GlyphFn));

static const GlyphFn sGlyphs[] = {
    glyph_draw_8, glyph_draw_8_tall, glyph_draw_8_wide, glyph_draw_8_big, glyph_draw_12, glyph_draw_12_tall,
    glyph_draw_12_wide, glyph_draw_12_big, glyph_draw_16, glyph_draw_16_tall, glyph_draw_16_wide, glyph_draw_16_big};

static u32 sPictureSpace[PICTURE_WORDS + 8];
static u32 *sPicture;
static u32 sWords[80];
static s32 sSpans[128 * 2];
static struct Rope sRope;
static u8 sPacked[1024];
static u8 sUnpacked[0x400 + 0x3000] ALIGNED(4);

static s32 random_place(void)
{
    return (s32)(next_random() & 255) - 64;
}

static void random_points(struct Vec2 *points, s32 count)
{
    s32 i;

    for (i = 0; i < count; i++)
    {
        points[i].x = random_place();
        points[i].y = random_place();
    }
}

static void test_glyph(GlyphFn draw)
{
    u32 x = next_random() & 31;
    u32 y = next_random() & 15;
    u32 height = ((next_random() & 3) + 1) * 4;
    u32 color = (next_random() & 15) * 0x11111111;
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sWords); i++)
        sWords[i] = next_random();

    draw(sPicture + (y >> 3) * 16 * 8 + (x & ~7) + (y & 7), height, color, (x & 7) * 4, 15 * 32, sWords, 0x11111111);
}

static void test_canvas(void)
{
    struct Vec2 points[4];
    s32 rect[4];
    s32 i;

    for (i = 0; i < 4; i++)
        rect[i] = random_place();

    fill_rect_4bpp_clip(sPicture, rect, next_random());
    random_points(points, 3);
    points[3] = points[0];
    span_clear_rows(sSpans, 10000, -10000);

    for (i = 0; i < 3; i++)
        span_extents_line(sSpans, points + i);

    put_hash(sSpans, ARRAY_COUNT(sSpans));
    span_fill_rows(sPicture, sSpans, next_random());
    random_points(points, 4);
    line_3px_4bpp(sPicture, points, next_random());
    line_1px_4bpp(sPicture, points + 2, next_random());
    random_points(points, 3);
    dot3x3_4bpp_clip(sPicture, points[0].x, points[0].y, next_random());
    dot2x2_4bpp_clip(sPicture, points[1].x, points[1].y, next_random());
    pixel_4bpp_clip(sPicture, points[2].x, points[2].y, next_random() & 15);
    put_hash(sPicture, 16 * 16 * 8);
}

static void test_dialog(void)
{
    struct DialogFrame frame;
    u32 i;

    for (i = 0; i < 9 * 8; i++)
        sWords[i] = next_random();

    frame.tiles = (u8 *)sPicture;
    frame.frameTiles = (u32 (*)[8])sWords;
    frame.x = 0;
    frame.y = 0;
    frame.width = next_random() & 31;
    frame.height = next_random() % 13;
    dialog_frame_draw(&frame);
    put_hash(sPicture, PICTURE_WORDS);
}

static void test_rope(void)
{
    struct Vec3 near;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
    {
        sRope.points[i].x = i * 0xA00 + (next_random() & 0xFF);
        sRope.points[i].y = -(s32)(next_random() & 0x3FFF);
        sRope.points[i].z = next_random() & 0xFFF;
        sRope.velocities[i].x = (s32)(next_random() & 0x3FF) - 0x200;
        sRope.velocities[i].y = (s32)(next_random() & 0x3FF) - 0x200;
        sRope.velocities[i].z = (s32)(next_random() & 0x3FF) - 0x200;
    }

    sRope.gravity = 0x40;
    sRope.damping = 0xF0;
    sRope.segmentLength = 0xA00 + (next_random() & 0x1FF);

    for (i = 0; i < 20; i++)
    {
        rope_move(&sRope);
        put_hash(&sRope, ROPE_POINTS * 9);
    }

    near = sRope.points[next_random() & 7];
    put(rope_stop_points_near(&sRope, &near.x, 0x1000000));
    put_hash(&sRope, ROPE_POINTS * 9);
}

static void test_decompress(void)
{
    u8 *out = sPacked;
    u32 extra = next_random() & 3;
    u32 i;
    u32 k;

    for (i = 0; i < sizeof(sUnpacked); i++)
        sUnpacked[i] = i < 0x400 ? next_random() : 0xEE;

    *out++ = extra << 6;

    for (i = 0; i < extra; i++)
        *out++ = next_random();

    for (i = 0; i < 24; i++)
    {
        u32 command = next_random() & 0xFF;
        u32 follow = 1;

        if (command == 0x7F)
            command = 0x7E;

        *out++ = command;

        if (command >= 0x80 && (command & 0x60) <= 0x20)
            follow = (command & 0x1F) + 1;
        else if (command >= 0xE0 && command != 0xFF)
            follow = 0;

        for (k = 0; k < follow; k++)
            *out++ = next_random();
    }

    *out++ = 0x7F;
    *out++ = 0xFF;
    decompress(sPacked, sUnpacked + 0x400);
    put_hash(sUnpacked, sizeof(sUnpacked) / 4);
}

void run_draw_cases(void)
{
    u32 i;

    sPicture = (u32 *)(((uptr)sPictureSpace + 31) & ~(uptr)31);

    for (i = 0; i < 600; i++)
    {
        test_glyph(sGlyphs[i % ARRAY_COUNT(sGlyphs)]);
        put_hash(sPicture, 16 * 8 * 8);
    }

    for (i = 0; i < 150; i++)
        test_canvas();

    for (i = 0; i < 30; i++)
        test_dialog();

    for (i = 0; i < 15; i++)
        test_rope();

    for (i = 0; i < 40; i++)
        test_decompress();
}
