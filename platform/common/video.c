/* The GBA's picture hardware. */

#include "global.h"
#include "platform/video.h"

#define IO(offset)  (*(vu16 *)(gHwIo + (offset)))
#ifdef BIG_ENDIAN_PORT
#define IO32(offset) (*(vu32 *)(gHwIo + (offset)))
#else
#define IO32(offset) (IO(offset) | (u32)IO((offset) + 2) << 16)
#endif
#define VRAM16(offset) (*(const u16 *)(gHwVram + (offset)))
#define PLTT16(index)  (((const u16 *)gHwPltt)[index])

enum
{
    IO_DISPCNT = 0x00,
    IO_BGCNT = 0x08,
    IO_BGHOFS = 0x10,
    IO_BGVOFS = 0x12,
    IO_BG2PA = 0x20,
    IO_BG2X = 0x28,
    IO_WINH = 0x40,
    IO_WINV = 0x44,
    IO_WININ = 0x48,
    IO_WINOUT = 0x4A,
    IO_MOSAIC = 0x4C,
    IO_BLDCNT = 0x50,
    IO_BLDALPHA = 0x52,
    IO_BLDY = 0x54
};

#define CLEAR        0x8000 /* a pixel that shows nothing */
#define BG_TILE_AREA 0x10000
#define OBJ_AREA     0x10000

enum Layer
{
    LAYER_OBJ = 4,
    LAYER_BACKDROP,
    LAYER_EFFECTS = LAYER_BACKDROP, /* in a window's mask */
    LAYER_COUNT
};

struct ObjPixel
{
    u16 colour;
    u8 priority;
    u8 blends;
    u8 window;
};

/* The reference points of BG2 and BG3 move on with every line, until the game sets them again. */
struct AffineBg
{
    s32 x;
    s32 y;
    u32 setX;
    u32 setY;
};

static struct AffineBg sAffine[2];
static u16 sBgLine[4][SCREEN_WIDTH];
static struct ObjPixel sObjLine[SCREEN_WIDTH];

static s32 sign_extend(u32 value, u32 bits)
{
    return (s32)(value << (32 - bits)) >> (32 - bits);
}

void video_start_frame(void)
{
    u32 i;

    for (i = 0; i < 2; i++)
    {
        sAffine[i].setX = IO32(IO_BG2X + i * 16);
        sAffine[i].setY = IO32(IO_BG2X + i * 16 + 4);
        sAffine[i].x = sign_extend(sAffine[i].setX, 28);
        sAffine[i].y = sign_extend(sAffine[i].setY, 28);
    }
}

static void update_affine(struct AffineBg *affine, u32 bg)
{
    u32 x = IO32(IO_BG2X + (bg - 2) * 16);
    u32 y = IO32(IO_BG2X + (bg - 2) * 16 + 4);

    if (x != affine->setX)
        affine->x = sign_extend(x, 28);
    if (y != affine->setY)
        affine->y = sign_extend(y, 28);
    affine->setX = x;
    affine->setY = y;
}

static void draw_text_bg(u32 bg, u32 line, u16 *out)
{
    u32 cnt = IO(IO_BGCNT + bg * 2);
    u32 mosaic = IO(IO_MOSAIC);
    u32 mosaicX = cnt & 0x40 ? (mosaic & 15) + 1 : 1;
    u32 mosaicY = cnt & 0x40 ? (mosaic >> 4 & 15) + 1 : 1;
    u32 tiles = (cnt >> 2 & 3) * 0x4000;
    u32 map = (cnt >> 8 & 31) * 0x800;
    u32 scrollX = IO(IO_BGHOFS + bg * 4) & 0x1FF;
    u32 y = (line - line % mosaicY + IO(IO_BGVOFS + bg * 4)) & (cnt & 0x8000 ? 0x1FF : 0xFF);
    u32 width = cnt & 0x4000 ? 0x1FF : 0xFF;
    u32 x;

    if (y & 0x100)
        map += cnt & 0x4000 ? 0x1000 : 0x800;
    map += (y >> 3 & 31) * 64;

    for (x = 0; x < SCREEN_WIDTH; x++)
    {
        u32 px = (x - x % mosaicX + scrollX) & width;
        u32 entry = VRAM16((map + (px & 0x100 ? 0x800 : 0) + (px >> 3 & 31) * 2) & 0xFFFF);
        u32 tileX = entry & 0x400 ? ~px & 7 : px & 7;
        u32 tileY = entry & 0x800 ? ~y & 7 : y & 7;
        u32 colour;
        u32 at;

        if (cnt & 0x80)
        {
            at = tiles + (entry & 0x3FF) * 64 + tileY * 8 + tileX;
            colour = at < BG_TILE_AREA ? gHwVram[at] : 0;
            out[x] = colour ? PLTT16(colour) & 0x7FFF : CLEAR;
        }
        else
        {
            at = tiles + (entry & 0x3FF) * 32 + tileY * 4 + tileX / 2;
            colour = at < BG_TILE_AREA ? gHwVram[at] >> (tileX & 1) * 4 & 15 : 0;
            out[x] = colour ? PLTT16((entry >> 12) * 16 + colour) & 0x7FFF : CLEAR;
        }
    }
}

/* Of a tile map or, in the modes 3 to 5, of a picture */
static u16 affine_pixel(u32 mode, u32 cnt, s32 x, s32 y)
{
    u32 page = IO(IO_DISPCNT) & 0x10 ? 0xA000 : 0;
    s32 size = 128 << (cnt >> 14);
    u32 colour;
    u32 at;

    switch (mode)
    {
    case 3:
        return x >= 0 && x < 240 && y >= 0 && y < 160 ? VRAM16((y * 240 + x) * 2) & 0x7FFF : CLEAR;
    case 4:
        colour = x >= 0 && x < 240 && y >= 0 && y < 160 ? gHwVram[page + y * 240 + x] : 0;
        return colour ? PLTT16(colour) & 0x7FFF : CLEAR;
    case 5:
        return x >= 0 && x < 160 && y >= 0 && y < 128 ? VRAM16(page + (y * 160 + x) * 2) & 0x7FFF : CLEAR;
    }

    if (cnt & 0x2000)
    {
        x &= size - 1;
        y &= size - 1;
    }
    else if (x < 0 || x >= size || y < 0 || y >= size)
    {
        return CLEAR;
    }

    at = (cnt >> 8 & 31) * 0x800 + (y >> 3) * (size >> 3) + (x >> 3);
    at = (cnt >> 2 & 3) * 0x4000 + gHwVram[at & 0xFFFF] * 64 + (y & 7) * 8 + (x & 7);
    colour = at < BG_TILE_AREA ? gHwVram[at] : 0;
    return colour ? PLTT16(colour) & 0x7FFF : CLEAR;
}

static void draw_affine_bg(u32 bg, u32 mode, u32 line, u16 *out)
{
    const struct AffineBg *affine = &sAffine[bg - 2];
    u32 matrix = IO_BG2PA + (bg - 2) * 16;
    u32 cnt = IO(IO_BGCNT + bg * 2);
    u32 mosaic = IO(IO_MOSAIC);
    u32 mosaicX = cnt & 0x40 ? (mosaic & 15) + 1 : 1;
    s32 back = cnt & 0x40 ? line % ((mosaic >> 4 & 15) + 1) : 0;
    s32 startX = affine->x - back * (s16)IO(matrix + 2);
    s32 startY = affine->y - back * (s16)IO(matrix + 6);
    s32 stepX = (s16)IO(matrix);
    s32 stepY = (s16)IO(matrix + 4);
    s32 x;

    for (x = 0; x < SCREEN_WIDTH; x++)
    {
        s32 column = x - x % mosaicX;

        out[x] = affine_pixel(mode, cnt, (startX + column * stepX) >> 8, (startY + column * stepY) >> 8);
    }
}

static void draw_obj(const u16 *attrs, u32 line, u32 dispcnt)
{
    static const u8 sizes[3][4][2] = {
        {{8, 8}, {16, 16}, {32, 32}, {64, 64}},
        {{16, 8}, {32, 8}, {32, 16}, {64, 32}},
        {{8, 16}, {8, 32}, {16, 32}, {32, 64}},
    };
    u32 attr0 = attrs[0];
    u32 attr1 = attrs[1];
    u32 attr2 = attrs[2];
    bool32 affine = attr0 >> 8 & 1;
    u32 mode = attr0 >> 10 & 3;
    u32 shape = attr0 >> 14;
    bool32 colours256 = attr0 >> 13 & 1;
    u32 mosaic = IO(IO_MOSAIC);
    u32 mosaicX = attr0 & 0x1000 ? (mosaic >> 8 & 15) + 1 : 1;
    u32 mosaicY = attr0 & 0x1000 ? (mosaic >> 12 & 15) + 1 : 1;
    s32 width;
    s32 height;
    s32 boxWidth;
    s32 boxHeight;
    s32 left = sign_extend(attr1, 9);
    s32 row;
    s32 column;
    s32 pa = 0x100;
    s32 pb = 0;
    s32 pc = 0;
    s32 pd = 0x100;

    if ((!affine && attr0 & 0x200) || shape == 3 || mode == 3)
        return;

    width = boxWidth = sizes[shape][attr1 >> 14][0];
    height = boxHeight = sizes[shape][attr1 >> 14][1];
    if (affine && attr0 & 0x200)
    {
        boxWidth *= 2;
        boxHeight *= 2;
    }

    row = (line - attr0) & 0xFF;
    if (row >= boxHeight)
        return;
    row -= line % mosaicY;
    if (row < 0)
        row = 0;

    if (affine)
    {
        const u16 *matrix = (const u16 *)gHwOam + (attr1 >> 9 & 31) * 16;

        pa = (s16)matrix[3];
        pb = (s16)matrix[7];
        pc = (s16)matrix[11];
        pd = (s16)matrix[15];
    }

    for (column = 0; column < boxWidth; column++)
    {
        struct ObjPixel *pixel;
        s32 screenX = left + column;
        s32 from = column;
        u32 priority = attr2 >> 10 & 3;
        s32 x;
        s32 y;
        u32 tile;
        u32 at;
        u32 colour;

        if (screenX < 0 || screenX >= SCREEN_WIDTH)
            continue;

        from -= screenX % mosaicX;
        if (from < 0)
            from = 0;

        if (affine)
        {
            s32 dx = from - boxWidth / 2;
            s32 dy = row - boxHeight / 2;

            x = ((pa * dx + pb * dy) >> 8) + width / 2;
            y = ((pc * dx + pd * dy) >> 8) + height / 2;
            if (x < 0 || x >= width || y < 0 || y >= height)
                continue;
        }
        else
        {
            x = attr1 & 0x1000 ? width - 1 - from : from;
            y = attr1 & 0x2000 ? height - 1 - row : row;
        }

        tile = attr2 & 0x3FF;
        if (dispcnt & 0x40)
            tile += (y >> 3) * (width >> 3) << colours256;
        else
            tile = (tile & (colours256 ? ~1 : ~0)) + (y >> 3) * 32;
        tile += (x >> 3) << colours256;
        tile &= 0x3FF;
        if ((dispcnt & 7) >= 3 && tile < 512)
            continue;

        at = OBJ_AREA + tile * 32;
        if (colours256)
        {
            colour = gHwVram[OBJ_AREA + ((at - OBJ_AREA + (y & 7) * 8 + (x & 7)) & 0x7FFF)];
        }
        else
        {
            colour = gHwVram[at + (y & 7) * 4 + (x & 7) / 2] >> (x & 1) * 4 & 15;
            if (colour != 0)
                colour += (attr2 >> 12) * 16;
        }

        pixel = &sObjLine[screenX];
        if (mode == 2)
        {
            if (colour != 0)
                pixel->window = 1;
        }
        else if (priority < pixel->priority || pixel->colour == CLEAR)
        {
            if (colour != 0)
            {
                pixel->colour = PLTT16(0x100 + colour) & 0x7FFF;
                pixel->blends = mode == 1;
            }
            pixel->priority = priority;
        }
    }
}

static u32 blend(u32 a, u32 b, u32 weightA, u32 weightB)
{
    u32 result = 0;
    u32 shift;

    for (shift = 0; shift < 15; shift += 5)
    {
        u32 channel = ((a >> shift & 31) * weightA + (b >> shift & 31) * weightB) >> 4;

        result |= (channel > 31 ? 31 : channel) << shift;
    }

    return result;
}

static u32 at_most_16(u32 weight)
{
    return weight > 16 ? 16 : weight;
}

static bool32 within(u32 value, u32 range, u32 limit)
{
    u32 start = range >> 8;
    u32 stop = range & 0xFF;

    if (stop > limit && start <= stop)
        stop = limit;
    return start <= stop ? value >= start && value < stop : value >= start || value < stop;
}

static void compose(u32 line, u32 shown, u16 *out)
{
    u32 dispcnt = IO(IO_DISPCNT);
    u32 windows = dispcnt >> 13;
    u32 bldcnt = IO(IO_BLDCNT);
    u32 effect = bldcnt >> 6 & 3;
    u32 weightA = at_most_16(IO(IO_BLDALPHA) & 31);
    u32 weightB = at_most_16(IO(IO_BLDALPHA) >> 8 & 31);
    u32 brightness = at_most_16(IO(IO_BLDY) & 31);
    bool32 inWindow0 = windows & 1 && within(line, IO(IO_WINV), SCREEN_HEIGHT);
    bool32 inWindow1 = windows & 2 && within(line, IO(IO_WINV + 2), SCREEN_HEIGHT);
    u16 backdrop = PLTT16(0) & 0x7FFF;
    u8 order[4];
    u32 bgs = 0;
    u32 priority;
    u32 bg;
    u32 x;

    for (priority = 0; priority < 4; priority++)
        for (bg = 0; bg < 4; bg++)
            if (shown >> bg & 1 && (IO(IO_BGCNT + bg * 2) & 3) == priority)
                order[bgs++] = bg;

    for (x = 0; x < SCREEN_WIDTH; x++)
    {
        const struct ObjPixel *obj = &sObjLine[x];
        u32 mask = 0x3F;
        u32 layers[2] = {LAYER_BACKDROP, LAYER_BACKDROP};
        u32 colours[2];
        u32 found = 0;
        bool32 objLeft;
        bool32 second;
        u32 i;

        colours[0] = colours[1] = backdrop;

        if (windows != 0)
        {
            if (inWindow0 && within(x, IO(IO_WINH), SCREEN_WIDTH))
                mask = IO(IO_WININ);
            else if (inWindow1 && within(x, IO(IO_WINH + 2), SCREEN_WIDTH))
                mask = IO(IO_WININ) >> 8;
            else if (windows & 4 && obj->window)
                mask = IO(IO_WINOUT) >> 8;
            else
                mask = IO(IO_WINOUT);
        }

        objLeft = obj->colour != CLEAR && mask >> LAYER_OBJ & 1;
        for (i = 0; i <= bgs && found < 2; i++)
        {
            if (objLeft && (i == bgs || obj->priority <= (IO(IO_BGCNT + order[i] * 2) & 3)))
            {
                layers[found] = LAYER_OBJ;
                colours[found++] = obj->colour;
                objLeft = FALSE;
            }
            if (i < bgs && found < 2 && mask >> order[i] & 1 && sBgLine[order[i]][x] != CLEAR)
            {
                layers[found] = order[i];
                colours[found++] = sBgLine[order[i]][x];
            }
        }

        second = bldcnt >> (8 + layers[1]) & 1;
        if (layers[0] == LAYER_BACKDROP)
            second = FALSE;

        if (layers[0] == LAYER_OBJ && obj->blends && second)
            out[x] = blend(colours[0], colours[1], weightA, weightB);
        else if (!(mask >> LAYER_EFFECTS & 1) || !(bldcnt >> layers[0] & 1))
            out[x] = colours[0];
        else if (effect == 1 && second)
            out[x] = blend(colours[0], colours[1], weightA, weightB);
        else if (effect == 2)
            out[x] = blend(colours[0], RGB_WHITE, 16 - brightness, brightness);
        else if (effect == 3)
            out[x] = blend(colours[0], RGB_BLACK, 16 - brightness, 0);
        else
            out[x] = colours[0];
    }
}

void video_draw_line(u32 y, u16 *pixels)
{
    static const u8 bgsOfMode[8] = {0xF, 0x7, 0xC, 0x4, 0x4, 0x4, 0, 0};
    u32 dispcnt = IO(IO_DISPCNT);
    u32 mode = dispcnt & 7;
    u32 shown = dispcnt >> 8 & bgsOfMode[mode];
    u32 bg;
    u32 i;

    update_affine(&sAffine[0], 2);
    update_affine(&sAffine[1], 3);

    if (dispcnt & 0x80)
    {
        for (i = 0; i < SCREEN_WIDTH; i++)
            pixels[i] = RGB_WHITE;
    }
    else
    {
        for (bg = 0; bg < 4; bg++)
        {
            if (!(shown >> bg & 1))
                continue;
            if (mode == 0 || (mode == 1 && bg < 2))
                draw_text_bg(bg, y, sBgLine[bg]);
            else
                draw_affine_bg(bg, mode, y, sBgLine[bg]);
        }

        for (i = 0; i < SCREEN_WIDTH; i++)
        {
            sObjLine[i].colour = CLEAR;
            sObjLine[i].priority = 4;
            sObjLine[i].blends = 0;
            sObjLine[i].window = 0;
        }
        if (dispcnt & 0x1000)
            for (i = 0; i < 128; i++)
                draw_obj((const u16 *)gHwOam + i * 4, y, dispcnt);

        compose(y, shown, pixels);
    }

    for (i = 0; i < 2; i++)
    {
        sAffine[i].x += (s16)IO(IO_BG2PA + i * 16 + 2);
        sAffine[i].y += (s16)IO(IO_BG2PA + i * 16 + 6);
    }
}
