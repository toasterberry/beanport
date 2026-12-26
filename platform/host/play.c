/* Playing from a file, for tests: the same inputs give the same pictures on every platform. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "platform/view.h"

static const char *const sKeyNames[KEY_COUNT] = {"A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L", "SKIP"};

struct Event
{
    u32 frame;
    s32 keys; /* -1: capture */
};

static struct Event *sEvents;
static u32 sEventCount;
static const char *sOutDir;

u32 gFrame;

u32 checksum(const u8 *data, u32 size)
{
    u32 crc = ~0u;
    u32 i;

    for (i = 0; i < size; i++)
    {
        int bit;

        crc ^= data[i];
        for (bit = 0; bit < 8; bit++)
            crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
    }

    return ~crc;
}

bool play_load(const char *inputs, const char *outDir)
{
    FILE *file = fopen(inputs, "r");
    char line[256];

    if (file == NULL)
        return false;

    sOutDir = outDir;
    while (fgets(line, sizeof(line), file) != NULL)
    {
        struct Event event = {0, -1};
        char kind[16];
        char keys[128] = "";
        char *name;
        unsigned int frame;
        int i;

        line[strcspn(line, "#")] = 0;
        if (sscanf(line, "%u %15s %127s", &frame, kind, keys) < 2)
            continue;

        event.frame = frame;
        if (strcmp(kind, "keys") == 0)
        {
            event.keys = 0;
            for (name = strtok(keys, "+"); name != NULL; name = strtok(NULL, "+"))
                for (i = 0; i < KEY_COUNT; i++)
                    if (strcmp(name, sKeyNames[i]) == 0)
                        event.keys |= 1 << i;
        }

        sEvents = realloc(sEvents, (sEventCount + 1) * sizeof(*sEvents));
        sEvents[sEventCount++] = event;
    }
    fclose(file);
    return true;
}

static void put32(u8 *to, u32 value)
{
    to[0] = value;
    to[1] = value >> 8;
    to[2] = value >> 16;
    to[3] = value >> 24;
}

/* A bitmap of 24 bits */
static void save_picture(const u16 *pixels)
{
    static u8 file[54 + (VIEW_WIDTH_MAX + 1) * VIEW_HEIGHT_MAX * 3];
    u32 rowSize = (gViewWidth * 3 + 3) & ~3;
    u32 size = 54 + rowSize * gViewHeight;
    char path[1024];
    u8 *out = file + 54;
    FILE *stream;
    u32 x;
    s32 y;

    file[0] = 'B';
    file[1] = 'M';
    put32(file + 2, size);
    put32(file + 10, 54);
    put32(file + 14, 40);
    put32(file + 18, gViewWidth);
    put32(file + 22, gViewHeight);
    put32(file + 26, 1 | 24 << 16);
    for (y = gViewHeight - 1; y >= 0; y--)
    {
        out = file + 54 + (gViewHeight - 1 - y) * rowSize;
        for (x = 0; x < gViewWidth; x++)
        {
            u32 colour = pixels[y * gViewWidth + x];
            s32 shift;

            for (shift = 10; shift >= 0; shift -= 5)
                *out++ = (colour >> shift & 31) << 3 | (colour >> shift & 31) >> 2;
        }
    }

    snprintf(path, sizeof(path), "%s/%06u.bmp", sOutDir, (unsigned)gFrame);
    stream = fopen(path, "wb");
    if (stream == NULL)
        return;
    fwrite(file, 1, size, stream);
    fclose(stream);
}

bool play_captures(void)
{
    u32 i;

    for (i = 0; i < sEventCount; i++)
        if (sEvents[i].frame == gFrame && sEvents[i].keys < 0)
            return true;
    return false;
}

u32 play_frame(const u16 *pixels)
{
    static u32 keys;
    bool more = false;
    u32 i;

    for (i = 0; i < sEventCount; i++)
    {
        more |= sEvents[i].frame > gFrame;
        if (sEvents[i].frame != gFrame)
            continue;
        if (sEvents[i].keys >= 0)
            keys = sEvents[i].keys;
        else if (pixels != NULL)
            save_picture(pixels);
    }

    if (!more)
        exit(0);
    return keys;
}
