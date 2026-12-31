#include <string.h>

#include "global.h"
#include "platform/draw_routines.h"
#include "platform/hardware.h"
#include "platform/hit_total.h"
#include "platform/video.h"
#include "platform/view.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "text/text_printer.h"

#define SHOW_FRAMES  90
#define RISE_FRAMES  6
#define LINE_TILES   8
#define LABEL_HEIGHT 16
#define LABEL_Y      3
#define COLOUR       4 /* the one after it is the shadow */
#define DIGIT_WIDTH  8
#define DIGIT_HEIGHT 16
#define DIGITS_MAX   5
#define DIGIT_SIZE   (2 * TILE_SIZE_4BPP)
#define DIGITS       OBJ_TILES(0x49) /* those of the damage */
#define PALETTE      ((const u16 *)gHwPltt + 0x100 + 11 * 16)
#define GAP          3
#define LIGHT        5
#define DARK         12
#define TOP          24 /* below the line of text */

static const char *const sLabels[] = {"Total", "Total", "Gesamt", "Totale", "Total"};

static bool8 sCounts;
static u8 sFrames;
static u32 sHits;
static u32 sSum;
static u8 sDigits[10 * DIGIT_SIZE];
static u32 sLabel[LABEL_HEIGHT / 8 * LINE_TILES][8] __attribute__((aligned(32)));
static u32 sLabelWidth;

static void print_label(const char *text)
{
    const u32 *glyphs = gFonts[0][0];
    u32 size = *glyphs & 0xFF;
    u32 x = 1;

    memset(sLabel, 0, sizeof(sLabel));
    for (; *text != 0; text++)
    {
        glyph_draw_8(&sLabel[x / 8][LABEL_Y], GLYPH_HEIGHT(size), ALL_PIXELS(COLOUR), x % 8 * 4, (LINE_TILES - 1) * TILE_SIZE_4BPP,
                     glyphs + GLYPH_BITMAPS + (u8)*text * (size >> 4) * (size & 0xF), ALL_PIXELS(1));
        x += GLYPH_ADVANCE(glyphs, (u8)*text);
    }
    sLabelWidth = x + 1;
}

void hit_total_start(bool32 isBrosAttack)
{
    sCounts = gHelpsPlay && isBrosAttack;
    sHits = 0;
    sSum = 0;
    sFrames = 0;
}

void hit_total_add(s32 damage)
{
    if (!sCounts || damage <= 0)
        return;
    sHits++;
    sSum += damage;
}

void hit_total_end(void)
{
    if (sCounts && sHits > 1)
    {
        memcpy(sDigits, DIGITS, sizeof(sDigits));
        print_label(sLabels[gSys.lang < ARRAY_COUNT(sLabels) ? gSys.lang : 0]);
        sFrames = SHOW_FRAMES;
    }
    sCounts = FALSE;
}

static bool32 label_has(s32 x, s32 y)
{
    return x >= 0 && x < LINE_TILES * 8 && y >= 0 && y < LABEL_HEIGHT &&
           (PIXEL_WORD(sLabel[y / 8 * LINE_TILES + x / 8][y % 8]) >> x % 8 * 4 & 15) == COLOUR;
}

static bool32 label_is_near(s32 x, s32 y)
{
    s32 i;

    for (i = 0; i < 9; i++)
        if (label_has(x + i % 3 - 1, y + i / 3 - 1))
            return TRUE;
    return FALSE;
}

static void draw_digit(u16 *to, u32 digit)
{
    u32 x;
    u32 y;

    for (y = 0; y < DIGIT_HEIGHT; y++, to += gViewWidth)
        for (x = 0; x < DIGIT_WIDTH; x++)
        {
            u32 pixel = sDigits[digit * DIGIT_SIZE + y * 4 + x / 2] >> x % 2 * 4 & 15;

            if (pixel != 0)
                to[x] = PALETTE[pixel] & 0x7FFF;
        }
}

void hit_total_draw(u16 *picture)
{
    u32 digits[DIGITS_MAX];
    u32 count = 0;
    u32 sum = sSum;
    u32 rise;
    u16 *to;
    s32 x;
    s32 y;

    if (sFrames == 0)
        return;
    if (gViewShown.picture != PICTURE_BATTLE)
    {
        sFrames = 0;
        return;
    }
    if (!gDrawsBetween)
        sFrames--;

    do
    {
        digits[count++] = sum % 10;
        sum /= 10;
    } while (sum != 0 && count < DIGITS_MAX);

    rise = sFrames > SHOW_FRAMES - RISE_FRAMES ? sFrames - (SHOW_FRAMES - RISE_FRAMES) : 0;
    to = picture + (view_safe_y() + TOP + rise) * gViewWidth +
         gViewShown.left + (SCREEN_WIDTH - (sLabelWidth + GAP + count * DIGIT_WIDTH)) / 2;
    for (y = 0; y < LABEL_HEIGHT; y++)
        for (x = 0; x < (s32)sLabelWidth; x++)
            if (label_is_near(x, y))
                to[y * gViewWidth + x] = PALETTE[label_has(x, y) ? LIGHT : DARK] & 0x7FFF;
    to += sLabelWidth + GAP;
    while (count > 0)
    {
        draw_digit(to, digits[--count]);
        to += DIGIT_WIDTH;
    }
}
