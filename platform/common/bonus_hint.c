#include "global.h"
#include "battle/level_up.h"
#include "battle/tile_window.h"
#include "gfx/archive.h"
#include "math/mt19937.h"
#include "platform/bonus_hint.h"
#include "struct/battle_work.h"
#include "struct/party.h"
#include "struct/world.h"

#define STATS    6
#define ROLLS    128
#define COLUMN   21 /* in tiles, right of the numbers */
#define ROW(stat) ((stat) * 2 + 5)

bool8 gHintsBonus;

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

void bonus_hint_show(u32 hero)
{
    u32 sums[STATS];
    u32 most = 0;
    u32 least = ~0;
    u32 i;

    if (!gHintsBonus)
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
        if (sums[i] == most)
            tile_window_copy_rect(gWorld->tileWindow, 1, COLUMN, ROW(i), 2, 2,
                                  BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]), TILEMAP_PALETTE(8));
}

void bonus_hint_hide(void)
{
    u32 i;

    if (!gHintsBonus)
        return;

    for (i = 0; i < STATS; i++)
        tile_window_clear_rect(gWorld->tileWindow, 1, COLUMN, ROW(i), 2, 2);
}
