/* The GBA's picture hardware. */

#include "global.h"
#include "platform/video.h"
#include "platform/view.h"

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
#define OAM_ENTRIES  128
#define MOSAIC_PERIOD 720720 /* a multiple of all sizes of a mosaic */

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
static u16 sBgLine[4][VIEW_WIDTH_MAX];
static struct ObjPixel sObjLine[VIEW_WIDTH_MAX];
static bool8 sHidesIcons;
static bool8 sHasObjs; /* in sObjLine */
static bool8 sHasEffectObjs; /* those that blend, or are a window */

#define CORNER_SIZE 3

/* What hangs on the edges of the GBA's screen in a line: up to left, from right on */
struct WindowEnds
{
    u8 left;
    u8 right;
};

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

static s32 keep_within(s32 value, s32 size)
{
    return value < 0 ? 0 : value >= size ? size - 1 : value;
}

/* tileX, tileY: within the tile */
static u16 tile_pixel(u32 cnt, u32 entry, u32 tileX, u32 tileY)
{
    u32 tiles = (cnt >> 2 & 3) * 0x4000;
    u32 colour;
    u32 at;

    if (entry & 0x400)
        tileX = 7 - tileX;
    if (entry & 0x800)
        tileY = 7 - tileY;

    if (cnt & 0x80)
    {
        at = tiles + (entry & 0x3FF) * 64 + tileY * 8 + tileX;
        colour = at < BG_TILE_AREA ? gHwVram[at] : 0;
        return colour ? PLTT16(colour) & 0x7FFF : CLEAR;
    }

    at = tiles + (entry & 0x3FF) * 32 + tileY * 4 + tileX / 2;
    colour = at < BG_TILE_AREA ? gHwVram[at] >> (tileX & 1) * 4 & 15 : 0;
    return colour ? PLTT16((entry >> 12) * 16 + colour) & 0x7FFF : CLEAR;
}

/* A row of a tile from tileX on: count pixels, at most to its end */
static void draw_tile(u32 cnt, u32 entry, u32 tileX, u32 tileY, s32 count, u16 *out)
{
    u32 tiles = (cnt >> 2 & 3) * 0x4000;
    bool32 isFlipped = (entry & 0x400) != 0;
    const u16 *colours = (const u16 *)gHwPltt;
    const u8 *pixels;
    s32 i;

    if (entry & 0x800)
        tileY = 7 - tileY;

    if (cnt & 0x80)
    {
        u32 at = tiles + (entry & 0x3FF) * 64 + tileY * 8;

        pixels = gHwVram + at;
        if (isFlipped)
            tileX = 7 - tileX;
        for (i = 0; i < count; i++)
        {
            u32 colour = at < BG_TILE_AREA ? pixels[isFlipped ? tileX - i : tileX + i] : 0;

            out[i] = colour ? colours[colour] & 0x7FFF : CLEAR;
        }
    }
    else
    {
        u32 at = tiles + (entry & 0x3FF) * 32 + tileY * 4;
        u32 bits;

        pixels = gHwVram + at;
        bits = at < BG_TILE_AREA ? pixels[0] | pixels[1] << 8 | pixels[2] << 16 | (u32)pixels[3] << 24 : 0;
        colours += (entry >> 12) * 16;
        if (bits == 0)
        {
            for (i = 0; i < count; i++)
                out[i] = CLEAR;
        }
        else if (count == 8 && !isFlipped)
        {
            for (i = 0; i < 8; i++)
            {
                u32 colour = bits >> i * 4 & 15;

                out[i] = colour ? colours[colour] & 0x7FFF : CLEAR;
            }
        }
        else if (isFlipped)
        {
            bits <<= tileX * 4;
            for (i = 0; i < count; i++, bits <<= 4)
                out[i] = bits >> 28 ? colours[bits >> 28] & 0x7FFF : CLEAR;
        }
        else
        {
            bits >>= tileX * 4;
            for (i = 0; i < count; i++, bits >>= 4)
                out[i] = bits & 15 ? colours[bits & 15] & 0x7FFF : CLEAR;
        }
    }
}

/* Where a place on a layer is on its map; may still be outside */
static s32 place_on_layer(s32 at, const struct ViewRange *range, bool32 isMask)
{
    if (isMask)
        return range->from + keep_within(at - range->from, range->to - range->from);
    if (range->wraps && range->size != 0)
        return (at % range->size + range->size) % range->size;
    if (range->mirrors && at < range->from)
        return 2 * range->from - 1 - at;
    if (range->mirrors && at >= range->to)
        return 2 * range->to - 1 - at;
    return at;
}

/* A layer of the room, from its map instead of the part that is in VRAM */
static void draw_map_layer(u32 bg, u32 row, u16 *out)
{
    const struct ViewLayer *layer = &gViewShown.layers[bg];
    u32 cnt = IO(IO_BGCNT + bg * 2);
    s32 startX = layer->originX + sign_extend(IO(IO_BGHOFS + bg * 4) - layer->scrollX, 9);
    s32 y = row + layer->originY + sign_extend(IO(IO_BGVOFS + bg * 4) - layer->scrollY, 8);
    const u16 *numbers;
    u32 i;

    y = place_on_layer(y, &layer->y, layer->isMask);
    if (layer->metatileNumbers == NULL || layer->x.size == 0 || y < 0 || y >= layer->y.size)
    {
        for (i = 0; i < gViewWidth; i++)
            out[i] = CLEAR;
        return;
    }

    numbers = layer->metatileNumbers + (y >> 4) * layer->stride;
    for (i = 0; i < gViewWidth;)
    {
        s32 at = startX + i;
        s32 x = place_on_layer(at, &layer->x, layer->isMask);
        s32 count = 1;
        bool32 isMirrored = FALSE;
        u32 entry;

        if (x < 0 || x >= layer->x.size)
        {
            out[i++] = CLEAR;
            continue;
        }

        if (!layer->isMask && (x == at || layer->x.wraps))
        {
            s32 end = !layer->x.wraps && layer->x.mirrors && layer->x.to < layer->x.size ? layer->x.to : layer->x.size;

            count = 8 - (x & 7);
            if (count > end - x)
                count = end - x;
        }
        else if (!layer->isMask)
        {
            isMirrored = TRUE;
            count = (x & 7) + 1;
            if (at < layer->x.from && count > layer->x.from - at)
                count = layer->x.from - at;
        }
        if (count > (s32)(gViewWidth - i))
            count = gViewWidth - i;

        entry = gViewShown.metatiles[numbers[x >> 4]][(y >> 3 & 1) * 2 + (x >> 3 & 1)];
        if (isMirrored)
            draw_tile(cnt, entry ^ 0x400, 7 - (x & 7), y & 7, count, out + i);
        else
            draw_tile(cnt, entry, x & 7, y & 7, count, out + i);
        i += count;
    }
}

#define SKY_BG          1
#define SKY_PLAIN_ROW   16  /* no clouds in it; most clouds above are cut off by the edge of the screen */
#define SKY_WHOLE_CLOUD 200 /* one that isn't, and where the next begins */
#define SKY_WHOLE_END   240
#define SKY_BANK_TOP    112 /* the last row without the bank of clouds at the bottom */
#define SKY_BANK_PERIOD 80
#define SKY_BANK_ROWS   (SCREEN_HEIGHT - 1 - SKY_BANK_TOP)

static u16 sky_pixel(u32 x, u32 y)
{
    u32 cnt = IO(IO_BGCNT + SKY_BG * 2);
    u32 at = (cnt >> 8 & 31) * 0x800 + (y >> 3) * 64 + (x & 0x100 ? 0x800 : 0) + (x >> 3 & 31) * 2;

    return tile_pixel(cnt, VRAM16(at & 0xFFFF), x & 7, y & 7);
}

/* The sky of the title goes on: to the sides, above with the other halves of the clouds, below with more banks. */
static void draw_sky(s32 line, u16 *out)
{
    u32 scrollX = IO(IO_BGHOFS + SKY_BG * 4);
    u32 bank = line < SCREEN_HEIGHT ? 0 : 1 + (line - SCREEN_HEIGHT) / SKY_BANK_ROWS;
    u16 sky = sky_pixel(0, SKY_BANK_TOP);
    u16 shade = sky_pixel(1, SCREEN_HEIGHT - 2);
    s32 y = line;
    u32 x;

    if (line < 0)
        y = -1 - line < SKY_PLAIN_ROW ? -1 - line : SKY_PLAIN_ROW;
    else if (bank != 0)
        y = SKY_BANK_TOP + 1 + (line - SCREEN_HEIGHT) % SKY_BANK_ROWS;

    for (x = 0; x < gViewWidth; x++)
    {
        u32 px = (x + 0x10000 - gViewShown.left + scrollX) & 0x1FF;

        if (y >= SKY_BANK_TOP)
            px = (x + SKY_BANK_PERIOD * 8 - gViewShown.left + bank * SKY_BANK_PERIOD / 2) % SKY_BANK_PERIOD;
        if (line < 0 && px >= SKY_WHOLE_CLOUD && px < SKY_WHOLE_END)
            out[x] = sky_pixel(px, SKY_PLAIN_ROW);
        else
            out[x] = sky_pixel(px, y);
        if (bank != 0 && out[x] == sky)
            out[x] = shade;
    }
}

/* The pixels of a scene's layer beyond the GBA's screen, from a map larger than the one in VRAM */
static void draw_tiles(u32 bg, u32 line, u16 *out)
{
    const struct ViewLayer *layer = &gViewShown.layers[bg];
    u32 cnt = IO(IO_BGCNT + bg * 2);
    s32 startX = layer->originX + sign_extend(IO(IO_BGHOFS + bg * 4) - layer->originX, 9) - gViewShown.left;
    s32 y = place_on_layer(line + layer->originY + sign_extend(IO(IO_BGVOFS + bg * 4) - layer->originY, 8),
                           &layer->y, FALSE);
    const u16 *tiles = layer->tiles + (y >> 3) * layer->stride;
    u32 i;

    for (i = 0; i < gViewWidth; i++)
    {
        s32 x;

        if (i - gViewShown.left < SCREEN_WIDTH)
            continue;
        x = place_on_layer(startX + i, &layer->x, FALSE);
        out[i] = tile_pixel(cnt, tiles[x >> 3], x & 7, y & 7);
    }
}

/* out: the pixels from to to, where 0 is the left edge of the GBA's screen */
static void draw_text_bg(u32 bg, u32 line, s32 from, s32 to, u16 *out)
{
    u32 cnt = IO(IO_BGCNT + bg * 2);
    u32 mosaic = IO(IO_MOSAIC);
    u32 mosaicX = cnt & 0x40 ? (mosaic & 15) + 1 : 1;
    u32 mosaicY = cnt & 0x40 ? (mosaic >> 4 & 15) + 1 : 1;
    u32 map = (cnt >> 8 & 31) * 0x800;
    u32 scrollX = IO(IO_BGHOFS + bg * 4) & 0x1FF;
    u32 y = (line - line % mosaicY + IO(IO_BGVOFS + bg * 4)) & (cnt & 0x8000 ? 0x1FF : 0xFF);
    u32 width = cnt & 0x4000 ? 0x1FF : 0xFF;
    s32 x;

    if (y & 0x100)
        map += cnt & 0x4000 ? 0x1000 : 0x800;
    map += (y >> 3 & 31) * 64;

    if (mosaicX == 1)
    {
        s32 count;

        for (x = from; x < to; x += count)
        {
            u32 px = (x + scrollX) & width;
            u32 entry = VRAM16((map + (px & 0x100 ? 0x800 : 0) + (px >> 3 & 31) * 2) & 0xFFFF);

            count = 8 - (px & 7);
            if (count > to - x)
                count = to - x;
            draw_tile(cnt, entry, px & 7, y & 7, count, out + x - from);
        }
        return;
    }

    for (x = from; x < to; x++)
    {
        u32 px = (x - (u32)(x + MOSAIC_PERIOD) % mosaicX + scrollX) & width;
        u32 entry = VRAM16((map + (px & 0x100 ? 0x800 : 0) + (px >> 3 & 31) * 2) & 0xFFFF);

        out[x - from] = tile_pixel(cnt, entry, px & 7, y & 7);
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

/* out: the pixels from to to, where 0 is the left edge of the GBA's screen; beyond: lines from the one that the
 * reference point is for */
static void draw_affine_bg(u32 bg, u32 mode, u32 line, s32 beyond, s32 from, s32 to, u16 *out)
{
    const struct AffineBg *affine = &sAffine[bg - 2];
    u32 matrix = IO_BG2PA + (bg - 2) * 16;
    u32 cnt = IO(IO_BGCNT + bg * 2);
    u32 mosaic = IO(IO_MOSAIC);
    u32 mosaicX = cnt & 0x40 ? (mosaic & 15) + 1 : 1;
    s32 back = cnt & 0x40 ? line % ((mosaic >> 4 & 15) + 1) : 0;
    s32 startX = affine->x + (beyond - back) * (s16)IO(matrix + 2);
    s32 startY = affine->y + (beyond - back) * (s16)IO(matrix + 6);
    s32 stepX = (s16)IO(matrix);
    s32 stepY = (s16)IO(matrix + 4);
    s32 x;

    for (x = from; x < to; x++)
    {
        s32 column = x - x % mosaicX;

        out[x - from] = affine_pixel(mode, cnt, (startX + column * stepX) >> 8, (startY + column * stepY) >> 8);
    }
}

/* A sprite of the picture that is drawn */
struct ShownObj
{
    const u16 *attrs;
    bool32 hasPlace; /* or it is only known by its attributes: on the GBA's screen or not at all */
    s32 x;
    s32 y;
    s32 boxHeight;
};

static struct ShownObj sShownObjs[OAM_ENTRIES + VIEW_SPRITES_MAX];
static u32 sShownObjCount;

static const u8 sObjSizes[3][4][2] = {
    {{8, 8}, {16, 16}, {32, 32}, {64, 64}},
    {{16, 8}, {32, 8}, {32, 16}, {64, 32}},
    {{8, 16}, {8, 32}, {16, 32}, {32, 64}},
};

static void draw_obj(const struct ShownObj *obj, u32 viewRow, u32 dispcnt)
{
    s32 line = viewRow - gViewShown.top;
    s32 row = obj->hasPlace ? line - obj->y : (line - obj->attrs[0]) & 0xFF;
    u32 attr0 = obj->attrs[0];
    u32 attr1 = obj->attrs[1];
    u32 attr2 = obj->attrs[2];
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
    s32 left = obj->x + gViewShown.left;
    s32 from0 = obj->hasPlace ? 0 : gViewShown.left;
    s32 to = obj->hasPlace ? gViewWidth : gViewShown.left + SCREEN_WIDTH;
    s32 column;
    s32 pa = 0x100;
    s32 pb = 0;
    s32 pc = 0;
    s32 pd = 0x100;

    width = boxWidth = sObjSizes[shape][attr1 >> 14][0];
    height = boxHeight = sObjSizes[shape][attr1 >> 14][1];
    if (affine && attr0 & 0x200)
    {
        boxWidth *= 2;
        boxHeight *= 2;
    }

    row -= (u32)(line + MOSAIC_PERIOD) % mosaicY;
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

    if (to > left + boxWidth)
        to = left + boxWidth;
    for (column = from0 > left ? from0 - left : 0; column < to - left; column++)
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

        if (mosaicX != 1)
        {
            from -= (u32)(screenX - gViewShown.left + MOSAIC_PERIOD) % mosaicX;
            if (from < 0)
                from = 0;
        }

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
                pixel->window = sHasEffectObjs = 1;
        }
        else if (priority < pixel->priority || pixel->colour == CLEAR)
        {
            if (colour != 0)
            {
                pixel->colour = PLTT16(0x100 + colour) & 0x7FFF;
                pixel->blends = mode == 1;
                sHasObjs = TRUE;
                if (mode == 1)
                    sHasEffectObjs = TRUE;
            }
            pixel->priority = priority;
        }
    }
}

#define SPREAD(colour) (((colour) | (colour) << 16) & 0x03E07C1F) /* green above, so that each channel has 10 bits */
#define SPREAD_OVER    0x04008020 /* the bit above each channel */

/* The weights are at most 16. */
static u32 blend(u32 a, u32 b, u32 weightA, u32 weightB)
{
    u32 sum = (SPREAD(a) * weightA + SPREAD(b) * weightB) >> 4;
    u32 over = sum & SPREAD_OVER;

    sum = (sum | (over - (over >> 5))) & 0x03E07C1F;
    return (sum | sum >> 16) & 0x7FFF;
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

/* Whether window 0 goes on at a place beyond the sides of the GBA's screen, or in its outermost columns, which the
 * game leaves dark */
static bool32 in_light(s32 x, s32 line)
{
    s32 dx = x - gViewShown.lightX;
    s32 dy = line - gViewShown.lightY;

    return IO(IO_WINH) != 0 && dx * dx + dy * dy < gViewShown.lightRadius * gViewShown.lightRadius;
}

/* Without windows and effects: from the back to the front */
static void compose_plain(const u8 *order, u32 bgs, u16 *out, u8 *isClear)
{
    u16 backdrop = PLTT16(0) & 0x7FFF;
    s32 width = gViewWidth;
    s32 priority;
    s32 x;

    for (x = 0; x < width; x++)
        out[x] = CLEAR;

    for (priority = 3; priority >= 0; priority--)
    {
        while (bgs > 0 && (IO(IO_BGCNT + order[bgs - 1] * 2) & 3) == priority)
        {
            const u16 *line = sBgLine[order[--bgs]];

            for (x = 0; x < width; x++)
                out[x] = line[x] != CLEAR ? line[x] : out[x];
        }
        for (x = 0; x < width && sHasObjs; x++)
            if (sObjLine[x].priority == priority && sObjLine[x].colour != CLEAR)
                out[x] = sObjLine[x].colour;
    }

    for (x = 0; x < width; x++)
        isClear[x] = out[x] == CLEAR;
    for (x = 0; x < width; x++)
        out[x] = out[x] == CLEAR ? backdrop : out[x];
}

/* What a window lets through at each place of a row, as the bits of WININ */
static void find_masks(u32 windows, bool32 inWindow0, bool32 inWindow1, u32 line, u16 *masks)
{
    u32 x;

    for (x = 0; x < gViewWidth; x++)
    {
        u32 screenX = keep_within(x - gViewShown.left, SCREEN_WIDTH);
        bool32 isLit = within(screenX, IO(IO_WINH), SCREEN_WIDTH);

        if (gViewShown.lightRadius != 0 && (screenX == 0 || screenX == SCREEN_WIDTH - 1) && gViewWidth != SCREEN_WIDTH)
            isLit = in_light(x - gViewShown.left, line);
        if (inWindow0 && isLit)
            masks[x] = IO(IO_WININ);
        else if (inWindow1 && within(screenX, IO(IO_WINH + 2), SCREEN_WIDTH))
            masks[x] = IO(IO_WININ) >> 8;
        else if (windows & 4 && sObjLine[x].window)
            masks[x] = IO(IO_WINOUT) >> 8;
        else
            masks[x] = IO(IO_WINOUT);
    }
}

/* What a window or an effect does at the edge of the GBA's screen goes on to the edge of the view. */
static void compose(u32 row, u32 shown, u16 *out, u8 *isClear)
{
    u32 line = keep_within(row - gViewShown.top, SCREEN_HEIGHT);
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
    static u16 masks[VIEW_WIDTH_MAX];
    static u16 under[VIEW_WIDTH_MAX]; /* the colour below the one in out */
    static u16 layers[2][VIEW_WIDTH_MAX];
    s32 width = gViewWidth;
    u8 order[4];
    u32 bgs = 0;
    s32 priority;
    u32 bg;
    u32 x;

    for (priority = 0; priority < 4; priority++)
        for (bg = 0; bg < 4; bg++)
            if (shown >> bg & 1 && (IO(IO_BGCNT + bg * 2) & 3) == priority)
                order[bgs++] = bg;

    if (windows == 0 && !sHasEffectObjs && (effect == 0 || !(bldcnt & 0x3F)))
    {
        compose_plain(order, bgs, out, isClear);
        return;
    }

    if (windows != 0)
        find_masks(windows, inWindow0, inWindow1, line, masks);
    else
        for (x = 0; x < width; x++)
            masks[x] = 0x3F;

    for (x = 0; x < width; x++)
    {
        out[x] = under[x] = backdrop;
        layers[0][x] = layers[1][x] = LAYER_BACKDROP;
    }

    /* From the back to the front */
    for (priority = 3; priority >= 0; priority--)
    {
        while (bgs > 0 && (IO(IO_BGCNT + order[bgs - 1] * 2) & 3) == priority)
        {
            const u16 *line;

            bg = order[--bgs];
            line = sBgLine[bg];
            for (x = 0; x < width; x++)
            {
                u16 shows = -(u16)(line[x] != CLEAR) & -(u16)(masks[x] >> bg & 1);

                under[x] = (out[x] & shows) | (under[x] & ~shows);
                out[x] = (line[x] & shows) | (out[x] & ~shows);
                layers[1][x] = (layers[0][x] & shows) | (layers[1][x] & ~shows);
                layers[0][x] = (bg & shows) | (layers[0][x] & ~shows);
            }
        }
        for (x = 0; x < width && sHasObjs; x++)
            if (sObjLine[x].priority == priority && sObjLine[x].colour != CLEAR && masks[x] >> LAYER_OBJ & 1)
            {
                under[x] = out[x];
                out[x] = sObjLine[x].colour;
                layers[1][x] = layers[0][x];
                layers[0][x] = LAYER_OBJ;
            }
    }

    for (x = 0; x < width; x++)
        isClear[x] = layers[0][x] == LAYER_BACKDROP;
    if (!sHasEffectObjs && (effect == 0 || !(bldcnt & 0x3F)))
        return;

    for (x = 0; x < width; x++)
    {
        u32 layer = layers[0][x];
        bool32 second = bldcnt >> (8 + layers[1][x]) & 1 && layer != LAYER_BACKDROP;

        if (layer == LAYER_OBJ && sObjLine[x].blends && second)
            out[x] = blend(out[x], under[x], weightA, weightB);
        else if (!(masks[x] >> LAYER_EFFECTS & 1) || !(bldcnt >> layer & 1))
            continue;
        else if (effect == 1 && second)
            out[x] = blend(out[x], under[x], weightA, weightB);
        else if (effect == 2)
            out[x] = blend(out[x], RGB_WHITE, 16 - brightness, brightness);
        else if (effect == 3)
            out[x] = blend(out[x], RGB_BLACK, 16 - brightness, 0);
    }
}

static u16 sKeptRoom[VIEW_HEIGHT_MAX * VIEW_WIDTH_MAX];
static s32 sKeptWidth = SCREEN_WIDTH; /* of the view at that time */
static s32 sKeptHeight = SCREEN_HEIGHT;
static u8 sCovered[SCREEN_HEIGHT][SCREEN_WIDTH]; /* what a menu in front of the room draws on */

/* a + b * weight / VIEW_LIGHT_FULL */
static u32 add_light(u32 a, u32 b, u32 weight)
{
    return weight == 0 ? a : blend(a, b, 16, weight);
}

/* What is seen where a menu draws nothing: black, or white while it fades from or to that */
static u32 empty_colour(void)
{
    u32 colour = PLTT16(0) & 0x7FFF;
    u32 bldcnt = IO(IO_BLDCNT);

    if (bldcnt >> LAYER_BACKDROP & 1 && (bldcnt >> 6 & 3) == 2)
    {
        u32 brightness = at_most_16(IO(IO_BLDY) & 31);

        colour = blend(colour, RGB_WHITE, 16 - brightness, brightness);
    }
    return colour;
}

/* A row of the room that was kept; it covers the view if that has got another size. */
static const u16 *find_kept_row(s32 row)
{
    static u16 sRow[VIEW_WIDTH_MAX];
    s32 width = gViewWidth;
    s32 height = gViewHeight;
    s32 over = sKeptWidth;
    s32 under = width;
    s32 x;

    if (width == sKeptWidth && height == sKeptHeight)
        return sKeptRoom + row * width;

    if (sKeptWidth * height > sKeptHeight * width)
    {
        over = sKeptHeight;
        under = height;
    }
    row = (sKeptHeight + (2 * row + 1 - height) * over / under) / 2;
    for (x = 0; x < width; x++)
        sRow[x] = sKeptRoom[row * sKeptWidth + (sKeptWidth + (2 * x + 1 - width) * over / under) / 2];
    return sRow;
}

/* A row of a room or menu that fades, in front of the room that was kept */
static void add_backdrop(u32 row, s32 from, s32 to, const u8 *isClear, u16 *pixels)
{
    const struct View *view = &gViewShown;
    const u16 *kept = find_kept_row(row);
    u32 weight = view->backdrop * (VIEW_LIGHT_FULL - view->light) / VIEW_LIGHT_FULL;
    s32 line = row - view->top;
    u32 empty = empty_colour();
    s32 x;

    for (x = 0; x < (s32)gViewWidth; x++)
    {
        bool32 shows = x >= from && x < to && (view->showsMap || !isClear[x]);

        pixels[x] = shows ? add_light(pixels[x], kept[x], weight) : add_light(empty, kept[x], view->backdrop);
        if (!view->showsMap && line >= 0 && line < SCREEN_HEIGHT && x >= view->left && x < view->left + SCREEN_WIDTH)
            sCovered[line][x - view->left] = shows;
    }
}

#define SHADOW_X      3 /* how far the shadow falls */
#define SHADOW_Y      4
#define SHADOW_SPREAD 3

static void draw_shadow(u16 *picture)
{
    const struct View *view = &gViewShown;
    u32 strength = view->light * (31 - (empty_colour() & 31)) / 31 * view->backdrop / VIEW_LIGHT_FULL;
    s32 x;
    s32 y;
    s32 dx;
    s32 dy;

    for (y = SHADOW_Y - SHADOW_SPREAD; y < SCREEN_HEIGHT + SHADOW_Y + SHADOW_SPREAD; y++)
        for (x = SHADOW_X - SHADOW_SPREAD; x < SCREEN_WIDTH + SHADOW_X + SHADOW_SPREAD; x++)
        {
            u32 row = view->top + y;
            u32 column = view->left + x;
            u32 count = 0;

            if (row >= gViewHeight || column >= gViewWidth ||
                (x < SCREEN_WIDTH && y < SCREEN_HEIGHT && sCovered[y][x]))
                continue;

            for (dy = -SHADOW_SPREAD; dy <= SHADOW_SPREAD; dy += SHADOW_SPREAD)
                for (dx = -SHADOW_SPREAD; dx <= SHADOW_SPREAD; dx += SHADOW_SPREAD)
                {
                    u32 fromX = x - SHADOW_X + dx;
                    u32 fromY = y - SHADOW_Y + dy;

                    count += fromX < SCREEN_WIDTH && fromY < SCREEN_HEIGHT && sCovered[fromY][fromX];
                }
            if (count != 0)
            {
                u16 *pixel = &picture[row * gViewWidth + column];

                *pixel = blend(*pixel, 0, 16 - count * strength / 16, 0);
            }
        }
}

#define SOFT_RADIUS 2
#define SOFT_COUNT  (2 * SOFT_RADIUS + 1)
#define KEPT_LIGHT  8 /* of 16 */

/* The mean of a pixel and its neighbours in one direction */
static u16 soften(const u16 *pixel, s32 at, s32 size, s32 stride, u32 light)
{
    u32 sums[3] = {0, 0, 0};
    s32 i;

    for (i = -SOFT_RADIUS; i <= SOFT_RADIUS; i++)
    {
        s32 near = at + i < 0 ? 0 : at + i >= size ? size - 1 : at + i;
        u32 colour = pixel[(near - at) * stride];

        sums[0] += colour & 31;
        sums[1] += colour >> 5 & 31;
        sums[2] += colour >> 10 & 31;
    }
    for (i = 0; i < 3; i++)
        sums[i] = (sums[i] * light + SOFT_COUNT * 8) / (SOFT_COUNT * 16);
    return sums[0] | sums[1] << 5 | sums[2] << 10;
}

static void clear_pixels(u16 *pixels, s32 from, s32 to, u16 value)
{
    for (; from < to; from++)
        pixels[from] = value;
}

/* rows: of BG2 and BG3, or NULL */
static struct WindowEnds find_window_ends(const u16 *const *rows, bool32 *isEmpty)
{
    struct WindowEnds ends = {0, SCREEN_WIDTH};
    s32 x;

#define HAS_WINDOW(x) ((rows[0] != NULL && rows[0][x] != CLEAR) || (rows[1] != NULL && rows[1][x] != CLEAR))

    while (ends.left < SCREEN_WIDTH && HAS_WINDOW(ends.left))
        ends.left++;
    while (ends.right > ends.left && HAS_WINDOW(ends.right - 1))
        ends.right--;
    for (x = ends.left; x < ends.right && !HAS_WINDOW(x); x++)
        ;
    *isEmpty = x == ends.right;
    return ends;
}

#define BAR_ROWS 24 /* where the bars with messages lie, at the top and at the bottom of the GBA's screen */

struct BarRow
{
    bool8 hangs;
    struct WindowEnds ends;
    u16 pixels[VIEW_WIDTH_MAX];
    u8 isClear[VIEW_WIDTH_MAX];
};

static struct BarRow sBarRows[SCREEN_HEIGHT];

/* The windows in a battle are on BG2, with the text on BG3. Gives those that hang on the edge of the screen. The rows
 * of a round corner don't reach the edge; they follow the rows next to them. */
static struct WindowEnds find_hanging(u32 shown, s32 line, s32 left)
{
    static struct WindowEnds ends[SCREEN_HEIGHT];
    static s32 known; /* rows of this frame in ends */
    const u16 *rows[2];
    struct WindowEnds own;
    bool32 isEmpty;
    s32 near;
    u32 i;

    for (i = 0; i < 2; i++)
        rows[i] = shown >> (i + 2) & 1 ? sBgLine[i + 2] + left : NULL;
    own = ends[line] = find_window_ends(rows, &isEmpty);
    if (line == 0 || known <= line)
        known = line + 1;

    if (!isEmpty && own.left < SCREEN_WIDTH)
    {
        for (; known <= line + CORNER_SIZE && known < SCREEN_HEIGHT; known++)
        {
            static u16 pixels[2][SCREEN_WIDTH];
            const u16 *next[2];
            bool32 unused;

            for (i = 0; i < 2; i++)
            {
                next[i] = rows[i] != NULL ? pixels[i] : NULL;
                if (next[i] != NULL)
                    draw_text_bg(i + 2, known, 0, SCREEN_WIDTH, pixels[i]);
            }
            ends[known] = find_window_ends(next, &unused);
        }

        for (near = line - CORNER_SIZE; near <= line + CORNER_SIZE; near++)
        {
            if (near < 0 || near >= SCREEN_HEIGHT || ends[near].left == SCREEN_WIDTH)
                continue;
            if (ends[line].left == 0 && ends[near].left > own.left)
                own.left = ends[near].left;
            if (ends[line].right == SCREEN_WIDTH && ends[near].right != 0 && ends[near].right < own.right)
                own.right = ends[near].right;
        }
    }

    return own;
}

enum Side
{
    SIDE_LEFT,
    SIDE_RIGHT,
    SIDE_TOP,
    SIDE_BOTTOM,
    SIDES
};

#define END_LIGHT       160 /* of 256: where a room ends; it gets darker from there */
#define END_LIGHT_STEP  3   /* for each pixel */
#define END_LIGHT_LEAST 48
#define DARK            10  /* a colour with channels up to this together */

/* How the room goes on beyond one of its sides */
struct RoomEnd
{
    bool8 isPlain; /* in a dark colour, for a room with a dark edge around it; or mirrored */
    u8 mirrored;   /* 0 to 16: moves towards what isPlain says */
    u16 colour;
};

static struct RoomEnd sEnds[SIDES];
bool8 gDrawsBetween;

static u32 light_from(s32 light, s32 beyond)
{
    light -= beyond * END_LIGHT_STEP;
    return light < END_LIGHT_LEAST ? END_LIGHT_LEAST : light;
}

static u32 scale_light(u32 colour, u32 light)
{
    return (colour & 31) * light >> 8 | ((colour >> 5 & 31) * light >> 8) << 5 | ((colour >> 10 & 31) * light >> 8) << 10;
}

/* Beyond the room, in less and less light */
static void draw_ends(s32 row, u16 *pixels)
{
    const struct View *view = &gViewShown;
    s32 above = view->contentTop - row;
    s32 below = row - view->contentBottom + 1;
    const struct RoomEnd *endY = &sEnds[above > 0 ? SIDE_TOP : SIDE_BOTTOM];
    s32 beyondY = above > below ? above : below;
    s32 x;

    if (beyondY <= 0 && view->contentLeft <= 0 && view->contentRight >= (s32)gViewWidth)
        return;

    for (x = 0; x < (s32)gViewWidth; x++)
    {
        s32 left = view->contentLeft - x;
        s32 right = x - view->contentRight + 1;
        const struct RoomEnd *end = &sEnds[left > 0 ? SIDE_LEFT : SIDE_RIGHT];
        s32 beyond = left > right ? left : right;

        if (beyond <= 0 || (beyondY > 0 && endY->mirrored < end->mirrored))
            end = endY;
        if (beyond < beyondY)
            beyond = beyondY;
        if (beyond > 0 && end->mirrored == 16)
            pixels[x] = scale_light(pixels[x], light_from(END_LIGHT, beyond));
        else if (beyond > 0 && end->mirrored == 0)
            pixels[x] = scale_light(end->colour, light_from(256, beyond));
        else if (beyond > 0)
            pixels[x] = blend(scale_light(pixels[x], light_from(END_LIGHT, beyond)),
                              scale_light(end->colour, light_from(256, beyond)), end->mirrored, 16 - end->mirrored);
    }
}

static bool32 is_dark(u32 colour)
{
    return (colour & 31) + (colour >> 5 & 31) + (colour >> 10 & 31) <= DARK;
}

static void look_at_end(enum Side side, const u16 *pixels, s32 count, s32 stride)
{
    struct RoomEnd *end = &sEnds[side];
    s32 dark = 0;
    s32 votes = 0;
    u16 colour = 0;
    s32 i;

    for (i = 0; i < count; i++)
    {
        u16 pixel = pixels[i * stride];

        if (!is_dark(pixel))
            continue;
        dark++;
        if (votes == 0)
            colour = pixel;
        votes += pixel == colour ? 1 : -1;
    }

    if (dark * 5 > count * 3)
        end->isPlain = TRUE;
    else if (dark * 5 < count * 2)
        end->isPlain = FALSE;
    if (dark != 0)
        end->colour = colour;

    if (!end->isPlain && end->mirrored < 16)
        end->mirrored++;
    else if (end->isPlain && end->mirrored > 0)
        end->mirrored--;
}

static void look_at_ends(const u16 *picture)
{
    static const struct RoomEnd bar = {TRUE, 0, RGB_BLACK};
    const struct View *view = &gViewShown;
    const u16 *first = picture + view->contentTop * gViewWidth + view->contentLeft;
    s32 width = view->contentRight - view->contentLeft;
    s32 height = view->contentBottom - view->contentTop;

    if (gDrawsBetween)
        return;
    look_at_end(SIDE_LEFT, first, height, gViewWidth);
    look_at_end(SIDE_RIGHT, first + width - 1, height, gViewWidth);
    if (view->showsMap && view->hasBars)
    {
        sEnds[SIDE_TOP] = sEnds[SIDE_BOTTOM] = bar;
        return;
    }
    look_at_end(SIDE_TOP, first, width, 1);
    look_at_end(SIDE_BOTTOM, first + (height - 1) * gViewWidth, width, 1);
}

/* The part of a row that shows anything */
static void find_content(u32 row, s32 *from, s32 *to)
{
    const struct View *view = &gViewShown;
    s32 y = row;

    *from = view->contentLeft;
    *to = y >= view->contentTop && y < view->contentBottom ? view->contentRight : view->contentLeft;
}

/* Collects the sprites for a picture. */
static void find_sprites(void)
{
    u32 first = 0;
    u32 count = 0;
    const struct ViewSprite *places = NULL;
    bool32 hasPlaces = gViewShown.showsMap || gViewShown.showsSky || gViewShown.wideLayers != 0;
    u32 i;

    if (hasPlaces)
        places = view_shown_sprites(&first, &count);

    sShownObjCount = 0;
    for (i = 0; i < OAM_ENTRIES || i < first + count; i++)
    {
        struct ShownObj *obj = &sShownObjs[sShownObjCount];
        const u16 *attrs = (const u16 *)gHwOam + i * 4;
        const struct ViewSprite *place = i >= first && i < first + count ? &places[i - first] : NULL;
        struct ViewSprite other;

        if (i >= OAM_ENTRIES)
            attrs = place->attrs;
        else if (place != NULL && (attrs[0] != place->attrs[0] || attrs[1] != place->attrs[1]))
            place = NULL;

        if (hasPlaces && place == NULL && view_shown_place(i, &other))
        {
            if (sHidesIcons)
                continue;
            place = &other;
        }

        if ((attrs[0] & 0x300) == 0x200 || attrs[0] >> 14 == 3 || (attrs[0] >> 10 & 3) == 3)
            continue;
        obj->attrs = attrs;
        obj->hasPlace = place != NULL;
        obj->x = place != NULL ? place->x : sign_extend(attrs[1], 9);
        obj->y = place != NULL ? place->y : 0;
        obj->boxHeight = sObjSizes[attrs[0] >> 14][attrs[1] >> 14][1] << ((attrs[0] & 0x300) == 0x300);
        sShownObjCount++;
    }
}

static void draw_sprites(u32 row, u32 dispcnt)
{
    s32 line = row - gViewShown.top;
    bool32 isInside = line >= 0 && line < SCREEN_HEIGHT;
    u32 i;

    for (i = 0; i < sShownObjCount; i++)
    {
        const struct ShownObj *obj = &sShownObjs[i];

        if (obj->hasPlace ? line >= obj->y && line < obj->y + obj->boxHeight
                          : isInside && ((line - obj->attrs[0]) & 0xFF) < obj->boxHeight)
            draw_obj(obj, row, dispcnt);
    }
}

/* Whether the registers still show the layers of the room where the game puts them */
static bool32 is_map_layer(u32 bg)
{
    const struct ViewLayer *layer = &gViewShown.layers[bg];

    return gViewShown.showsMap && layer->isMap && (IO(IO_BGCNT + bg * 2) >> 8 & 31) == layer->screenBase;
}

static u16 sScene[SCREEN_HEIGHT * VIEW_WIDTH_MAX]; /* without its sprites and text */

/* A minigame, the credits, the logos and so on */
static bool32 is_scene(void)
{
    const struct View *view = &gViewShown;

    return !view->showsMap && !view->showsSky && view->backdrop == 0 &&
           (gViewWidth != SCREEN_WIDTH || gViewHeight != SCREEN_HEIGHT);
}

static void clear_sprites(void)
{
    u32 i;

    sHasObjs = FALSE;
    sHasEffectObjs = FALSE;
    for (i = 0; i < gViewWidth; i++)
    {
        sObjLine[i].colour = CLEAR;
        sObjLine[i].priority = 4;
        sObjLine[i].blends = 0;
        sObjLine[i].window = 0;
    }
}

/* Takes the bars with messages, which hang on the sides of the screen, out of a row: they are put at the edges of
 * the view when the picture is complete. A row of windows from side to side goes on to the sides of the view. */
static void take_bars(u32 row, u32 shown, s32 line)
{
    struct BarRow *bar = &sBarRows[line];
    s32 left = gViewShown.left;
    s32 end = left + SCREEN_WIDTH;
    u16 kept[2][VIEW_WIDTH_MAX];
    u32 i;
    s32 x;

    bar->ends = find_hanging(shown, line, left);
    if (bar->ends.left == SCREEN_WIDTH)
    {
        for (i = 2; i < 4; i++)
            if (shown >> i & 1)
            {
                clear_pixels(sBgLine[i], 0, left, sBgLine[i][left]);
                clear_pixels(sBgLine[i], end, gViewWidth, sBgLine[i][end - 1]);
            }
        return;
    }

    bar->hangs = (line < BAR_ROWS || line >= SCREEN_HEIGHT - BAR_ROWS) && (bar->ends.left != 0 || bar->ends.right != SCREEN_WIDTH);
    if (!bar->hangs)
        return;

    for (i = 0; i < 2; i++)
        for (x = left; x < end; x++)
        {
            u16 *pixel = &sBgLine[i + 2][x];
            bool32 isBar = x < left + bar->ends.left || x >= left + bar->ends.right;

            kept[i][x] = isBar ? CLEAR : *pixel;
            if (!isBar)
                *pixel = CLEAR;
        }
    clear_sprites();
    compose(row, shown & 0xC, bar->pixels, bar->isClear);
    for (i = 0; i < 2; i++)
        for (x = left; x < end; x++)
            sBgLine[i + 2][x] = kept[i][x];
}

static void put_bars(u16 *picture, s32 first, s32 last, bool32 isTall, s32 top)
{
    s32 left = gViewShown.left;
    s32 safeX = isTall ? 0 : view_safe_x();
    s32 safeY = isTall ? 0 : view_safe_y();
    s32 y;
    s32 x;

    if (isTall)
        top = gViewShown.top;
    for (y = first; y < last; y++)
    {
        const struct BarRow *bar = &sBarRows[y];
        u16 *row = picture + (y + top) * gViewWidth;

        for (x = 0; x < SCREEN_WIDTH && bar->hangs; x++)
        {
            s32 to = isTall ? left + x : x < bar->ends.left ? safeX + x : (s32)gViewWidth - safeX - SCREEN_WIDTH + x;

            if ((x < bar->ends.left || x >= bar->ends.right) && !bar->isClear[left + x])
                row[to] = bar->pixels[left + x];
        }
        if (bar->hangs && bar->ends.left > 0 && !bar->isClear[left])
            clear_pixels(row, 0, safeX, bar->pixels[left]);
        if (bar->hangs && bar->ends.right < SCREEN_WIDTH && !bar->isClear[left + SCREEN_WIDTH - 1])
            clear_pixels(row, gViewWidth - safeX, gViewWidth, bar->pixels[left + SCREEN_WIDTH - 1]);
    }

    /* On to the edge of the view, above or below */
    for (x = 0; x < (s32)gViewWidth; x++)
    {
        s32 near = first == 0 ? 0 : SCREEN_HEIGHT - 1;
        const struct BarRow *bar = &sBarRows[near];
        bool32 isLeft = x < safeX + bar->ends.left;
        s32 at = isLeft ? x - safeX : x - ((s32)gViewWidth - safeX - SCREEN_WIDTH);
        u16 *edge = &picture[(near + top) * gViewWidth + x];

        if (!bar->hangs || (!isLeft && at < bar->ends.right) || bar->isClear[left + keep_within(at, SCREEN_WIDTH)])
            continue;
        for (y = 1; y <= safeY; y++)
            edge[first == 0 ? -y * (s32)gViewWidth : y * (s32)gViewWidth] = *edge;
    }
}

/* A window that is higher than a bar stays in its place. */
static void draw_bars(u16 *picture)
{
    put_bars(picture, 0, BAR_ROWS, sBarRows[BAR_ROWS].ends.right != SCREEN_WIDTH || sBarRows[BAR_ROWS].ends.left != 0, view_safe_y());
    put_bars(picture, SCREEN_HEIGHT - BAR_ROWS, SCREEN_HEIGHT,
             sBarRows[SCREEN_HEIGHT - BAR_ROWS - 1].ends.right != SCREEN_WIDTH ||
                 sBarRows[SCREEN_HEIGHT - BAR_ROWS - 1].ends.left != 0,
             gViewHeight - SCREEN_HEIGHT - view_safe_y());
}

static void draw_row(u32 row, u16 *pixels)
{
    static const u8 bgsOfMode[8] = {0xF, 0x7, 0xC, 0x4, 0x4, 0x4, 0, 0};
    static u8 isClear[VIEW_WIDTH_MAX];
    const struct View *view = &gViewShown;
    s32 line = row - view->top;
    u32 dispcnt = IO(IO_DISPCNT);
    u32 mode = dispcnt & 7;
    u32 shown = dispcnt >> 8 & bgsOfMode[mode];
    s32 from;
    s32 to;
    u32 bg;
    u32 i;

    if (row == 0)
        find_sprites();
    if (line >= 0 && line < SCREEN_HEIGHT)
        sBarRows[line].hangs = FALSE;
    if (view->showsSky && sHidesIcons)
        shown &= 1 << SKY_BG;

    find_content(row, &from, &to);
    if (from >= to && !view->showsMap)
    {
        clear_pixels(pixels, 0, gViewWidth, RGB_BLACK);
        if (view->backdrop != 0 && !sHidesIcons)
            add_backdrop(row, 0, 0, isClear, pixels);
        return;
    }

    if (dispcnt & 0x80)
    {
        clear_pixels(pixels, 0, gViewWidth, RGB_WHITE);
        for (i = 0; i < gViewWidth; i++)
            isClear[i] = TRUE;
    }
    else
    {
        for (bg = 0; bg < 4; bg++)
        {
            if (!(shown >> bg & 1))
                continue;

            if (mode == 0 && is_map_layer(bg))
            {
                draw_map_layer(bg, row, sBgLine[bg]);
                continue;
            }

            if (view->showsSky && mode == 1 && bg == SKY_BG)
            {
                draw_sky(line, sBgLine[bg]);
                continue;
            }

            if (view->showsSky && mode == 1 && bg == 2)
            {
                s32 inside = keep_within(line, SCREEN_HEIGHT);

                draw_affine_bg(bg, mode, inside, line - inside, -view->left, gViewWidth - view->left, sBgLine[bg]);
                continue;
            }

            if (view->wideLayers >> bg & 1 && (mode == 0 || (mode == 1 && bg < 2)))
            {
                draw_text_bg(bg, line, -view->left, gViewWidth - view->left, sBgLine[bg]);
                if (view->layers[bg].tiles != NULL)
                    draw_tiles(bg, line, sBgLine[bg]);
                continue;
            }

            clear_pixels(sBgLine[bg], 0, view->left, CLEAR);
            clear_pixels(sBgLine[bg], view->left + SCREEN_WIDTH, gViewWidth, CLEAR);
            if (line < 0 || line >= SCREEN_HEIGHT)
                clear_pixels(sBgLine[bg], view->left, view->left + SCREEN_WIDTH, CLEAR);
            else if (mode == 0 || (mode == 1 && bg < 2))
                draw_text_bg(bg, line, 0, SCREEN_WIDTH, sBgLine[bg] + view->left);
            else
                draw_affine_bg(bg, mode, line, 0, 0, SCREEN_WIDTH, sBgLine[bg] + view->left);
        }

        if (view->isBattle && mode == 0 && line >= 0 && line < SCREEN_HEIGHT && gViewWidth != SCREEN_WIDTH)
            take_bars(row, shown, line);

        clear_sprites();
        if (is_scene())
            compose(row, shown & ~view->textLayers, sScene + line * gViewWidth, isClear);
        if (dispcnt & 0x1000 && !(view->showsSky && sHidesIcons))
            draw_sprites(row, dispcnt);
        if (view->showsMap)
            for (i = 0; i < gViewWidth; i++)
                if ((s32)i < from || (s32)i >= to)
                    sObjLine[i].colour = CLEAR;

        compose(row, shown, pixels, isClear);
    }

    if (view->showsMap)
    {
        draw_ends(row, pixels);
        from = 0;
        to = gViewWidth;
    }
    clear_pixels(pixels, 0, from, RGB_BLACK);
    clear_pixels(pixels, to, gViewWidth, RGB_BLACK);
    if (view->backdrop != 0 && !sHidesIcons)
        add_backdrop(row, from, to, isClear, pixels);
}

void video_keep_room(void)
{
    static u16 sPicture[VIEW_HEIGHT_MAX * VIEW_WIDTH_MAX];
    s32 width = gViewWidth;
    s32 height = gViewHeight;
    s32 x;
    s32 y;

    sKeptWidth = width;
    sKeptHeight = height;
    sHidesIcons = TRUE;
    for (y = 0; y < height; y++)
        draw_row(y, sPicture + y * width);
    sHidesIcons = FALSE;

    for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
            sKeptRoom[y * width + x] = soften(&sPicture[y * width + x], x, width, 1, 16);
    for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
            sPicture[y * width + x] = soften(&sKeptRoom[y * width + x], y, height, width, KEPT_LIGHT);
    for (x = 0; x < width * height; x++)
        sKeptRoom[x] = sPicture[x];
}

static void draw_face(const struct ViewFace *face, s32 row, u16 *pixels)
{
    s32 y = row * VIEW_FACE_UNIT + VIEW_FACE_UNIT / 2;
    s32 left = gViewWidth * VIEW_FACE_UNIT;
    s32 right = 0;
    u32 i;

    for (i = 0; i < face->count; i++)
    {
        const s32 *a = face->corners[i];
        const s32 *b = face->corners[(i + 1) % face->count];
        s32 x;

        if ((a[1] <= y) == (b[1] <= y))
            continue;
        x = a[0] + (s64)(b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]);
        if (x < left)
            left = x;
        if (x > right)
            right = x;
    }

    if (left < 0)
        left = 0;
    right = (right + VIEW_FACE_UNIT - 1) / VIEW_FACE_UNIT;
    clear_pixels(pixels, left / VIEW_FACE_UNIT, right < (s32)gViewWidth ? right : (s32)gViewWidth,
                 PLTT16(face->colour) & 0x7FFF);
}

/* The last picture of the room with the star in front of it */
static void draw_held_row(u32 row, const u16 *held, u16 *pixels)
{
    u32 i;

    for (i = 0; i < gViewWidth; i++)
        pixels[i] = held[i];
    for (i = 0; i < gViewShown.faceCount; i++)
        draw_face(&gViewShown.faces[i], row, pixels);
}

/* Whether the edge of the GBA's screen has a single colour */
static bool32 has_plain_edge(const u16 *screen)
{
    const u16 *last = screen + (SCREEN_HEIGHT - 1) * gViewWidth;
    u32 i;

    for (i = 0; i < SCREEN_WIDTH; i++)
        if (screen[i] != *screen || last[i] != *screen)
            return FALSE;
    for (i = 0; i < SCREEN_HEIGHT; i++)
        if (screen[i * gViewWidth] != *screen || screen[i * gViewWidth + SCREEN_WIDTH - 1] != *screen)
            return FALSE;
    return TRUE;
}

/* Whether a room's scene covers the GBA's screen with a single colour */
static bool32 is_plain(const u16 *screen)
{
    u32 row;
    u32 i;

    for (row = 0; row < SCREEN_HEIGHT; row++)
        for (i = 0; i < SCREEN_WIDTH; i++)
            if (screen[row * gViewWidth + i] != *screen)
                return FALSE;
    return TRUE;
}

static bool32 is_plain_row(const u16 *pixels)
{
    u32 i;

    for (i = 1; i < gViewWidth; i++)
        if (pixels[i] != *pixels)
            return FALSE;
    return TRUE;
}

#define SCENE_SOFT_TIMES 3

/* Around a scene its picture goes on mirrored and softened, except to the sides of a wide one. */
static void surround_scene(u16 *picture)
{
    static u16 sSoft[SCREEN_HEIGHT * VIEW_WIDTH_MAX];
    const struct View *view = &gViewShown;
    s32 stride = gViewWidth;
    s32 from = view->contentLeft;
    s32 width = view->contentRight - from;
    u16 colours[2];
    bool32 isPlain[2];
    s32 row;
    s32 x;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        const u16 *edge = picture + (view->top + i * (SCREEN_HEIGHT - 1)) * stride;

        isPlain[i] = width == stride && is_plain_row(edge);
        colours[i] = *edge;
    }

    for (i = 0; i < SCENE_SOFT_TIMES; i++)
    {
        for (row = 0; row < SCREEN_HEIGHT; row++)
            for (x = 0; x < width; x++)
                sSoft[row * stride + x] = soften(&sScene[row * stride + from + x], x, width, 1, 16);
        for (row = 0; row < SCREEN_HEIGHT; row++)
            for (x = 0; x < width; x++)
                sScene[row * stride + from + x] = soften(&sSoft[row * stride + x], row, SCREEN_HEIGHT, stride, 16);
    }

    for (row = 0; row < (s32)gViewHeight; row++)
    {
        u16 *pixels = picture + row * stride;
        s32 y = row - view->top;
        bool32 isInside = y >= 0 && y < SCREEN_HEIGHT;

        if (!isInside && isPlain[y > 0])
        {
            clear_pixels(pixels, 0, stride, colours[y > 0]);
            continue;
        }

        y = y < 0 ? -1 - y : y >= SCREEN_HEIGHT ? 2 * SCREEN_HEIGHT - 1 - y : y;
        for (x = 0; x < stride; x++)
        {
            s32 at = x - from;

            if (isInside && at >= 0 && at < width)
                continue;
            at = at < 0 ? -1 - at : at >= width ? 2 * width - 1 - at : at;
            pixels[x] = sScene[y * stride + from + at];
        }
        draw_ends(row, pixels);
    }
}

/* A screen with a plain edge, such as the logos or the flash before a battle, goes on to the edge of the view. */
void video_end_picture(u16 *picture)
{
    const struct View *view = &gViewShown;
    const u16 *screen = picture + view->top * gViewWidth + view->left;
    u16 colour = *screen;
    s32 y;

    if (view->backdrop != 0 && !view->showsMap)
        draw_shadow(picture);
    if (view->showsMap && view->isBattle && !view->isHeld && gViewWidth != SCREEN_WIDTH)
        draw_bars(picture);
    if (view->showsMap && !view->isBattle && !view->isHeld)
    {
        look_at_ends(picture);
        if (is_plain(screen))
            clear_pixels(picture, 0, gViewWidth * gViewHeight, colour);
    }
    if (!is_scene())
        return;
    if (view->wideLayers != 0 || !has_plain_edge(screen))
    {
        look_at_ends(picture);
        surround_scene(picture);
        return;
    }

    for (y = 0; y < (s32)gViewHeight; y++)
    {
        u16 *pixels = picture + y * gViewWidth;
        bool32 isInside = y >= view->top && y < view->top + SCREEN_HEIGHT;

        clear_pixels(pixels, 0, isInside ? view->left : (s32)gViewWidth, colour);
        clear_pixels(pixels, view->left + SCREEN_WIDTH, gViewWidth, colour);
    }
}

void video_draw_line(u32 y, u16 *picture)
{
    static u16 sHeld[VIEW_HEIGHT_MAX * VIEW_WIDTH_MAX];
    static bool8 sWasHeld;
    u32 row = y == 0 ? 0 : gViewShown.top + y;
    u32 end = y == SCREEN_HEIGHT - 1 ? gViewHeight : gViewShown.top + y + 1;
    u32 i;

    if (y == 0)
    {
        if (gViewShown.isHeld && !sWasHeld)
            for (i = 0; i < gViewWidth * gViewHeight; i++)
                sHeld[i] = picture[i];
        sWasHeld = gViewShown.isHeld;
    }

    update_affine(&sAffine[0], 2);
    update_affine(&sAffine[1], 3);

    for (; row < end; row++)
    {
        if (gViewShown.isHeld)
            draw_held_row(row, sHeld + row * gViewWidth, picture + row * gViewWidth);
        else
            draw_row(row, picture + row * gViewWidth);
    }

    for (i = 0; i < 2; i++)
    {
        sAffine[i].x += (s16)IO(IO_BG2PA + i * 16 + 2);
        sAffine[i].y += (s16)IO(IO_BG2PA + i * 16 + 6);
    }
}
