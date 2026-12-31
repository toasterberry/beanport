#include "global.h"
#include "battle/level_up.h"
#include "battle/tile_window.h"
#include "gfx/archive.h"
#include "gfx/tile_heap.h"
#include "math/mt19937.h"
#include "platform/bonus_hint.h"
#include "platform/view.h"
#include "struct/battle_work.h"
#include "struct/party.h"
#include "struct/tile_window.h"
#include "struct/world.h"
#include "system/ram_routines.h"

#define STATS    6
#define ROLLS    128
#define MAP      1
#define COLUMN   17 /* in tiles, between the names and the numbers */
#define SHIFT    3  /* pixels, so that the star is in the middle there */
#define STAR     2  /* its place in the border's picture, after the larger one */
#define PALETTE  8
#define TILES(n)  BG_TILES(2, n)
#define ROW(stat) ((stat) * 2 + 5)
#define STAR_SIZE (4 * TILE_SIZE_4BPP)

static u32 sum_rolls(u32 stat, u32 hero)
{
    static struct Mt19937 random;
    struct Mt19937 *kept = gRandomState;
    u8 digits[BONUS_DIGIT_COUNT];
    u32 sum = 0;
    u32 i;
    u32 k;

    mt19937_seed(&random, 1); /* the same numbers for each stat */
    for (i = 0; i < ROLLS; i++)
    {
        bonus_digits_roll(digits, gParty->bros[hero].level, gWorkBuf->after.list, gWorkBuf->gains.list, stat, hero);
        for (k = 0; k < BONUS_DIGIT_COUNT; k++)
            sum += digits[k];
    }
    gRandomState = kept;
    return sum;
}

#define STAR_CELLS ((const u16 *)BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]) + STAR)

static u32 star_pixel(u32 x, u32 y)
{
    u32 cell = STAR_CELLS[y / 8 * TILE_WINDOW_MAP_WIDTH + x / 8];
    u32 column = cell & TILEMAP_HFLIP ? 7 - x % 8 : x % 8;
    u32 row = cell & TILEMAP_VFLIP ? 7 - y % 8 : y % 8;

    return ((const u8 *)TILES(cell & 0x3FF))[row * 4 + column / 2] >> column % 2 * 4 & 15;
}

static u8 *sStar;

static void make_star(u8 *tiles)
{
    u32 x;
    u32 y;

    MEM_FILL(0, tiles, STAR_SIZE);
    for (y = 0; y < 16; y++)
        for (x = SHIFT; x < 16; x++)
            tiles[(y / 8 * 2 + x / 8) * TILE_SIZE_4BPP + y % 8 * 4 + x % 8 / 2] |= star_pixel(x - SHIFT, y) << x % 2 * 4;
}

/* Numbers with three digits take the place of the star. */
static u32 find_column(u32 stat)
{
    return gWorkBuf->after.list[stat] >= 100 ? COLUMN - 1 : COLUMN;
}

void bonus_hint_show(u32 hero)
{
    u32 sums[STATS];
    u32 most = 0;
    u32 least = ~0;
    struct TileWindow *window = gWorld->tileWindow;
    u16 cells[TILE_WINDOW_MAP_WIDTH + 2];
    u32 i;
    u32 k;

    if (!gHelpsPlay)
        return;

    for (i = 0; i < STATS; i++)
    {
        sums[i] = sum_rolls(i, hero);
        if (sums[i] > most)
            most = sums[i];
        if (sums[i] < least)
            least = sums[i];
    }
    for (i = 0; i < STATS && least != most; i++)
    {
        if (sums[i] != most)
            continue;
        if (sStar == NULL)
        {
            sStar = (u8 *)tile_heap_alloc(window->tileHeaps[MAP], STAR_SIZE);
            if (sStar == NULL)
                return;
            make_star(sStar);
            for (k = 0; k < 4; k++)
                cells[k / 2 * TILE_WINDOW_MAP_WIDTH + k % 2] = ((uptr)sStar - (uptr)TILES(0)) / TILE_SIZE_4BPP + k;
        }
        tile_window_copy_rect(window, MAP, find_column(i), ROW(i), 2, 2, cells,
                              (STAR_CELLS[0] & 0xF000) + TILEMAP_PALETTE(PALETTE));
    }
}

void bonus_hint_hide(void)
{
    u32 i;

    if (sStar == NULL)
        return;

    tile_heap_free(gWorld->tileWindow->tileHeaps[MAP], (uptr)sStar);
    sStar = NULL;
    for (i = 0; i < STATS; i++)
        tile_window_clear_rect(gWorld->tileWindow, MAP, find_column(i), ROW(i), 2, 2);
}
