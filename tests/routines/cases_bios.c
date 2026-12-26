/* Built twice, like cases.c. The affine functions are left out: mGBA has its own of them, in floating point. */

#include "cases.h"

#include "agb/libagbsyscall.h"

static u32 sWords[64];

static void fill_words(void)
{
    u32 i;

    for (i = 0; i < 64; i++)
        sWords[i] = next_random();
}

void run_bios_cases(void)
{
    static const s16 edges[] = {0, 1, -1, 2, 0x100, -0x100, 0x3FFF, 0x7FFF, -0x7FFF};
    u32 i;
    u32 k;

    for (i = 0; i < ARRAY_COUNT(edges); i++)
        for (k = 0; k < ARRAY_COUNT(edges); k++)
            put(arc_tan2(edges[i], edges[k]));

    for (i = 0; i < 1000; i++)
    {
        s16 x = next_random();
        s16 y = next_random();

        put(arc_tan2(x, y));
        put(arc_tan2(x >> 8, y >> 8));
    }

    for (i = 1; i <= 16; i++)
    {
        fill_words();
        cpu_set(sWords, sWords + 32, i);
        put_hash(sWords, 64);
        cpu_set(sWords, sWords + 32, i | CPU_SET_32BIT);
        put_hash(sWords, 64);
        cpu_set(sWords, sWords + 32, i | CPU_SET_SRC_FIXED);
        put_hash(sWords, 64);
        cpu_set(sWords, sWords + 32, i | CPU_SET_SRC_FIXED | CPU_SET_32BIT);
        put_hash(sWords, 64);
        cpu_fast_set(sWords, sWords + 32, i);
        put_hash(sWords, 64);
        cpu_fast_set(sWords, sWords + 32, i | CPU_SET_SRC_FIXED);
        put_hash(sWords, 64);
    }
}
