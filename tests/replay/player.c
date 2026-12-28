/* Plays a recording in place of an input script. It is a list of records in little-endian: the keys and for how many
 * frames; or 0xFFFF, the number of an order and its three arguments of 32 bits. */

#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "platform/host/host.h"
#include "platform/view.h"
#include "player.h"

#ifdef BIG_ENDIAN
#undef BIG_ENDIAN
#endif

#ifdef GEKKO
void SYS_Report(const char *format, ...);
#define REPORT SYS_Report
#else
#define REPORT printf
#endif

static FILE *sFile;
static u32 sReportEvery = 10000;
static u32 sReportFrom;
static u32 sLookEvery;
static u32 sShow;

static u32 read_byte(void)
{
    static u8 buffer[0x8000];
    static size_t at;
    static size_t size;

    if (at == size)
    {
        size = fread(buffer, 1, sizeof(buffer), sFile);
        at = 0;
        if (size == 0)
        {
            REPORT("the recording has no end\n");
            exit(1);
        }
    }
    return buffer[at++];
}

static u32 read_half(void)
{
    u32 low = read_byte();

    return low | read_byte() << 8;
}

static u32 read_word(void)
{
    u32 low = read_half();

    return low | read_half() << 16;
}

static void report(const char *what)
{
    char text[400] = "";

    state_describe(text);
    REPORT("%s %u %08x %s\n", what, (unsigned)gFrame, gReplaySum, text);
    fflush(stdout);
}

bool __wrap_play_load(const char *inputs, const char *outDir)
{
    sFile = fopen(inputs, "rb");
    return sFile != NULL;
}

static void show(const u16 *pixels)
{
    u32 x;
    u32 y;

    for (y = 0; y < gViewHeight; y++)
        for (x = 0; x < gViewWidth; x += 40)
        {
            char text[161] = "";
            u32 i;

            for (i = 0; i < 40 && x + i < gViewWidth; i++)
                sprintf(text + i * 4, "%04x", pixels[y * gViewWidth + x + i] & 0x7FFF);
            REPORT("PART %u %u %u %s\n", (unsigned)gFrame, (unsigned)x, (unsigned)y, text);
        }
}

/* Sound takes long: only the last tenth before each picture has it. */
static void look(const u16 *pixels)
{
    if (pixels != NULL && gFrame == sShow)
        show(pixels);
    if (sLookEvery != 0 && gFrame % sLookEvery == 0)
    {
        state_look(pixels);
        REPORT("LOOK %u %08x %08x\n", (unsigned)gFrame, gPictureSum, gSoundSum);
        gSoundSum = 0;
    }
    gDraws = gFrame + 1 == sShow || (sLookEvery != 0 && (gFrame + 1) % sLookEvery == 0);
    gHears = sLookEvery != 0 && gFrame % sLookEvery >= sLookEvery - sLookEvery / 10;
}

static void read_order(void)
{
    u32 order = read_half();
    int a = read_word();
    int b = read_word();
    int c = read_word();

    if (order == ORDER_END)
    {
        report("END");
        exit(0);
    }
    if (order == ORDER_REPORT)
    {
        sReportEvery = a;
        sReportFrom = b;
        return;
    }
    if (order == ORDER_LOOK)
        sLookEvery = a;
    if (order == ORDER_SHOW)
        sShow = a;
#ifdef _WIN32
    if (order == ORDER_SPELL)
    {
        DWORD before;

        VirtualProtect((void *)SPELL_SCRIPT, SPELL_LENGTH, PAGE_READWRITE, &before);
    }
#endif
    state_order(order, a, b, c);
}

u32 __wrap_play_frame(const u16 *pixels)
{
    static u32 keys;
    static u32 left;

    state_sum();
    while (left == 0)
    {
        keys = read_half();
        if (keys == 0xFFFF)
            read_order();
        else
            left = read_half();
    }
    look(pixels);
    if (gFrame >= sReportFrom && gFrame % sReportEvery == 0)
        report("AT");
    left--;
    return keys;
}
