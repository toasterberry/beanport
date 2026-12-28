/* The search by coverage: goes back to states where something ran for the first time and plays on from there with other
 * presses. The game's code is compiled with a call of __sanitizer_cov_trace_pc in every block. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "bot.h"

#define COVERAGE 0x1000000
#define CODE_AT  0x40000000ull

/* By address: bit 0, it ran at some time; bit 1, since the search began */
static unsigned char sRan[COVERAGE];
static int sNewBlocks, sBlocksHere;

void __sanitizer_cov_trace_pc(void)
{
    unsigned char *block = &sRan[((unsigned long long)__builtin_return_address(0) - CODE_AT) % COVERAGE];

    if (*block & 2)
        return;
    if (!(*block & 1))
        sNewBlocks++;
    sBlocksHere++;
    *block |= 3;
}

static void coverage_begin(void)
{
    int i;

    for (i = 0; i < COVERAGE; i++)
        sRan[i] &= 1;
    sBlocksHere = 0;
}

struct Seed
{
    int snap, tries, gain; /* what ran there was new to all searches */
};
#define SEEDS 6000
static struct Seed sSeeds[SEEDS];
static int sSeedCount;
static int sNewCount, sCrashCount;
static unsigned long long sCrashSeen[64];

static void seed_add(int gain)
{
    int i, worst = -1;

    if (sSeedCount == SEEDS || snap_bytes() > 1200ll << 20)
    {
        for (i = 0; i < sSeedCount; i++)
            if (!sSeeds[i].gain && (worst < 0 || sSeeds[i].tries > sSeeds[worst].tries))
                worst = i;
        if (worst < 0)
            worst = rnd(sSeedCount);
        snap_drop(sSeeds[worst].snap);
    }
    else
        worst = sSeedCount++;
    sSeeds[worst].snap = snap_take();
    sSeeds[worst].tries = 0;
    sSeeds[worst].gain = gain;
}

static int seed_pick(void)
{
    int k, best = -1, n = sSeedCount;

    if (n > 20 && rnd(3) == 0)
        return n - 1 - rnd(20);
    for (k = 0; k < 6; k++)
    {
        int i = rnd(n);

        if (best < 0 || sSeeds[i].tries - sSeeds[i].gain * 40 < sSeeds[best].tries - sSeeds[best].gain * 40)
            best = i;
    }
    return best;
}

/* One frame; 0: it is no use going on, 2: something new ran */
static int try_frame(int keys, const char *dir)
{
    char p[512];
    int was = sNewBlocks, local = sBlocksHere;

    frame(keys);
    if (gCrashed)
    {
        FILE *f;
        int i;
        const char *a = strstr(gCrashText, " at ");
        unsigned long long at = a ? strtoull(a + 4, NULL, 16) : 0;

        if (strstr(gCrashText, "freeze"))
            at &= ~0xFFFull;
        for (i = 0; i < sCrashCount; i++)
            if (sCrashSeen[i] == at)
                return 0;
        if (sCrashCount < 64)
            sCrashSeen[sCrashCount++] = at;
        snprintf(p, sizeof(p), "%s/crash_%d.mov", dir, sCrashCount);
        moves_save(p);
        snprintf(p, sizeof(p), "%s/log.txt", dir);
        f = fopen(p, "a");
        if (f != NULL)
        {
            fprintf(f, "%s frame %d room %x file crash_%d.mov\n", gCrashText, gBotFrame, gState.room, sCrashCount);
            fclose(f);
        }
        return 0;
    }
    if (sNewBlocks != was)
    {
        sNewCount++;
        snprintf(p, sizeof(p), "%s/new_%d.mov", dir, sNewCount);
        moves_save(p);
        seed_add(1);
        return 2;
    }
    if (sBlocksHere != local)
    {
        seed_add(0);
        return 2;
    }
    return 1;
}

static int random_keys(void)
{
    static const int dirs[8] = {KEY_up, KEY_down, KEY_left, KEY_right, KEY_up | KEY_right, KEY_down | KEY_right,
                                KEY_down | KEY_left, KEY_up | KEY_left};
    int k = 0;

    if (rnd(2))
        k |= dirs[rnd(8)];
    if (rnd(5) < 2)
        k |= KEY_a;
    if (rnd(5) < 2)
        k |= KEY_b;
    if (rnd(12) == 0 && (k & (KEY_a | KEY_b)) != (KEY_a | KEY_b))
        k |= KEY_start;
    if (rnd(12) == 0)
        k |= KEY_l;
    if (rnd(12) == 0)
        k |= KEY_r;
    if (rnd(40) == 0)
        k |= KEY_select;
    return k;
}

static void random_run(int seconds, const char *dir)
{
    LARGE_INTEGER f, t0, t;
    long long frames = gTotalFrames;
    int episodes = 0;

    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    coverage_begin();
    sSeedCount = 0;
    seed_add(0);
    for (;;)
    {
        int s, policy = rnd(8), length, i, k = 0, hold = 0, ok = 1, d1, d2, press;

        QueryPerformanceCounter(&t);
        if ((t.QuadPart - t0.QuadPart) / f.QuadPart >= seconds)
            break;
        if (snap_is_full())
            break;
        s = seed_pick();
        sSeeds[s].tries++;
        snap_go(sSeeds[s].snap);
        episodes++;
        length = 1 << (4 + rnd(7));
        length += rnd(length);
        if (policy == 7)
            length *= 2;
        d1 = 1 + rnd(40);
        d2 = 1 + rnd(12);
        press = rnd(3) == 0 ? KEY_a | KEY_b : rnd(2) ? KEY_a : KEY_b;
        for (i = 0; i < length && ok; i++)
        {
            switch (policy)
            {
            case 0:
            case 1:
                if (hold-- <= 0)
                {
                    k = random_keys();
                    hold = 1 + rnd(policy ? 40 : 8);
                }
                break;
            case 2: /* the same button in a rhythm */
                k = i % (d1 + d2) < d1 ? 0 : press;
                break;
            case 3: /* one after the other */
                k = i % (d1 + d2) < d1 ? 0 : (i / (d1 + d2)) & 1 ? KEY_a : KEY_b;
                break;
            case 4: /* one press, perhaps again */
                k = i < d1 ? 0 : i < d1 + d2 ? press : 0;
                if (i == d1 + d2 + 40 && rnd(2))
                {
                    i = -1;
                    d1 = 1 + rnd(60);
                    press = rnd(2) ? KEY_a : KEY_b;
                    length -= 60;
                }
                if (length <= 0)
                    ok = 0;
                break;
            case 5: /* menus */
                if (hold-- <= 0)
                {
                    k = k ? 0 : rnd(3) ? 16 << rnd(4) : press;
                    hold = k ? 2 : 4 + rnd(14);
                }
                break;
            case 6: /* hold, let go */
                k = i < d1 * 3 ? press : 0;
                break;
            default: /* wait */
                k = 0;
                break;
            }
            ok = ok ? try_frame(k, dir) : 0;
            if (ok == 2)
            {
                i = 0;
                if (rnd(4) == 0)
                    policy = rnd(8);
            }
        }
    }
    printf("%d episodes, %lld frames, %d seeds, %d blocks here, %d times new, %d crashes\n", episodes,
           gTotalFrames - frames, sSeedCount, sBlocksHere, sNewCount, sCrashCount);
}

/* From every state with new code: each button after every delay */
static void timing_run(int seconds, const char *dir)
{
    static const int keys[3] = {KEY_a, KEY_b, KEY_a | KEY_b};
    LARGE_INTEGER f, t0, t;
    long long frames = gTotalFrames;
    int s = 0, k, d, i, over = 0, turn = 0, front = 0;
    static unsigned char done[SEEDS];

    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    coverage_begin();
    sSeedCount = 0;
    seed_add(0);
    memset(done, 0, sizeof(done));
    for (; !over; turn++) /* by turns the oldest and the newest */
    {
        while (front < sSeedCount && done[front])
            front++;
        if (front >= sSeedCount)
            break;
        if (turn % 3)
        {
            for (s = sSeedCount - 1; done[s]; s--)
                ;
        }
        else
            s = front;
        done[s] = 1;
        for (d = 0; d <= 70 && !over; d++)
            for (k = 0; k < 5; k++) /* 3, 4: hold A or B, let go */
            {
                snap_go(sSeeds[s].snap);
                if (k > 2)
                {
                    for (i = 0; i < d * 4 + 50; i++)
                        if (!try_frame(i < d * 4 ? keys[k - 3] : 0, dir))
                            break;
                }
                else
                    for (i = 0; i < d + 50; i++)
                        if (!try_frame(i < d || i >= d + (d & 1 ? 2 : 10) ? 0 : keys[k], dir))
                            break;
                QueryPerformanceCounter(&t);
                if ((t.QuadPart - t0.QuadPart) / f.QuadPart >= seconds)
                {
                    over = 1;
                    break;
                }
            }
    }
    printf("%d of %d seeds, %lld frames, %d blocks here, %d times new, %d crashes\n", turn, sSeedCount,
           gTotalFrames - frames, sBlocksHere, sNewCount, sCrashCount);
}

int random_command(const char *name, const char *line)
{
    char text[512] = "";
    int a = 0, b = 0, i;
    FILE *file;

    if (strcmp(name, "covload") == 0) /* FILE: these blocks aren't new */
    {
        static unsigned char ran[COVERAGE];

        sscanf(line, "%*s %511s", text);
        file = fopen(text, "rb");
        if (file != NULL)
        {
            fread(ran, 1, COVERAGE, file);
            fclose(file);
            for (i = 0; i < COVERAGE; i++)
                sRan[i] |= ran[i] & 1;
        }
        printf(file != NULL ? "ok\n" : "-1\n");
    }
    else if (strcmp(name, "covsave") == 0)
    {
        sscanf(line, "%*s %511s", text);
        file = fopen(text, "wb");
        for (i = 0; i < COVERAGE; i++)
            a += sRan[i] & 1;
        if (file != NULL)
        {
            fwrite(sRan, 1, COVERAGE, file);
            fclose(file);
        }
        printf("%d\n", a);
    }
    else if (strcmp(name, "random") == 0)
    /* SECONDS DIR SEED: DIR gets new_N.mov where new blocks ran, crash_N.mov and log.txt */
    {
        sscanf(line, "%*s %d %511s %d", &a, text, &b);
        while (b-- > 0)
            rnd(2);
        random_run(a, text);
    }
    else if (strcmp(name, "timing") == 0) /* SECONDS DIR */
    {
        sscanf(line, "%*s %d %511s", &a, text);
        timing_run(a, text);
    }
    else
        return 0;
    return 1;
}
