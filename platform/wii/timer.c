#include <stdio.h>

#include "global.h"
#include "struct/room.h"
#include "platform/view.h"
#include "timer.h"

#define TICKS_PER_MS  60750
#define SECONDS_MAX   14400
#define FRAMES        60
#define TENTHS(ticks) ((u32)((ticks) / (TICKS_PER_MS / 10)))

struct Second
{
    u16 room;
    u16 width;
    u16 average; /* tenths of a millisecond, like the next two */
    u16 chip;    /* the part of it for the graphics chip */
    u16 worst;
    u16 dropped;
};

extern void *gRoom;

static struct Second sSeconds[SECONDS_MAX];
static u32 sCount;
static u64 sStart;
static u64 sDrawn;
static u64 sSum;
static u64 sChipSum;
static u64 sWorst;
static u32 sFrames;
static u32 sPictures;
static u32 sDropped;
static u32 sDroppedInAll;
static char sText[32] = "0.0 0.0 0";

static u64 now(void)
{
    return __builtin_ppc_get_timebase();
}

void timer_start(void)
{
    sStart = now();
}

void timer_drawn(void)
{
    sDrawn = now();
}

static void end_second(void)
{
    struct Second second = {0};
    u32 pictures = sPictures != 0 ? sPictures : 1;

    second.room = gRoom != NULL ? ((struct Room *)gRoom)->room : 0;
    second.width = gViewWidth;
    second.average = TENTHS(sSum / pictures);
    second.chip = TENTHS(sChipSum / pictures);
    second.worst = sWorst < 0xFFFF * (TICKS_PER_MS / 10) ? TENTHS(sWorst) : 0xFFFF;
    second.dropped = sDropped;
    if (sCount < SECONDS_MAX)
        sSeconds[sCount++] = second;

    sDroppedInAll += sDropped;
    snprintf(sText, sizeof(sText), "%u.%u %u.%u %u", second.average / 10, second.average % 10, second.worst / 10,
             second.worst % 10, (unsigned)sDroppedInAll);
    sSum = sChipSum = sWorst = 0;
    sFrames = sPictures = sDropped = 0;
}

void timer_stop(bool hasPicture, bool isLate)
{
    if (hasPicture)
    {
        u64 end = now();

        sSum += end - sStart;
        sChipSum += end - sDrawn;
        if (sWorst < end - sStart)
            sWorst = end - sStart;
        sPictures++;
    }
    sDropped += isLate;
    if (++sFrames == FRAMES)
        end_second();
}

const char *timer_text(void)
{
    return sText;
}

void timer_write(const char *path)
{
    FILE *file = fopen(path, "w");
    u32 i;

    if (file == NULL)
        return;

    fprintf(file, "second room width average chip worst dropped (tenths of a millisecond)\n");
    for (i = 0; i < sCount; i++)
        fprintf(file, "%u %u %u %u %u %u %u\n", (unsigned)i, sSeconds[i].room, sSeconds[i].width, sSeconds[i].average,
                sSeconds[i].chip, sSeconds[i].worst, sSeconds[i].dropped);
    fclose(file);
}
