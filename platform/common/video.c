/* The GBA's picture hardware. */

#include "global.h"
#include "field/map_data.h"
#include "platform/video.h"
#include "platform/view.h"
#include "struct/area_entry.h"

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
static bool8 sBgShows[4]; /* or sBgLine is clear */
static s32 sBgsFrom; /* where a line can show, but for the map's layers */
static s32 sBgsTo;
static struct ObjPixel sObjLine[VIEW_WIDTH_MAX];
static u32 sDispcnt; /* of the row that is drawn */
static bool8 sHidesIcons;
static bool8 sHasObjs; /* in sObjLine */
static s32 sObjsFrom; /* and where */
static s32 sObjsTo = VIEW_WIDTH_MAX;
static u8 sObjPriorities; /* a bit for each */
static bool8 sHasEffectObjs; /* those that blend, or are a window */

/* The sprites that are fading or see-through, in front of what else is there */
static struct
{
    u16 colour;
    u8 priority;
    u8 level;
} sFaintLine[VIEW_WIDTH_MAX];
static bool8 sHasFaintObjs;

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

static void clear_pixels(u16 *pixels, s32 from, s32 to, u16 value)
{
    for (; from < to; from++)
        pixels[from] = value;
}

/* The four bytes of a row of a tile, the first one lowest */
#ifdef BIG_ENDIAN_PORT
#define TILE_ROW(pixels) __builtin_bswap32(*(const u32 *)(pixels))
#else
#define TILE_ROW(pixels) (*(const u32 *)(pixels))
#endif

/* A row of a tile from tileX on, over what is there: count pixels, at most to its end. Returns whether it shows. */
static inline bool32 draw_tile(u32 cnt, u32 entry, u32 tileX, u32 tileY, s32 count, u16 *out)
{
    u32 tiles = (cnt >> 2 & 3) * 0x4000;
    bool32 isFlipped = (entry & 0x400) != 0;
    const u16 *colours = (const u16 *)gHwPltt;
    s32 i;

    if (entry & 0x800)
        tileY = 7 - tileY;

    if (cnt & 0x80)
    {
        u32 at = tiles + (entry & 0x3FF) * 64 + tileY * 8;
        const u8 *pixels = gHwVram + at + (isFlipped ? 7 - tileX : tileX);
        s32 step = isFlipped ? -1 : 1;

        if (at >= BG_TILE_AREA)
            return FALSE;
        for (i = 0; i < count; i++, pixels += step)
            if (*pixels != 0)
                out[i] = colours[*pixels] & 0x7FFF;
    }
    else
    {
        u32 at = tiles + (entry & 0x3FF) * 32 + tileY * 4;
        u32 bits;

        if (at >= BG_TILE_AREA)
            return FALSE;
        bits = TILE_ROW(gHwVram + at);
        if (bits == 0)
            return FALSE;

        colours += (entry >> 12) * 16;
        if (count == 8 && !((bits - 0x11111111) & ~bits & 0x88888888)) /* no pixel is 0 */
        {
            if (isFlipped)
                for (i = 0; i < 8; i++)
                    out[7 - i] = colours[bits >> i * 4 & 15] & 0x7FFF;
            else
                for (i = 0; i < 8; i++)
                    out[i] = colours[bits >> i * 4 & 15] & 0x7FFF;
        }
        else if (isFlipped)
        {
            for (i = 0, bits <<= tileX * 4; i < count; i++, bits <<= 4)
                if (bits >> 28)
                    out[i] = colours[bits >> 28] & 0x7FFF;
        }
        else
        {
            for (i = 0, bits >>= tileX * 4; i < count; i++, bits >>= 4)
                if (bits & 15)
                    out[i] = colours[bits & 15] & 0x7FFF;
        }
    }
    return TRUE;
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

#define MAP_ENTRY(numbers, x, y) gViewShown.metatiles[(numbers)[(x) >> 4]][((y) >> 3 & 1) * 2 + ((x) >> 3 & 1)]

/* Part of a row in a room with RoomEnds: the pixels from `from` to `to` are what the place moved by (moveX, moveY) has. */
struct RowPart
{
    s32 from;
    s32 to;
    s32 moveX;
    s32 moveY;
    s32 stepY; /* what moveY changes by in the next row */
    bool8 isShown;
    bool8 isFlat; /* all like the first one */
    bool8 isMirrored; /* moveX - x instead of x + moveX */
    const struct FramePiece *piece; /* the place is in its room */
};

#define MAIN_BG       3 /* the layer that is as large as the room */
#define ROW_PARTS_MAX (VIEW_WIDTH_MAX / END_CELL * 2 + 4)

struct RowParts
{
    u32 count; /* 0: the room has no RoomEnds */
    struct RowPart parts[ROW_PARTS_MAX];
};

static struct RowParts sRowParts[4][END_STACK_MAX]; /* of each BG */
static s32 sPartsStart[4]; /* the place in the layer that they were found for */
static u32 sPartsRow;      /* the row that they are for */
static u16 sMirrored[VIEW_WIDTH_MAX];

/* The place in the layer that is at the left of the view */
static s32 find_layer_start(u32 bg)
{
    const struct ViewLayer *layer = &gViewShown.layers[bg];

    return layer->originX + sign_extend(IO(IO_BGHOFS + bg * 4) - layer->scrollX, 9);
}

static s32 find_layer_row(u32 bg, s32 row)
{
    const struct ViewLayer *layer = &gViewShown.layers[bg];

    return row + layer->originY + sign_extend(IO(IO_BGVOFS + bg * 4) - layer->scrollY, 8);
}

static void find_layer_parts(u32 bg, s32 y, struct EndLayer *endLayer)
{
    const struct ViewLayer *room = &gViewShown.layers[MAIN_BG];
    struct RowParts *parts = &sRowParts[bg][endLayer->behind];
    struct RowPart *part = NULL;
    struct EndSource source;
    s32 i;

    parts->count = 0;
    for (i = 0; i < (s32)gViewWidth; i += source.count)
    {
        s32 x = i + room->originX;
        s32 moveX;
        s32 moveY;

        room_ends_look_up(gViewShown.ends, endLayer, x, y, room->x.size, room->y.size, &source);
        moveX = source.isMirrored ? source.x + x - 2 * room->originX : source.x - x;
        moveY = source.y - y;
        if (source.count > gViewWidth - i)
            source.count = gViewWidth - i;
        if (part != NULL && part->isShown == source.isShown && part->isFlat == source.isFlat &&
            part->isMirrored == source.isMirrored && part->piece == source.piece &&
            (!source.isShown || (part->moveY == moveY && part->stepY == source.stepY - 1 && (source.isFlat ? part->moveX + part->from == moveX + i : part->moveX == moveX))))
        {
            part->to += source.count;
            continue;
        }
        part = &parts->parts[parts->count++];
        part->from = i;
        part->to = i + source.count;
        part->moveX = moveX;
        part->moveY = moveY;
        part->stepY = source.stepY - 1;
        part->isShown = source.isShown;
        part->isFlat = source.isFlat;
        part->isMirrored = source.isMirrored;
        part->piece = source.piece;
    }
}

/* The parts are found once for all rows of a cell. */
static void find_row_parts(u32 row)
{
    const struct ViewLayer *room = &gViewShown.layers[MAIN_BG];
    s32 y = row + room->originY;
    bool32 isInside = y >= 0 && y < room->y.size && room->originX >= 0 && room->originX + (s32)gViewWidth <= room->x.size;
    u32 bg;

    for (bg = 0; bg < ARRAY_COUNT(sRowParts); bg++)
    {
        const struct ViewLayer *layer = &gViewShown.layers[bg];
        struct EndLayer endLayer;
        bool32 isSameCell;
        u32 behind;
        u32 i;

        if (!gViewShown.showsMap || gViewShown.ends == NULL || isInside || layer->metatileNumbers == NULL || layer->isMask)
        {
            for (behind = 0; behind < END_STACK_MAX; behind++)
                sRowParts[bg][behind].count = 0;
            continue;
        }
        /* The pieces of a layer that repeats needn't have the same cells as the room. */
        isSameCell = (y & (END_CELL - 1)) != 0 && !(gViewShown.ends->pieceCount != 0 && layer->x.wraps);
        if (row == sPartsRow + 1 && isSameCell && sRowParts[bg][0].count != 0 && sPartsStart[bg] == find_layer_start(bg))
        {
            for (behind = 0; behind < gViewShown.ends->stack || behind == 0; behind++)
                for (i = 0; i < sRowParts[bg][behind].count; i++)
                    sRowParts[bg][behind].parts[i].moveY += sRowParts[bg][behind].parts[i].stepY;
            continue;
        }

        sPartsStart[bg] = find_layer_start(bg);
        endLayer.bg = bg;
        endLayer.width = layer->x.wraps ? layer->x.size : 0;
        endLayer.y = place_on_layer(find_layer_row(bg, row), &layer->y, FALSE);
        endLayer.shift = sPartsStart[bg] - room->originX;
        room_ends_choose(gViewShown.ends, &endLayer, y, room->y.size);
        for (behind = 0; behind < END_STACK_MAX; behind++)
        {
            endLayer.behind = behind;
            sRowParts[bg][behind].count = 0;
            if (behind == 0 || behind < gViewShown.ends->stack)
                find_layer_parts(bg, y, &endLayer);
        }
    }
    sPartsRow = row;
}

static void draw_map_part(u32 bg, s32 row, s32 moveX, s32 from, s32 to, u16 *out)
{
    const struct ViewLayer *layer = &gViewShown.layers[bg];
    u32 cnt = IO(IO_BGCNT + bg * 2);
    s32 startX = find_layer_start(bg) + moveX;
    s32 y = find_layer_row(bg, row);
    const u16 *numbers;
    s32 i;

    y = place_on_layer(y, &layer->y, layer->isMask);
    if (layer->metatileNumbers == NULL || layer->x.size == 0 || y < 0 || y >= layer->y.size)
        return;

    numbers = layer->metatileNumbers + (y >> 4) * layer->stride;
    for (i = from; i < to;)
    {
        s32 at = startX + i;
        s32 x = place_on_layer(at, &layer->x, layer->isMask);
        s32 count = 1;

        if (x < 0 || x >= layer->x.size)
        {
            i++;
        }
        else if (!layer->isMask && (x == at || layer->x.wraps))
        {
            s32 end = !layer->x.wraps && layer->x.mirrors && layer->x.to < layer->x.size ? layer->x.to : layer->x.size;

            if (end > x + to - i)
                end = x + to - i;
            for (; x < end; x += count, i += count)
            {
                count = 8 - (x & 7);
                if (count > end - x)
                    count = end - x;
                draw_tile(cnt, MAP_ENTRY(numbers, x, y), x & 7, y & 7, count, out + i);
            }
        }
        else
        {
            if (!layer->isMask)
                count = (x & 7) + 1;
            if (!layer->isMask && at < layer->x.from && count > layer->x.from - at)
                count = layer->x.from - at;
            if (count > to - i)
                count = to - i;
            if (layer->isMask)
                draw_tile(cnt, MAP_ENTRY(numbers, x, y), x & 7, y & 7, count, out + i);
            else
                draw_tile(cnt, MAP_ENTRY(numbers, x, y) ^ 0x400, 7 - (x & 7), y & 7, count, out + i);
            i += count;
        }
    }
}

/* From the map of another room, as it is in the ROM */
static void draw_piece_part(u32 bg, s32 y, s32 moveX, s32 from, s32 to, const struct FramePiece *piece, u16 *out)
{
    u32 room = piece->room;
    u32 number = gMapLayoutSets[room].layers[MAIN_BG - bg];
    const struct MetatilePair *pair = &gMapMetatilePairs[gAreaEntryTable[room].metatileSet];
    const u16 *low = ENTRY_AT((const u8 *)gMapMetatileSets, gMapMetatileSets, pair->low);
    const u16 *high = ENTRY_AT((const u8 *)gMapMetatileSets, gMapMetatileSets, pair->high);
    u32 cnt = IO(IO_BGCNT + bg * 2);
    const struct ViewLayer *layer = &gViewShown.layers[bg];
    const u8 *layout;
    s32 width;
    s32 count;
    s32 i;

    if (number == NO_LAYOUT)
        return;
    layout = ENTRY_AT((const u8 *)gMapLayouts, gMapLayouts, number);
    moveX += gViewShown.layers[MAIN_BG].originX;
    y += gViewShown.layers[MAIN_BG].originY;
    if (!layer->x.wraps)
    {
        moveX += find_layer_start(bg) - layer->originX;
        y += sign_extend(IO(IO_BGVOFS + bg * 4) - layer->scrollY, 8);
    }
    y = keep_within(y, layout[1] * SCREEN_HEIGHT);
    width = layout[0] * SCREEN_WIDTH;
    layout += 2 + (y >> 4) * ((layout[0] * 15 + 3) / 4) * 5;

    for (i = from; i < to; i += count)
    {
        s32 x = keep_within(i + moveX, width);
        const u8 *four = layout + (x >> 6) * 5;
        u32 metatile = (four[0] << (x >> 4 & 3) * 2 & 0xC0) << 2 | four[1 + (x >> 4 & 3)];
        const u16 *tiles = (metatile < METATILE_SET_SIZE / 4 ? low : high) + metatile % (METATILE_SET_SIZE / 4) * 4;

        count = 8 - (x & 7);
        if (count > to - i)
            count = to - i;
        draw_tile(cnt, tiles[(y >> 3 & 1) * 2 + (x >> 3 & 1)], x & 7, y & 7, count, out + i);
    }
}

static void draw_row_parts(u32 bg, u32 row, const struct RowParts *parts, u16 *out)
{
    u32 i;

    for (i = 0; i < parts->count; i++)
    {
        const struct RowPart *part = &parts->parts[i];
        u16 pixel = CLEAR;

        if (!part->isShown)
            continue;
        if (part->piece != NULL)
        {
            draw_piece_part(bg, row + part->moveY, part->moveX, part->from, part->to, part->piece, out);
        }
        else if (part->isMirrored)
        {
            u32 count = part->to - part->from;
            u32 x;

            clear_pixels(sMirrored, 0, count, CLEAR);
            draw_map_part(bg, row + part->moveY, part->moveX - part->to + 1, 0, count, sMirrored);
            for (x = 0; x < count; x++)
                if (sMirrored[count - 1 - x] != CLEAR)
                    out[part->from + x] = sMirrored[count - 1 - x];
        }
        else if (part->isFlat)
        {
            draw_map_part(bg, row + part->moveY, part->moveX + part->from, 0, 1, &pixel);
            if (pixel != CLEAR)
                clear_pixels(out, part->from, part->to, pixel);
        }
        else
        {
            draw_map_part(bg, row + part->moveY, part->moveX, part->from, part->to, out);
        }
    }
}

/* A layer of the room, from its map instead of the part that is in VRAM, over what is there */
static void draw_map_layer(u32 bg, u32 row, s32 from, s32 to, u16 *out)
{
    s32 behind;

    if (sRowParts[bg][0].count == 0)
        draw_map_part(bg, row, 0, from, to, out);
    else
        for (behind = END_STACK_MAX - 1; behind >= 0; behind--)
            draw_row_parts(bg, row, &sRowParts[bg][behind], out);
}

#define SKY_BG          1
#define SKY_WIDTH       512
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

/* The first count pixels of a row of the sky; count: a multiple of 8 */
static void read_sky(u32 y, u32 count, u16 *out)
{
    u32 cnt = IO(IO_BGCNT + SKY_BG * 2);
    u32 at = (cnt >> 8 & 31) * 0x800 + (y >> 3) * 64;
    u32 x;

    clear_pixels(out, 0, count, CLEAR);
    for (x = 0; x < count; x += 8)
        draw_tile(cnt, VRAM16((at + (x & 0x100 ? 0x800 : 0) + (x >> 3 & 31) * 2) & 0xFFFF), 0, y & 7, 8, out + x);
}

/* The sky of the title goes on: to the sides, above with the other halves of the clouds, below with more banks. */
static void draw_sky(s32 line, u16 *out)
{
    u32 scrollX = IO(IO_BGHOFS + SKY_BG * 4);
    u32 bank = line < SCREEN_HEIGHT ? 0 : 1 + (line - SCREEN_HEIGHT) / SKY_BANK_ROWS;
    u16 sky = sky_pixel(0, SKY_BANK_TOP);
    u16 shade = sky_pixel(1, SCREEN_HEIGHT - 2);
    static u16 pixels[SKY_WIDTH];
    s32 y = line;
    u32 px;
    u32 x;

    if (line < 0)
        y = -1 - line < SKY_PLAIN_ROW ? -1 - line : SKY_PLAIN_ROW;
    else if (bank != 0)
        y = SKY_BANK_TOP + 1 + (line - SCREEN_HEIGHT) % SKY_BANK_ROWS;

    if (y >= SKY_BANK_TOP)
    {
        read_sky(y, SKY_BANK_PERIOD, pixels);
        px = (SKY_BANK_PERIOD * 8 - gViewShown.left + bank * SKY_BANK_PERIOD / 2) % SKY_BANK_PERIOD;
        for (x = 0; x < gViewWidth; x++)
        {
            out[x] = bank != 0 && pixels[px] == sky ? shade : pixels[px];
            if (++px == SKY_BANK_PERIOD)
                px = 0;
        }
        return;
    }

    read_sky(y, SKY_WIDTH, pixels);
    if (line < 0)
    {
        static u16 plain[SKY_WHOLE_END];

        read_sky(SKY_PLAIN_ROW, SKY_WHOLE_END, plain);
        for (px = SKY_WHOLE_CLOUD; px < SKY_WHOLE_END; px++)
            pixels[px] = plain[px];
    }
    for (x = 0; x < gViewWidth; x++)
        out[x] = pixels[(x - gViewShown.left + scrollX) % SKY_WIDTH];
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
    s32 left = gViewShown.left;
    s32 count;
    s32 i;

    clear_pixels(out, 0, left, CLEAR);
    clear_pixels(out, left + SCREEN_WIDTH, gViewWidth, CLEAR);
    for (i = 0; i < (s32)gViewWidth; i += count)
    {
        s32 end = i < left ? left : (s32)gViewWidth;
        s32 x;

        if (i == left)
            i += SCREEN_WIDTH;
        x = place_on_layer(startX + i, &layer->x, FALSE);
        count = x == startX + i || layer->x.wraps ? 8 - (x & 7) : 1; /* mirrored */
        if (count > end - i)
            count = end - i;
        draw_tile(cnt, tiles[x >> 3], x & 7, y & 7, count, out + i);
    }
}

/* out: the pixels from to to, where 0 is the left edge of the GBA's screen. Returns whether any may show. */
static bool32 draw_text_bg(u32 bg, u32 line, s32 from, s32 to, u16 *out)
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
        bool32 shows = FALSE;
        s32 count;

        clear_pixels(out, 0, to - from, CLEAR);
        for (x = from; x < to; x += count)
        {
            u32 px = (x + scrollX) & width;
            u32 entry = VRAM16((map + (px & 0x100 ? 0x800 : 0) + (px >> 3 & 31) * 2) & 0xFFFF);

            count = 8 - (px & 7);
            if (count > to - x)
                count = to - x;
            shows |= draw_tile(cnt, entry, px & 7, y & 7, count, out + x - from);
        }
        return shows;
    }

    for (x = from; x < to; x++)
    {
        u32 px = (x - (u32)(x + MOSAIC_PERIOD) % mosaicX + scrollX) & width;
        u32 entry = VRAM16((map + (px & 0x100 ? 0x800 : 0) + (px >> 3 & 31) * 2) & 0xFFFF);

        out[x - from] = tile_pixel(cnt, entry, px & 7, y & 7);
    }
    return TRUE;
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

/* The same for count pixels of a tile map from a place on, in 256ths of a pixel. Returns whether any shows. */
static bool32 draw_turned_tiles(u32 cnt, s32 x, s32 y, s32 stepX, s32 stepY, s32 count, u16 *out)
{
    const u16 *colours = (const u16 *)gHwPltt;
    const u8 *vram = gHwVram;
    u32 map = (cnt >> 8 & 31) * 0x800;
    u32 tiles = (cnt >> 2 & 3) * 0x4000;
    u32 size = 128 << (cnt >> 14);
    u32 shift = 4 + (cnt >> 14);
    u32 wrap = cnt & 0x2000 ? size - 1 : ~0;
    u32 shows = 0;
    s32 i;

    for (i = 0; i < count; i++, x += stepX, y += stepY)
    {
        u32 tileX = x >> 8 & wrap;
        u32 tileY = y >> 8 & wrap;
        u32 colour = 0;
        u32 at;

        if (tileX < size && tileY < size)
        {
            at = tiles + vram[(map + (tileY >> 3 << shift) + (tileX >> 3)) & 0xFFFF] * 64 + (tileY & 7) * 8 + (tileX & 7);
            colour = at < BG_TILE_AREA ? vram[at] : 0;
        }
        out[i] = colour != 0 ? colours[colour] & 0x7FFF : CLEAR;
        shows |= colour;
    }
    return shows != 0;
}

/* out: the pixels from to to, where 0 is the left edge of the GBA's screen; beyond: lines from the one that the
 * reference point is for. Returns whether any may show. */
static bool32 draw_affine_bg(u32 bg, u32 mode, u32 line, s32 beyond, s32 from, s32 to, u16 *out)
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

    if (mode < 3 && mosaicX == 1)
        return draw_turned_tiles(cnt, startX + from * stepX, startY + from * stepY, stepX, stepY, to - from, out);

    for (x = from; x < to; x++)
    {
        s32 column = x - x % mosaicX;

        out[x - from] = affine_pixel(mode, cnt, (startX + column * stepX) >> 8, (startY + column * stepY) >> 8);
    }
    return TRUE;
}

/* A sprite of the picture that is drawn */
struct ShownObj
{
    const u16 *attrs;
    bool32 hasPlace; /* or it is only known by its attributes: on the GBA's screen or not at all */
    s32 x;
    s32 y;
    s32 boxHeight;
    bool32 isCovered; /* below the GBA's screen */
    u32 level; /* see ViewSprite */
};

static struct ShownObj sShownObjs[OAM_ENTRIES + VIEW_SPRITES_MAX];
static u32 sShownObjCount;

static const u8 sObjSizes[3][4][2] = {
    {{8, 8}, {16, 16}, {32, 32}, {64, 64}},
    {{16, 8}, {32, 8}, {32, 16}, {64, 32}},
    {{8, 16}, {8, 32}, {16, 32}, {32, 64}},
};

/* Pixels of a row, from to to of the sprite, that is neither turned nor a window */
static void draw_plain_obj(u32 attr1, u32 attr2, s32 width, s32 y, u32 dispcnt, bool32 blends, s32 from, s32 to, s32 left)
{
    const u16 *colours = (const u16 *)gHwPltt + 0x100 + (attr2 >> 12) * 16;
    u32 tile = (attr2 & 0x3FF) + (dispcnt & 0x40 ? (y >> 3) * (width >> 3) : (y >> 3) * 32);
    u32 priority = attr2 >> 10 & 3;
    u32 flip = attr1 & 0x1000 ? width - 1 : 0; /* the widths are powers of two */
    u32 loaded = ~0;
    u32 bits = 0;
    s32 column;

    for (column = from; column < to; column++)
    {
        struct ObjPixel *pixel = &sObjLine[left + column];
        u32 x = column ^ flip;
        u32 colour;

        if (x >> 3 != loaded)
        {
            loaded = x >> 3;
            bits = TILE_ROW(gHwVram + OBJ_AREA + ((tile + loaded) & 0x3FF) * 32 + (y & 7) * 4);
        }
        if (priority >= pixel->priority && pixel->colour != CLEAR)
            continue;

        colour = bits >> (x & 7) * 4 & 15;
        if (colour != 0)
        {
            pixel->colour = colours[colour] & 0x7FFF;
            pixel->blends = blends;
            sHasObjs = TRUE;
            sHasEffectObjs |= blends;
        }
        pixel->priority = priority;
    }
}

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
    if (from0 < left)
        from0 = left;
    if (from0 < to && sObjsFrom > from0)
        sObjsFrom = from0;
    if (from0 < to && sObjsTo < to)
        sObjsTo = to;
    sObjPriorities |= 1 << (attr2 >> 10 & 3);

    if (!affine && mosaicX == 1 && !colours256 && mode != 2 && obj->level == VIEW_SPRITE_FULL && (dispcnt & 7) < 3)
    {
        draw_plain_obj(attr1, attr2, width, attr1 & 0x2000 ? height - 1 - row : row, dispcnt, mode == 1, from0 - left, to - left,
                       left);
        return;
    }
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
        else if (obj->level < VIEW_SPRITE_FULL)
        {
            if (colour == 0 || sFaintLine[screenX].level != 0 || (pixel->colour != CLEAR && pixel->priority <= priority))
                continue;
            sFaintLine[screenX].colour = PLTT16(0x100 + colour) & 0x7FFF;
            sFaintLine[screenX].priority = priority;
            sFaintLine[screenX].level = obj->level;
            sHasObjs = sHasEffectObjs = sHasFaintObjs = TRUE;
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

/* A see-through line in front of what is there, but opaque where isBare is set, if given; the same colours often follow each
 * other */
static void blend_line(const u16 *line, s32 from, s32 to, u32 weightA, u32 weightB, const u8 *isBare, u16 *out)
{
    u32 a = 0;
    u32 b = 0;
    u32 sum = 0;

    for (; from < to; from++)
    {
        if (line[from] == CLEAR)
            continue;
        if (isBare != NULL && isBare[from])
        {
            out[from] = line[from];
            continue;
        }
        if (line[from] != a || out[from] != b)
        {
            a = line[from];
            b = out[from];
            sum = blend(a, b, weightA, weightB);
        }
        out[from] = sum;
    }
}

static u32 at_most_16(u32 weight)
{
    return weight > 16 ? 16 : weight;
}

/* value: less than the size of the screen, which stop may be beyond */
static bool32 within(u32 value, u32 range)
{
    u32 start = range >> 8;
    u32 stop = range & 0xFF;

    return start <= stop ? value >= start && value < stop : value >= start || value < stop;
}

/* A round light over a battle: BG2 in one colour, seen through window 0 */
static bool32 has_flash(void)
{
    return gViewShown.isBattle && gViewShown.lightRadius != 0 && gViewWidth != SCREEN_WIDTH;
}

/* Whether window 0 goes on at a place beyond the sides of the GBA's screen, or in its outermost columns, which the
 * game leaves dark */
static bool32 in_light(s32 x, s32 line)
{
    s32 dx = x - gViewShown.lightX;
    s32 dy = line - gViewShown.lightY;

    return (IO(IO_WINH) != 0 || has_flash()) && dx * dx + dy * dy < gViewShown.lightRadius * gViewShown.lightRadius;
}

#define NO_GLASS   4
#define CLEAR_PAIR 0x80008000

static void lay_over(const u16 *line, s32 from, s32 to, u16 *out)
{
    s32 x;

    for (x = from; x + 1 < to; x += 2)
    {
        u32 pair = *(const u32 *)(line + x);

        if ((pair & CLEAR_PAIR) == 0)
        {
            *(u32 *)(out + x) = pair;
            continue;
        }
        if (line[x] != CLEAR)
            out[x] = line[x];
        if (line[x + 1] != CLEAR)
            out[x + 1] = line[x + 1];
    }
    if (x < to && line[x] != CLEAR)
        out[x] = line[x];
}

static void lay_glass(const u16 *line, u32 backdrop, u32 weightA, u32 weightB, const u16 *masks, u16 *out)
{
    u32 a = CLEAR;
    u32 b = CLEAR;
    u32 sum = 0;
    s32 to = sBgsTo;
    s32 x;

    for (x = sBgsFrom; x < to; x++)
    {
        u32 behind = out[x];

        if (line[x] == CLEAR)
            continue;
        if (masks != NULL && !(masks[x] >> LAYER_EFFECTS & 1))
        {
            out[x] = line[x];
            continue;
        }
        if (line[x] != a || behind != b)
        {
            a = line[x];
            b = behind;
            sum = blend(a, b == CLEAR ? backdrop : b, weightA, weightB);
        }
        out[x] = sum;
    }
}

/* Without windows and effects: from the back to the front; glass: the see-through BG, or NO_GLASS; masks: where it is
 * see-through, or NULL */
static void compose_plain(const u8 *order, u32 bgs, u32 glass, u32 weightA, u32 weightB, const u16 *masks, u16 *out,
                          u8 *isClear)
{
    u16 backdrop = PLTT16(0) & 0x7FFF;
    s32 width = gViewWidth;
    s32 objsFrom = sObjsFrom;
    s32 objsTo = sObjsTo;
    s32 priority;
    s32 x;

    clear_pixels(out, 0, width, CLEAR);
    for (priority = 3; priority >= 0; priority--)
    {
        while (bgs > 0 && (IO(IO_BGCNT + order[bgs - 1] * 2) & 3) == priority)
        {
            u32 bg = order[--bgs];

            if (bg == glass)
                lay_glass(sBgLine[bg], backdrop, weightA, weightB, masks, out);
            else
                lay_over(sBgLine[bg], sBgsFrom, sBgsTo, out);
        }
        for (x = objsFrom; x < objsTo && sObjPriorities >> priority & 1; x++)
            if (sObjLine[x].priority == priority && sObjLine[x].colour != CLEAR)
                out[x] = sObjLine[x].colour;
    }

    memset(isClear, 0, width);
    for (x = 0; x < width; x++)
        if (out[x] == CLEAR)
        {
            isClear[x] = TRUE;
            out[x] = backdrop;
        }
}

/* Whether the registers still show the layers of the room where the game puts them */
static bool32 is_map_layer(u32 bg)
{
    const struct ViewLayer *layer = &gViewShown.layers[bg];

    return gViewShown.showsMap && layer->isMap && (IO(IO_BGCNT + bg * 2) >> 8 & 31) == layer->screenBase;
}

/* Whether only a layer of the map, and none else, blends with what lies behind it */
static bool32 is_pane(u32 pane, u32 maps)
{
    return (pane & (pane - 1)) == 0 && maps & pane && (IO(IO_BLDCNT) >> 6 & 3) == 1;
}

/* Whether compose_direct can do a row: no layer has an effect but those of sprites and maybe the pane, a see-through layer
 * of the map, and windows only hide layers with text. maps: the layers from the room's map */
static bool32 is_direct(u32 dispcnt, u32 shown, u32 *maps, u32 *pane)
{
    u32 bldcnt = IO(IO_BLDCNT);
    u32 windows = dispcnt >> 13;
    u32 all = shown | 1 << LAYER_BACKDROP;
    u32 second = bldcnt >> 8 & all;
    u32 passes = 0x3F;
    u32 last = 4;
    u32 base;
    u32 bg;

    *maps = 0;
    *pane = (bldcnt >> 6 & 3) != 0 ? bldcnt & all : 0;
    if ((dispcnt & 7) != 0 || !gViewShown.showsMap || gViewShown.backdrop != 0 || gViewShown.lightRadius != 0)
        return FALSE;

    for (bg = 0; bg < 4; bg++)
        if (shown >> bg & 1 && is_map_layer(bg))
        {
            *maps |= 1 << bg;
            if ((IO(IO_BGCNT + bg * 2) & 3) < last)
                last = IO(IO_BGCNT + bg * 2) & 3;
        }
    base = *maps | 1 << LAYER_BACKDROP;

    if (windows != 0)
        passes = IO(IO_WINOUT);
    if (windows & 1)
        passes &= IO(IO_WININ);
    if (windows & 2)
        passes &= IO(IO_WININ) >> 8;
    if (windows & 4)
        passes &= IO(IO_WINOUT) >> 8;
    if ((passes & (*maps | 1 << LAYER_OBJ | 1 << LAYER_EFFECTS)) != (*maps | 1 << LAYER_OBJ | 1 << LAYER_EFFECTS) ||
        (*pane != 0 && !is_pane(*pane, *maps)))
        return FALSE;
    if (*pane != 0)
        return TRUE;

    /* A layer that sprites don't blend with must be in front of the map. */
    if (second != 0 && (second & base) != base)
        return FALSE;
    for (bg = 0; bg < 4 && second != 0; bg++)
        if (shown >> bg & 1 && !(second >> bg & 1) && (IO(IO_BGCNT + bg * 2) & 3) >= last)
            return FALSE;
    return TRUE;
}

static void draw_map_line(u32 bg, u32 row)
{
    clear_pixels(sBgLine[bg], 0, gViewWidth, CLEAR);
    draw_map_layer(bg, row, 0, gViewWidth, sBgLine[bg]);
}

static void cover(const u16 *line, s32 from, s32 to, u8 bare, u8 *isBare, u16 *out)
{
    for (; from < to; from++)
        if (line[from] != CLEAR)
        {
            out[from] = line[from];
            isBare[from] = bare;
        }
}

/* The same for a room or a battle: its layers, `maps`, are drawn onto the picture, from the back to the front; the other
 * layers come from sBgLine. All a sprite can blend with is then what is in the picture. */
static void compose_direct(u32 row, u32 shown, u32 maps, u32 pane, s32 from, s32 to, u16 *out)
{
    u32 bldcnt = IO(IO_BLDCNT);
    u32 effect = bldcnt >> 6 & 3;
    u32 weightA = at_most_16(IO(IO_BLDALPHA) & 31);
    u32 weightB = at_most_16(IO(IO_BLDALPHA) >> 8 & 31);
    u32 brightness = at_most_16(IO(IO_BLDY) & 31);
    static u8 isBare[VIEW_WIDTH_MAX]; /* of what sprites or the pane don't blend with */
    u32 bare = ~(bldcnt >> 8); /* the layers that they don't blend with */
    bool32 isUnderPane = pane != 0;
    bool32 isAllBare = bare >> LAYER_BACKDROP & 1;
    bool32 isMixed = FALSE; /* isBare has it for each pixel, instead of isAllBare for all */
    bool32 hasSecond = bldcnt >> (8 + LAYER_BACKDROP) & 1;
    bool32 hasBare = pane == 0 && hasSecond && (bldcnt >> 8 & shown) != shown;
    u32 always = bldcnt >> LAYER_OBJ & 1 ? effect : 0; /* the effect of all sprites */
    s32 priority;
    s32 bg;
    s32 x;

    clear_pixels(out, 0, gViewWidth, PLTT16(0) & 0x7FFF);
    for (x = 0; x < (s32)gViewWidth && hasBare; x++)
        isBare[x] = FALSE;
    for (priority = 3; priority >= 0; priority--)
    {
        for (bg = 3; bg >= 0; bg--)
        {
            const u16 *line = sBgLine[bg];

            if (!(shown >> bg & 1) || !sBgShows[bg] || (IO(IO_BGCNT + bg * 2) & 3) != priority)
                continue;
            if (pane >> bg & 1)
            {
                isUnderPane = FALSE;
                if (isAllBare && !isMixed)
                {
                    draw_map_layer(bg, row, from, to, out);
                    continue;
                }
                draw_map_line(bg, row);
                blend_line(line, from, to, weightA, weightB, isMixed ? isBare : NULL, out);
            }
            else if (isUnderPane && (isMixed || (bare >> bg & 1) != isAllBare))
            {
                if (!isMixed)
                    memset(isBare, isAllBare, gViewWidth);
                isMixed = TRUE;
                if (maps >> bg & 1)
                    draw_map_line(bg, row);
                cover(line, maps >> bg & 1 ? from : 0, maps >> bg & 1 ? to : (s32)gViewWidth, bare >> bg & 1, isBare, out);
            }
            else if (maps >> bg & 1)
                draw_map_layer(bg, row, from, to, out);
            else
                for (x = 0; x < (s32)gViewWidth; x++)
                    if (line[x] != CLEAR)
                        out[x] = line[x];
            for (x = 0; x < (s32)gViewWidth && hasBare && !(maps >> bg & 1); x++)
                if (line[x] != CLEAR)
                    isBare[x] = bare >> bg & 1;
        }

        if (isUnderPane && !isMixed && sObjPriorities >> priority & 1 && (bare >> LAYER_OBJ & 1) != isAllBare)
        {
            memset(isBare, isAllBare, gViewWidth);
            isMixed = TRUE;
        }
        for (x = sObjsFrom; x < sObjsTo && sObjPriorities >> priority & 1; x++)
        {
            const struct ObjPixel *obj = &sObjLine[x];

            if (obj->priority != priority || obj->colour == CLEAR)
                continue;
            if (pane != 0)
                isBare[x] = bare >> LAYER_OBJ & 1;
            if (hasSecond && !(hasBare && isBare[x]) && (obj->blends || always == 1))
                out[x] = blend(obj->colour, out[x], weightA, weightB);
            else if (always >= 2)
                out[x] = blend(obj->colour, always == 2 ? RGB_WHITE : RGB_BLACK, 16 - brightness, always == 2 ? brightness : 0);
            else
                out[x] = obj->colour;
        }
    }
}

/* Sets what lies in a window; at the edge of the GBA's screen it goes on. */
static void fill_window(u32 range, u16 value, u16 *masks)
{
    s32 start = range >> 8;
    s32 stop = range & 0xFF;
    s32 left = gViewShown.left;
    s32 from = start == 0 ? 0 : left + start;
    s32 to = stop >= SCREEN_WIDTH ? (s32)gViewWidth : left + stop;

    if (start > stop)
    {
        clear_pixels(masks, 0, stop != 0 ? to : 0, value);
        clear_pixels(masks, start < SCREEN_WIDTH ? from : (s32)gViewWidth, gViewWidth, value);
    }
    else if (start < stop && start < SCREEN_WIDTH)
    {
        clear_pixels(masks, from, to, value);
    }
}

/* What each part of the screen lets through, as the bits of WININ */
static u32 find_let_through(u32 windows)
{
    u32 bits = IO(IO_WINOUT);

    if (windows & 1)
        bits &= IO(IO_WININ);
    if (windows & 2)
        bits &= IO(IO_WININ) >> 8;
    if (windows & 4)
        bits &= IO(IO_WINOUT) >> 8;
    return bits;
}

/* What a window lets through at each place of a row, as the bits of WININ */
static void find_masks(u32 windows, bool32 inWindow0, bool32 inWindow1, s32 line, u16 *masks)
{
    s32 left = gViewShown.left;
    s32 x;

    clear_pixels(masks, 0, gViewWidth, IO(IO_WINOUT));
    for (x = 0; x < (s32)gViewWidth && windows & 4; x++)
        if (sObjLine[x].window)
            masks[x] = IO(IO_WINOUT) >> 8;
    if (inWindow1 && !has_flash()) /* that has the same edges as window 0 */
        fill_window(IO(IO_WINH + 2), IO(IO_WININ) >> 8, masks);
    if (!inWindow0)
        return;

    if (gViewShown.lightRadius == 0 || gViewWidth == SCREEN_WIDTH)
    {
        fill_window(IO(IO_WINH), IO(IO_WININ), masks);
        return;
    }
    for (x = 0; x < (s32)gViewWidth; x++)
    {
        s32 screenX = x - left;

        if (has_flash() || screenX <= 0 || screenX >= SCREEN_WIDTH - 1 ? in_light(screenX, line)
                                                                       : within(screenX, IO(IO_WINH)))
            masks[x] = IO(IO_WININ);
    }
}

/* Takes what the windows hide out of the layers with text. */
static void hide_text(u32 row, u32 windows, u32 layers)
{
    static u16 masks[VIEW_WIDTH_MAX];
    u32 line = keep_within(row - gViewShown.top, SCREEN_HEIGHT);
    u32 passes = IO(IO_WINOUT) & (windows & 1 ? IO(IO_WININ) : 0x3F) & (windows & 2 ? IO(IO_WININ) >> 8 : 0x3F) &
                 (windows & 4 ? IO(IO_WINOUT) >> 8 : 0x3F);
    u32 bg;
    u32 x;

    for (bg = 0; bg < 4; bg++)
        if (!sBgShows[bg])
            layers &= ~(1 << bg);
    if (windows == 0 || (passes & layers) == layers)
        return;

    find_masks(windows, windows & 1 && within(line, IO(IO_WINV)), windows & 2 && within(line, IO(IO_WINV + 2)), line,
               masks);
    for (bg = 0; bg < 4; bg++)
        for (x = 0; x < gViewWidth && layers >> bg & 1 && !(passes >> bg & 1); x++)
            if (!(masks[x] >> bg & 1))
                sBgLine[bg][x] = CLEAR;
}

static u32 priority_at(u32 layer, s32 x)
{
    return layer == LAYER_OBJ ? sObjLine[x].priority : layer < LAYER_OBJ ? IO(IO_BGCNT + layer * 2) & 3 : 4;
}

static void add_faint_obj(u32 *pixel, s32 x)
{
    u32 layer = *pixel >> 16;
    u32 level = sFaintLine[x].level;

    *pixel = (layer == LAYER_BACKDROP ? LAYER_OBJ : layer) << 16 |
             blend(sFaintLine[x].colour, *pixel & 0x7FFF, level, VIEW_SPRITE_FULL - level);
}

/* What a window or an effect does at the edge of the GBA's screen goes on to the edge of the view. */
static void compose(u32 row, u32 shown, u16 *out, u8 *isClear)
{
    u32 line = keep_within(row - gViewShown.top, SCREEN_HEIGHT);
    u32 windows = sDispcnt >> 13;
    u32 bldcnt = IO(IO_BLDCNT);
    u32 effect = bldcnt >> 6 & 3;
    u32 weightA = at_most_16(IO(IO_BLDALPHA) & 31);
    u32 weightB = at_most_16(IO(IO_BLDALPHA) >> 8 & 31);
    u32 brightness = at_most_16(IO(IO_BLDY) & 31);
    bool32 inWindow0 = windows & 1 && within(line, IO(IO_WINV));
    bool32 inWindow1 = windows & 2 && within(line, IO(IO_WINV + 2));
    u32 affected = effect != 0 ? bldcnt & 0x3F : 0; /* layers */
    static u16 masks[VIEW_WIDTH_MAX];
    static u32 over[VIEW_WIDTH_MAX]; /* the colour in front, and its layer from bit 16 on */
    static u32 under[VIEW_WIDTH_MAX]; /* the same behind it */
    s32 width = gViewWidth;
    u8 order[4];
    u32 bgs = 0;
    u32 layers = shown | 1 << LAYER_OBJ;
    bool32 showsAll;
    s32 priority;
    u32 bg;
    s32 x;

    for (priority = 0; priority < 4; priority++)
        for (bg = 0; bg < 4; bg++)
            if (shown >> bg & 1 && sBgShows[bg] && (IO(IO_BGCNT + bg * 2) & 3) == priority)
                order[bgs++] = bg;

    for (bg = 0; bg < 4; bg++)
        if (!(shown >> bg & 1 && sBgShows[bg]))
            affected &= ~(1 << bg);
    if (effect == 1)
        affected &= ~(1 << LAYER_BACKDROP);
    else if (brightness == 0)
        affected = 0;
    if (!sHasObjs)
        affected &= ~(1 << LAYER_OBJ);
    showsAll = windows == 0 || (find_let_through(windows) & layers) == layers;
    if (showsAll && affected == 0)
        windows = 0;

    if (windows == 0 && !sHasEffectObjs && affected == 0)
    {
        compose_plain(order, bgs, NO_GLASS, 0, 0, NULL, out, isClear);
        return;
    }

    if (windows != 0)
        find_masks(windows, inWindow0, inWindow1, has_flash() ? (s32)row - gViewShown.top : (s32)line, masks);

    if (showsAll && !sHasEffectObjs && effect == 1 && affected < 1 << LAYER_OBJ && (affected & (affected - 1)) == 0 &&
        ((bldcnt >> 8 | affected) & 0x3F) == 0x3F)
    {
        compose_plain(order, bgs, __builtin_ctz(affected), weightA, weightB, windows != 0 ? masks : NULL, out, isClear);
        return;
    }

    for (x = 0; x < width; x++)
        over[x] = under[x] = LAYER_BACKDROP << 16 | (PLTT16(0) & 0x7FFF);

    /* From the back to the front */
    for (priority = 3; priority >= 0; priority--)
    {
        while (bgs > 0 && (IO(IO_BGCNT + order[bgs - 1] * 2) & 3) == priority)
        {
            const u16 *line;

            bg = order[--bgs];
            line = sBgLine[bg];
            for (x = sBgsFrom; x < sBgsTo; x++)
                if (line[x] != CLEAR && (windows == 0 || masks[x] >> bg & 1))
                {
                    under[x] = over[x];
                    over[x] = bg << 16 | line[x];
                }
        }
        for (x = sObjsFrom; x < sObjsTo && sObjPriorities >> priority & 1; x++)
            if (sObjLine[x].priority == priority && sObjLine[x].colour != CLEAR && (windows == 0 || masks[x] >> LAYER_OBJ & 1))
            {
                under[x] = over[x];
                over[x] = LAYER_OBJ << 16 | sObjLine[x].colour;
            }
    }

    for (x = sObjsFrom; x < sObjsTo && sHasFaintObjs; x++)
        if (sFaintLine[x].level != 0 && (windows == 0 || masks[x] >> LAYER_OBJ & 1))
        {
            u32 layer = over[x] >> 16;

            if (sFaintLine[x].priority <= priority_at(layer, x))
                add_faint_obj(&over[x], x);
            else if (effect == 1 && layer < LAYER_OBJ && affected >> layer & 1 &&
                     sFaintLine[x].priority <= priority_at(under[x] >> 16, x))
                add_faint_obj(&under[x], x);
        }

    for (x = 0; x < width; x++)
    {
        u32 layer = over[x] >> 16;
        u32 colour = over[x] & 0x7FFF;
        bool32 blends = layer == LAYER_OBJ && sObjLine[x].blends;
        bool32 second;

        out[x] = colour;
        isClear[x] = layer == LAYER_BACKDROP;
        if (!(affected >> layer & 1) && !blends)
            continue;
        if (x > 0 && layer != LAYER_OBJ && over[x] == over[x - 1] && under[x] == under[x - 1] &&
            (windows == 0 || masks[x] == masks[x - 1]))
        {
            out[x] = out[x - 1];
            continue;
        }

        second = bldcnt >> (8 + (under[x] >> 16)) & 1 && layer != LAYER_BACKDROP;
        if (blends && second)
            out[x] = blend(colour, under[x] & 0x7FFF, weightA, weightB);
        else if ((windows != 0 && !(masks[x] >> LAYER_EFFECTS & 1)) || !(affected >> layer & 1))
            continue;
        else if (effect == 1 && second)
            out[x] = blend(colour, under[x] & 0x7FFF, weightA, weightB);
        else if (effect == 2)
            out[x] = blend(colour, RGB_WHITE, 16 - brightness, brightness);
        else if (effect == 3)
            out[x] = blend(colour, RGB_BLACK, 16 - brightness, 0);
    }
}

static u16 sKeptRoom[VIEW_HEIGHT_MAX * VIEW_WIDTH_MAX];
static s32 sKeptWidth = SCREEN_WIDTH; /* of the view at that time */
static s32 sKeptHeight = SCREEN_HEIGHT;
static u8 sCovered[SCREEN_HEIGHT][SCREEN_WIDTH]; /* what a menu in front of the room draws on */

/* a + b * weight / VIEW_LIGHT_FULL */
static u32 add_light(u32 a, u32 b, u32 weight)
{
    return weight == 0 ? a : weight == VIEW_LIGHT_FULL && a == 0 ? b : blend(a, b, 16, weight);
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

/* How much further the kept picture goes on one side of the GBA's screen */
static s32 kept_margin(s32 kept, s32 size, s32 screenSize)
{
    return (kept - screenSize) / 2 - (size - screenSize) / 2;
}

/* A row of the room that was kept. If the view has got larger since, it goes on mirrored. */
static const u16 *find_kept_row(s32 row)
{
    static u16 sRow[VIEW_WIDTH_MAX];
    struct ViewRange columns = {sKeptWidth, 0, sKeptWidth, FALSE, TRUE};
    struct ViewRange rows = {sKeptHeight, 0, sKeptHeight, FALSE, TRUE};
    const u16 *kept = sKeptRoom + place_on_layer(row + kept_margin(sKeptHeight, gViewHeight, SCREEN_HEIGHT), &rows, FALSE) * sKeptWidth;
    s32 x;

    for (x = 0; x < (s32)gViewWidth; x++)
        sRow[x] = kept[place_on_layer(x + kept_margin(sKeptWidth, gViewWidth, SCREEN_WIDTH), &columns, FALSE)];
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

static bool32 within_screen(s32 line)
{
    return line >= 0 && line < SCREEN_HEIGHT;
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

    if (line == 0 || known <= line)
        known = line + 1;
    if (!(shown >> 2 & 1 && sBgShows[2]) && !(shown >> 3 & 1 && sBgShows[3]))
    {
        own.left = 0;
        own.right = SCREEN_WIDTH;
        return ends[line] = own;
    }

    for (i = 0; i < 2; i++)
        rows[i] = shown >> (i + 2) & 1 ? sBgLine[i + 2] + left : NULL;
    own = ends[line] = find_window_ends(rows, &isEmpty);

    if (!isEmpty && own.left < SCREEN_WIDTH)
    {
        static u16 pixels[2][SCREEN_WIDTH];
        const u16 *next[2];
        bool32 unused;

        for (i = 0; i < 2; i++)
            next[i] = rows[i] != NULL ? pixels[i] : NULL;

        for (; known <= line + CORNER_SIZE && known < SCREEN_HEIGHT; known++)
        {
            for (i = 0; i < 2; i++)
                if (next[i] != NULL)
                    draw_text_bg(i + 2, known, 0, SCREEN_WIDTH, pixels[i]);
            ends[known] = find_window_ends(next, &unused);
        }

        for (near = line - CORNER_SIZE; near <= line + CORNER_SIZE; near++)
        {
            if (near < 0 || near >= SCREEN_HEIGHT || ends[near].left == SCREEN_WIDTH)
                continue;
            if (ends[near].left > own.left)
                own.left = ends[near].left;
            if (ends[near].right != 0 && ends[near].right < own.right)
                own.right = ends[near].right;
        }

        /* The last row of a window that slides away: only its corners, next to rows that are gone already */
        for (near = line - CORNER_SIZE; near <= line + CORNER_SIZE && own.left == 0 && own.right == SCREEN_WIDTH; near++)
        {
            struct WindowEnds gone;

            if (within_screen(near))
                continue;
            for (i = 0; i < 2; i++)
                if (next[i] != NULL)
                    draw_text_bg(i + 2, near, 0, SCREEN_WIDTH, pixels[i]);
            gone = find_window_ends(next, &unused);
            if (gone.left != SCREEN_WIDTH)
                own = gone;
        }
    }

    return own;
}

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

#define END_STEPS ((256 - END_LIGHT_LEAST + END_LIGHT_STEP - 1) / END_LIGHT_STEP)

/* The colours of the plain ends, from the room on */
static u16 sEndColours[SIDES][END_STEPS + 1];

static void find_end_colours(void)
{
    static u16 colours[SIDES];
    s32 side;
    s32 i;

    for (side = 0; side < SIDES; side++)
    {
        if (colours[side] == sEnds[side].colour)
            continue;
        colours[side] = sEnds[side].colour;
        for (i = 0; i <= END_STEPS; i++)
            sEndColours[side][i] = scale_light(colours[side], light_from(256, i));
    }
}

static bool32 is_described(enum Side side)
{
    return gViewShown.ends != NULL && gViewShown.ends->sides >> side & 1;
}

/* Beyond the room, in less and less light */
static void draw_end(s32 from, s32 to, s32 beyondY, enum Side sideY, u16 *pixels)
{
    u32 colour = 0; /* the last one, and what became of it */
    u32 light = 0;
    u32 darker = 0;
    s32 contentLeft = is_described(SIDE_LEFT) ? 0 : gViewShown.contentLeft;
    s32 contentRight = is_described(SIDE_RIGHT) ? (s32)gViewWidth : gViewShown.contentRight;
    s32 x;

    for (x = from; x < to; x++)
    {
        s32 left = contentLeft - x;
        s32 right = x - contentRight + 1;
        enum Side side = left > 0 ? SIDE_LEFT : SIDE_RIGHT;
        s32 beyond = left > right ? left : right;
        u32 mirrored;
        u32 plain;

        if (beyond <= 0 || (beyondY > 0 && sEnds[sideY].mirrored < sEnds[side].mirrored))
            side = sideY;
        if (beyond < beyondY)
            beyond = beyondY;
        if (beyond <= 0)
            continue;

        mirrored = sEnds[side].mirrored;
        plain = sEndColours[side][beyond < END_STEPS ? beyond : END_STEPS];
        if (mirrored == 0)
        {
            pixels[x] = plain;
            continue;
        }

        if (pixels[x] != colour || light_from(END_LIGHT, beyond) != light)
        {
            colour = pixels[x];
            light = light_from(END_LIGHT, beyond);
            darker = scale_light(colour, light);
        }
        pixels[x] = mirrored == 16 ? darker : blend(darker, plain, mirrored, 16 - mirrored);
    }
}

#define END_FADE 5 /* of 256 for each pixel */

static void fade_end(s32 from, s32 to, s32 beyondY, u16 *pixels)
{
    s32 x;

    for (x = from; x < to; x++)
    {
        s32 left = gViewShown.contentLeft - x;
        s32 right = x - gViewShown.contentRight + 1;
        s32 beyond = left > right ? left : right;
        s32 light;

        if (beyond < beyondY)
            beyond = beyondY;
        light = 256 - beyond * END_FADE;
        pixels[x] = light <= 0 ? RGB_BLACK : scale_light(pixels[x], light);
    }
}

/* In a room with RoomEnds: black where there is nothing. The sides that aren't described follow the rule. */
static void draw_described_ends(s32 beyondY, enum Side sideY, s32 left, s32 right, u16 *pixels)
{
    u32 fades = gViewShown.ends->fades;
    u32 i;

    if (beyondY > 0 && fades >> sideY & 1)
    {
        fade_end(0, gViewWidth, beyondY, pixels);
    }
    else if (beyondY > 0 && !is_described(sideY))
    {
        draw_end(0, gViewWidth, beyondY, sideY, pixels);
    }
    else
    {
        if (fades >> SIDE_LEFT & 1)
            fade_end(0, left, 0, pixels);
        else if (!is_described(SIDE_LEFT))
            draw_end(0, left, 0, SIDE_LEFT, pixels);
        if (fades >> SIDE_RIGHT & 1)
            fade_end(right, gViewWidth, 0, pixels);
        else if (!is_described(SIDE_RIGHT))
            draw_end(right, gViewWidth, 0, SIDE_RIGHT, pixels);
    }

    for (i = 0; i < sRowParts[MAIN_BG][0].count; i++)
        if (!sRowParts[MAIN_BG][0].parts[i].isShown)
            clear_pixels(pixels, sRowParts[MAIN_BG][0].parts[i].from, sRowParts[MAIN_BG][0].parts[i].to, RGB_BLACK);
}

static void draw_ends(s32 row, u16 *pixels)
{
    s32 above = gViewShown.contentTop - row;
    s32 below = row - gViewShown.contentBottom + 1;
    s32 beyondY = above > below ? above : below;
    enum Side sideY = above > 0 ? SIDE_TOP : SIDE_BOTTOM;
    s32 left = keep_within(gViewShown.contentLeft, gViewWidth + 1);
    s32 right = keep_within(gViewShown.contentRight, gViewWidth + 1);

    find_end_colours();
    if (sRowParts[MAIN_BG][0].count != 0)
    {
        draw_described_ends(beyondY, sideY, left, right < left ? left : right, pixels);
        return;
    }
    if (beyondY > 0 || right < left)
        left = right = gViewWidth;
    draw_end(0, left, beyondY, sideY, pixels);
    draw_end(right, gViewWidth, beyondY, sideY, pixels);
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

    if (dark != 0)
        end->colour = colour;
    if (dark * 20 > count * 13)
        end->isPlain = TRUE;
    else if (dark * 5 < count * (end->colour == RGB_BLACK ? 2 : 3))
        end->isPlain = FALSE;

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

/* Whether the room is in front of a sprite at the lower edge of the GBA's screen. Scripts change the room no further
 * than that when something comes out of a hole. */
static bool32 is_covered(s32 x, u32 priority)
{
    u16 pixel = CLEAR;
    u32 bg;

    x += gViewShown.left;
    for (bg = 0; bg < 4; bg++)
        if (sDispcnt >> (8 + bg) & 1 && is_map_layer(bg) && (IO(IO_BGCNT + bg * 2) & 3) < priority)
            draw_map_part(bg, gViewShown.top + SCREEN_HEIGHT - 1, x, 0, 1, &pixel);
    return pixel != CLEAR;
}

/* Collects the sprites for a picture. */
static void find_sprites(void)
{
    u32 first = 0;
    u32 count = 0;
    const struct ViewSprite *places = NULL;
    bool32 hasPlaces = gViewShown.showsMap || gViewShown.isWhole || gViewShown.wideLayers != 0;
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

        if (place != NULL && place->level == 0)
            continue;
        if ((attrs[0] & 0x300) == 0x200 || attrs[0] >> 14 == 3 || (attrs[0] >> 10 & 3) == 3)
            continue;
        obj->attrs = attrs;
        obj->hasPlace = place != NULL;
        obj->level = place != NULL ? place->level : VIEW_SPRITE_FULL;
        obj->x = place != NULL ? place->x : sign_extend(attrs[1], 9);
        obj->y = place != NULL ? place->y : 0;
        obj->boxHeight = sObjSizes[attrs[0] >> 14][attrs[1] >> 14][1] << ((attrs[0] & 0x300) == 0x300);
        obj->isCovered = place != NULL && place->isFixed && obj->y + obj->boxHeight > SCREEN_HEIGHT &&
                         is_covered(obj->x + sObjSizes[attrs[0] >> 14][attrs[1] >> 14][0] / 2, attrs[2] >> 10 & 3);
        sShownObjCount++;
    }
}

/* Whether the GBA's screen shows any of its pixels */
#define SEEN_FROM 4 /* pixels from the edge of the screen */

bool32 video_sprite_is_on_screen(const struct ViewSprite *sprite)
{
    u32 attr1 = sprite->attrs[1];
    u32 isDouble = (sprite->attrs[0] & 0x300) == 0x300;
    const u8 *size = sObjSizes[(sprite->attrs[0] >> 14) % 3][attr1 >> 14];
    s32 width = size[0] << isDouble;
    s32 height = size[1] << isDouble;
    s32 left = sprite->x < SEEN_FROM ? SEEN_FROM - sprite->x : 0;
    s32 top = sprite->y < SEEN_FROM ? SEEN_FROM - sprite->y : 0;
    s32 right = sprite->x + width > SCREEN_WIDTH - SEEN_FROM ? SCREEN_WIDTH - SEEN_FROM - sprite->x : width;
    s32 bottom = sprite->y + height > SCREEN_HEIGHT - SEEN_FROM ? SCREEN_HEIGHT - SEEN_FROM - sprite->y : height;
    s32 x;
    s32 y;

    if (left >= right || top >= bottom)
        return FALSE;
    if (sprite->attrs[0] & 0x2100 || (right - left == width && bottom - top == height)) /* turned, 256 colours or whole */
        return TRUE;

    for (y = top; y < bottom; y++)
    {
        s32 row = attr1 & 0x2000 ? height - 1 - y : y;
        u32 tile = (sprite->attrs[2] & 0x3FF) + (row >> 3) * (IO(IO_DISPCNT) & 0x40 ? width >> 3 : 32);

        for (x = left; x < right; x++)
        {
            s32 column = attr1 & 0x1000 ? width - 1 - x : x;

            if (TILE_ROW(gHwVram + OBJ_AREA + ((tile + (column >> 3)) & 0x3FF) * 32 + (row & 7) * 4) >> (column & 7) * 4 & 15)
                return TRUE;
        }
    }
    return FALSE;
}

static void draw_sprites(u32 row, u32 dispcnt)
{
    s32 line = row - gViewShown.top;
    bool32 isInside = line >= 0 && line < SCREEN_HEIGHT;
    u32 i;

    for (i = 0; i < sShownObjCount; i++)
    {
        const struct ShownObj *obj = &sShownObjs[i];

        if (obj->isCovered && line >= SCREEN_HEIGHT)
            continue;
        if (obj->hasPlace ? line >= obj->y && line < obj->y + obj->boxHeight
                          : isInside && ((line - obj->attrs[0]) & 0xFF) < obj->boxHeight)
            draw_obj(obj, row, dispcnt);
    }
}

static u16 sScene[SCREEN_HEIGHT * VIEW_WIDTH_MAX]; /* without its sprites and text */

/* Whether a row of a scene is the same with sprites and text as without */
static bool32 is_bare(u32 shown)
{
    u32 bg;

    for (bg = 0; bg < 4; bg++)
        if (shown >> bg & 1 && gViewShown.textLayers >> bg & 1 && sBgShows[bg])
            return FALSE;
    return !sHasObjs && !sHasEffectObjs;
}

/* A minigame, the credits, the logos and so on */
static bool32 is_scene(void)
{
    const struct View *view = &gViewShown;

    return !view->showsMap && !view->isWhole && view->backdrop == 0 &&
           (gViewWidth != SCREEN_WIDTH || gViewHeight != SCREEN_HEIGHT);
}

#define FLASH_BG     2
#define FLASH_COLOUR (14 * 16 + 14)

#define PATTERN_BG 2
#define LIGHT_TILE 511 /* is cut out with a window */

static bool32 sHasPattern;

/* An effect over a whole battle, such as sand: BG2 is the same tile everywhere. */
static bool32 has_pattern(void)
{
    const u16 *map = (const u16 *)(gHwVram + (IO(IO_BGCNT + PATTERN_BG * 2) >> 8 & 31) * 0x800);
    u32 i;

    if (!gViewShown.isBattle || gViewWidth == SCREEN_WIDTH || (map[0] & 0x3FF) == 0 || (map[0] & 0x3FF) == LIGHT_TILE)
        return FALSE;
    for (i = 1; i < 0x400 && map[i] == map[0]; i++)
        ;
    return i == 0x400;
}

static void clear_sprites(void)
{
    s32 i;

    sHasObjs = FALSE;
    sHasEffectObjs = FALSE;
    sObjPriorities = 0;
    for (i = sObjsFrom; i < sObjsTo && sHasFaintObjs; i++)
        sFaintLine[i].level = 0;
    sHasFaintObjs = FALSE;
    for (i = sObjsFrom; i < sObjsTo; i++)
    {
        sObjLine[i].colour = CLEAR;
        sObjLine[i].priority = 4;
        sObjLine[i].blends = 0;
        sObjLine[i].window = 0;
    }
    sObjsFrom = VIEW_WIDTH_MAX;
    sObjsTo = 0;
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

/* The part of a row that isn't covered by the plain end of a room */
static void find_seen(s32 row, s32 *from, s32 *to)
{
    const struct View *view = &gViewShown;
    u32 i;

    if (sRowParts[MAIN_BG][0].count != 0)
    {
        *from = gViewWidth;
        *to = 0;
        for (i = 0; i < sRowParts[MAIN_BG][0].count; i++)
        {
            if (!sRowParts[MAIN_BG][0].parts[i].isShown)
                continue;
            if (sRowParts[MAIN_BG][0].parts[i].from < *from)
                *from = sRowParts[MAIN_BG][0].parts[i].from;
            *to = sRowParts[MAIN_BG][0].parts[i].to;
        }
        if (*from > *to)
            *from = *to;
        return;
    }

    *from = sEnds[SIDE_LEFT].mirrored == 0 && view->contentLeft > 0 ? view->contentLeft : 0;
    *to = sEnds[SIDE_RIGHT].mirrored == 0 && view->contentRight < (s32)gViewWidth ? view->contentRight : gViewWidth;
    if ((row < view->contentTop && sEnds[SIDE_TOP].mirrored == 0) ||
        (row >= view->contentBottom && sEnds[SIDE_BOTTOM].mirrored == 0))
        *to = *from;
}

/* A circle over the whole view is put in front of the picture when that is complete. */
static bool32 has_circle(void)
{
    return gViewShown.hasCircle && gViewShown.showsMap && !gViewShown.isBattle && gViewWidth != SCREEN_WIDTH &&
           (IO(IO_DISPCNT) >> 13 & 3) == 3;
}

/* The layers that lie around the circle */
static u32 circle_cover(void)
{
    return IO(IO_DISPCNT) >> 8 & IO(IO_WINOUT) & ~IO(IO_WININ) & 0xF;
}

static bool32 has_rings(void)
{
    return gViewShown.showsMap && gViewShown.rings != NULL && IO(IO_BGCNT) == gViewShown.ringControl;
}

/* The place in the table, 0 at the middle, for a tile of the many between the middle and the edge of the view */
static u32 ring_place(u32 tile, u32 size, u32 places)
{
    return places - 1 - tile * places / ((size + 15) / 16);
}

static void draw_rings(u32 row, u16 *out)
{
    const struct View *view = &gViewShown;
    s32 middleX = gViewWidth / 2;
    s32 middleY = gViewHeight / 2;
    u32 fromY = (s32)row < middleY ? middleY - 1 - row : row - middleY;
    const u8 *rings = view->rings + ring_place(fromY / 8, gViewHeight, VIEW_RINGS_HEIGHT) * VIEW_RINGS_WIDTH;
    s32 x;

    for (x = 0; x < (s32)gViewWidth; x++)
    {
        u32 fromX = x < middleX ? middleX - 1 - x : x - middleX;

        out[x] = tile_pixel(view->ringControl, view->ringTile + rings[ring_place(fromX / 8, gViewWidth, VIEW_RINGS_WIDTH)],
                            7 - (fromX & 7), 7 - (fromY & 7));
    }
}

/* A fade to black only covers the palettes that the GBA's screen shows then: no part of the map outside may stay
 * brighter than a faded one can be. */
static void darken_outside(s32 line, u16 *pixels)
{
    u32 most = 31 - 31 * gViewShown.darkness / VIEW_DARK;
    bool32 isInside = line >= 0 && line < SCREEN_HEIGHT;
    s32 x;

    for (x = 0; x < (s32)gViewWidth; x++)
    {
        u32 red = pixels[x] & 31;
        u32 green = pixels[x] >> 5 & 31;
        u32 blue = pixels[x] >> 10 & 31;

        if ((isInside && x >= gViewShown.left && x < gViewShown.left + SCREEN_WIDTH) || sObjLine[x].colour != CLEAR ||
            sFaintLine[x].level != 0)
            continue;
        pixels[x] = (red < most ? red : most) | (green < most ? green : most) << 5 | (blue < most ? blue : most) << 10;
    }
}

/* What lies beyond the room fades to the same colour. */
static void flash_ends(s32 row, u16 *pixels)
{
    const struct View *view = &gViewShown;
    bool32 isInside = row >= view->contentTop && row < view->contentBottom;
    s32 x;

    for (x = 0; x < (s32)gViewWidth; x++)
        if (!isInside || x < view->contentLeft || x >= view->contentRight)
            pixels[x] = blend(pixels[x], view->flashColour, VIEW_LIGHT_FULL - view->flash, view->flash);
}

static void draw_row(u32 row, u16 *pixels)
{
    static const u8 bgsOfMode[8] = {0xF, 0x7, 0xC, 0x4, 0x4, 0x4, 0, 0};
    static u8 isClear[VIEW_WIDTH_MAX];
    const struct View *view = &gViewShown;
    s32 line = row - view->top;
    u32 dispcnt = sDispcnt = has_circle() ? IO(IO_DISPCNT) & 0x1FFF & ~(circle_cover() << 8) : IO(IO_DISPCNT);
    u32 mode = dispcnt & 7;
    u32 shown = dispcnt >> 8 & bgsOfMode[mode];
    u32 maps;
    u32 pane;
    bool32 isDirect = is_direct(dispcnt, shown, &maps, &pane);
    s32 from;
    s32 to;
    s32 x;
    u32 bg;
    u32 i;

    find_row_parts(row);
    if (row == 0)
    {
        find_sprites();
        sHasPattern = has_pattern();
    }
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
        sBgsFrom = view->left;
        sBgsTo = view->left + SCREEN_WIDTH;
        if (view->showsMap || view->isWhole || view->wideLayers != 0)
        {
            sBgsFrom = 0;
            sBgsTo = gViewWidth;
        }

        for (bg = 0; bg < 4; bg++)
        {
            bool32 isInside = within_screen(line);

            if (!(shown >> bg & 1))
                continue;

            sBgShows[bg] = TRUE;
            if (mode == 0 && is_map_layer(bg))
            {
                if (!isDirect)
                    draw_map_line(bg, row);
                continue;
            }

            if (bg == 0 && has_rings())
            {
                draw_rings(row, sBgLine[bg]);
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

                sBgShows[bg] = draw_affine_bg(bg, mode, inside, line - inside, -view->left, gViewWidth - view->left, sBgLine[bg]);
                continue;
            }

            if (view->wideLayers >> bg & 1 && (mode == 0 || (mode == 1 && bg < 2)))
            {
                draw_text_bg(bg, line, -view->left, gViewWidth - view->left, sBgLine[bg]);
                if (view->layers[bg].tiles != NULL)
                    draw_tiles(bg, line, sBgLine[bg]);
                continue;
            }

            if (bg == FLASH_BG && has_flash())
            {
                clear_pixels(sBgLine[bg], 0, gViewWidth, PLTT16(FLASH_COLOUR) & 0x7FFF);
                continue;
            }

            if (bg == PATTERN_BG && mode == 0 && sHasPattern)
            {
                sBgShows[bg] = draw_text_bg(bg, line, -view->left, gViewWidth - view->left, sBgLine[bg]);
                continue;
            }

            if (view->isWhole && !view->showsSky)
                isInside = within_screen(line + IO(IO_BGVOFS + bg * 4));
            clear_pixels(sBgLine[bg], 0, view->left, CLEAR);
            clear_pixels(sBgLine[bg], view->left + SCREEN_WIDTH, gViewWidth, CLEAR);
            if (!isInside)
            {
                clear_pixels(sBgLine[bg], view->left, view->left + SCREEN_WIDTH, CLEAR);
                sBgShows[bg] = FALSE;
            }
            else if (mode == 0 || (mode == 1 && bg < 2))
                sBgShows[bg] = draw_text_bg(bg, line, 0, SCREEN_WIDTH, sBgLine[bg] + view->left);
            else
                sBgShows[bg] = draw_affine_bg(bg, mode, line, 0, 0, SCREEN_WIDTH, sBgLine[bg] + view->left);
        }

        if (view->isBattle && mode == 0 && line >= 0 && line < SCREEN_HEIGHT && gViewWidth != SCREEN_WIDTH)
            take_bars(row, shown, line);

        clear_sprites();
        if (is_scene())
            compose(row, shown & ~view->textLayers, sScene + line * gViewWidth, isClear);
        if (dispcnt & 0x1000 && !(view->showsSky && sHidesIcons))
            draw_sprites(row, dispcnt);
        if (view->showsMap && !view->isOpen)
            for (x = sObjsFrom; x < sObjsTo; x++)
                if (x < from || x >= to)
                {
                    sObjLine[x].colour = CLEAR;
                    sFaintLine[x].level = 0;
                }

        if (isDirect && (sHasFaintObjs || (pane != 0 && sHasEffectObjs))) /* they may be seen through it */
        {
            isDirect = FALSE;
            for (bg = 0; bg < 4; bg++)
                if (maps >> bg & 1)
                    draw_map_line(bg, row);
        }
        if (isDirect)
        {
            s32 seenFrom;
            s32 seenTo;

            hide_text(row, dispcnt >> 13, shown & ~maps);
            find_seen(row, &seenFrom, &seenTo);
            compose_direct(row, shown, maps, pane, seenFrom, seenTo, pixels);
        }
        else if (is_scene() && is_bare(shown))
        {
            memcpy(pixels, sScene + line * gViewWidth, gViewWidth * sizeof(*pixels));
        }
        else
        {
            compose(row, shown, pixels, isClear);
        }
    }

    if (view->showsMap)
    {
        if (view->darkness != 0)
            darken_outside(line, pixels);
        draw_ends(row, pixels);
        if (view->flash != 0)
            flash_ends(row, pixels);
        from = 0;
        to = gViewWidth;
    }
    clear_pixels(pixels, 0, from, RGB_BLACK);
    clear_pixels(pixels, to, gViewWidth, RGB_BLACK);
    if (view->backdrop != 0 && !sHidesIcons)
        add_backdrop(row, from, to, isClear, pixels);
}

#define KEPT_LIGHT 128 /* of 256 */

void video_keep_room(void)
{
    u32 row;
    u32 i;

    sKeptWidth = gViewWidth;
    sKeptHeight = gViewHeight;
    sHidesIcons = TRUE;
    for (row = 0; row < gViewHeight; row++)
        draw_row(row, sKeptRoom + row * gViewWidth);
    sHidesIcons = FALSE;
    for (i = 0; i < gViewWidth * gViewHeight; i++)
        sKeptRoom[i] = scale_light(sKeptRoom[i], KEPT_LIGHT);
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

/* The softened scene, at half its size: colours as SPREAD gives them, but with 6 bits for each channel */
#define SOFT_HEIGHT (SCREEN_HEIGHT / 2)
#define SOFT_WIDTH  ((VIEW_WIDTH_MAX + 1) / 2)
#define SOFT_MASK   0x07E0FC3F
#define SOFT_ONES   0x00200401 /* 1 in each channel */

static u32 sSoft[SOFT_HEIGHT][SOFT_WIDTH];

static inline u32 weigh_5(u32 a, u32 b, u32 c, u32 d, u32 e)
{
    return (a + e + (b + d) * 4 + c * 6 + 8 * SOFT_ONES) >> 4 & SOFT_MASK;
}

static inline u32 weigh_3(u32 a, u32 b, u32 c)
{
    return (a + b * 2 + c + 2 * SOFT_ONES) >> 2 & SOFT_MASK;
}

static void soften_scene(s32 from, s32 width)
{
    static u32 other[SOFT_HEIGHT][SOFT_WIDTH];
    s32 count = (width + 1) / 2;
    s32 y;
    s32 x;

    for (y = 0; y < SOFT_HEIGHT; y++)
    {
        const u16 *upper = &sScene[y * 2 * gViewWidth + from];
        const u16 *lower = upper + gViewWidth;
        u32 line[SOFT_WIDTH + 4];
        u32 *soft = line + 2;

        for (x = 0; x < count; x++)
        {
            s32 next = x * 2 + 1 < width ? x * 2 + 1 : x * 2;

            soft[x] = (SPREAD(upper[x * 2]) + SPREAD(upper[next]) + SPREAD(lower[x * 2]) + SPREAD(lower[next]) + SOFT_ONES) >> 1 &
                      SOFT_MASK;
        }
        soft[-2] = soft[-1] = soft[0];
        soft[count] = soft[count + 1] = soft[count - 1];
        for (x = 0; x < count; x++)
            sSoft[y][x] = weigh_5(soft[x - 2], soft[x - 1], soft[x], soft[x + 1], soft[x + 2]);
        for (x = 0; x < count; x++)
            soft[x] = sSoft[y][x];
        soft[-1] = soft[0];
        soft[count] = soft[count - 1];
        for (x = 0; x < count; x++)
            sSoft[y][x] = weigh_3(soft[x - 1], soft[x], soft[x + 1]);
    }

    for (y = 0; y < SOFT_HEIGHT; y++)
    {
        const u32 *rows[5];
        s32 i;

        for (i = 0; i < 5; i++)
            rows[i] = sSoft[y + i < 2 ? 0 : y + i - 2 < SOFT_HEIGHT ? y + i - 2 : SOFT_HEIGHT - 1];
        for (x = 0; x < count; x++)
            other[y][x] = weigh_5(rows[0][x], rows[1][x], rows[2][x], rows[3][x], rows[4][x]);
    }
    for (y = 0; y < SOFT_HEIGHT; y++)
    {
        const u32 *above = other[y > 0 ? y - 1 : 0];
        const u32 *below = other[y < SOFT_HEIGHT - 1 ? y + 1 : y];

        for (x = 0; x < count; x++)
            sSoft[y][x] = weigh_3(above[x], other[y][x], below[x]);
    }
}

/* A row of the softened scene in its full size */
static void read_soft_row(s32 y, s32 width, u16 *out)
{
    s32 half = y / 2;
    s32 beside = half + (y & 1 ? 1 : -1);
    const u32 *near = sSoft[half];
    const u32 *far = beside >= 0 && beside < SOFT_HEIGHT ? sSoft[beside] : near;
    s32 count = (width + 1) / 2;
    u32 last = near[0] * 3 + far[0];
    u32 here = last;
    s32 x;

    for (x = 0; x < count; x++)
    {
        u32 next = x + 1 < count ? near[x + 1] * 3 + far[x + 1] : here;
        u32 left = (here * 3 + last + 16 * SOFT_ONES) >> 5 & 0x03E07C1F;
        u32 right = (here * 3 + next + 16 * SOFT_ONES) >> 5 & 0x03E07C1F;

        out[x * 2] = (left | left >> 16) & 0x7FFF;
        out[x * 2 + 1] = (right | right >> 16) & 0x7FFF;
        last = here;
        here = next;
    }
}

/* Around a scene its picture goes on mirrored and softened, except to the sides of a wide one. */
static void surround_scene(u16 *picture)
{
    const struct View *view = &gViewShown;
    s32 stride = gViewWidth;
    s32 from = view->contentLeft;
    s32 width = view->contentRight - from;
    u16 soft[VIEW_WIDTH_MAX + 1];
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

    soften_scene(from, width);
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

        if (!isInside || width < stride)
            read_soft_row(y < 0 ? -1 - y : y >= SCREEN_HEIGHT ? 2 * SCREEN_HEIGHT - 1 - y : y, width, soft);
        for (x = 0; x < from; x++)
            pixels[x] = soft[from - 1 - x];
        for (x = 0; x < width && !isInside; x++)
            pixels[from + x] = soft[x];
        for (x = from + width; x < stride; x++)
            pixels[x] = soft[from + 2 * width - 1 - x];
        draw_ends(row, pixels);
    }
}

static u32 square_root(u32 value)
{
    u32 root = 0;
    u32 bit;

    for (bit = 1 << 15; bit != 0; bit >>= 1)
        if ((root + bit) * (root + bit) <= value)
            root += bit;
    return root;
}

/* The distance from a place to the farthest corner */
static u32 distance_to_corner(s32 x, s32 y, s32 width, s32 height)
{
    if (x < width - x)
        x = width - x;
    if (y < height - y)
        y = height - y;
    return square_root(x * x + y * y);
}

static void draw_circle(u16 *picture)
{
    s32 x = gViewShown.left + gViewShown.circleX;
    s32 y = gViewShown.top + gViewShown.circleY;
    s32 radius = gViewShown.circleRadius * distance_to_corner(x, y, gViewWidth, gViewHeight) /
                 distance_to_corner(gViewShown.circleX, gViewShown.circleY, SCREEN_WIDTH, SCREEN_HEIGHT);
    u16 colour = CLEAR;
    s32 row;
    u32 bg;

    for (bg = 0; bg < 4; bg++)
        if (circle_cover() >> bg & 1 && colour == CLEAR)
            draw_text_bg(bg, 0, 0, 1, &colour);
    if (colour == CLEAR)
        colour = PLTT16(0) & 0x7FFF;

    for (row = 0; row < (s32)gViewHeight; row++)
    {
        s32 dy = row - y;
        s32 half = dy * dy < radius * radius ? square_root(radius * radius - dy * dy) : 0;

        clear_pixels(picture + row * gViewWidth, 0, keep_within(x - half, gViewWidth + 1), colour);
        clear_pixels(picture + row * gViewWidth, keep_within(x + half, gViewWidth + 1), gViewWidth, colour);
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
    if (has_circle())
        draw_circle(picture);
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
