#include "global.h"
#include "platform/hardware.h"
#include "field/map_data.h"
#include "platform/system.h"
#include "platform/video.h"
#include "platform/view.h"
#include "struct/battle_params.h"
#include "struct/field_map.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/room.h"
#include "struct/screen_timer.h"
#include "struct/sprite.h"
#include "struct/sys.h"

#define SPEED_OF_MAP     4  /* FieldMap.scaleX: moves with the main layer */
#define BACK_FRAMES_MAX  60 /* a room that comes back without a fade has the view to itself then */
#define SMOOTH_MARGIN    32 /* sprites are placed before the camera has moved */
#define SCROLL_ROOM      282 /* pictures side by side, of which the camera shows one */
#define ROPES_ROOM       160
#define AIRPORT_ROOM     456
#define THRONE_ROOM      98  /* layouts with black bars above and below what the camera shows */
#define THRONE_ROOM_PAST 100

enum EntryPlace
{
    ENTRY_ON_SCREEN,
    ENTRY_PLACED,
    ENTRY_TOP_RIGHT,
    ENTRY_BOTTOM
};

struct EntryInfo
{
    u8 place;
    s16 x;
    s16 y;
    u16 attr2; /* once it is shown */
    u8 level;  /* see ViewSprite */
};

struct SpriteList
{
    struct EntryInfo entries[128];
    u32 first;
    u32 count;
    struct ViewSprite sprites[VIEW_SPRITES_MAX];
};

u32 gViewWidth = SCREEN_WIDTH;
u32 gViewHeight = SCREEN_HEIGHT;
u32 gViewSafeArea;
struct View gView;
struct View gViewShown;

#define BATTLE_LAYER_WIDTH  512
#define BATTLE_LAYER_HEIGHT 256
#define BATTLE_LAYER_METATILES 0x200

static bool8 sMapShown; /* since the last VBlank */
static bool8 sRoomIsKept;
static bool8 sMenuIsOpen;
static bool8 sMenuWasShown;
static bool8 sRoomLeaves;
static u8 sBackFrames;
static struct SpriteList sSprites[2]; /* for the two OAM buffers */
static struct SpriteList sSpritesShown;

struct Moment
{
    struct View view;
    struct SpriteList sprites;
    u32 width;
    u32 height;
};

static struct Moment sLast; /* the frame before the one that is shown */
static struct Moment sKept; /* the one that is shown, while there is a picture in between */

static void show_screen_only(struct View *view)
{
    view->showsMap = FALSE;
    view->isBattle = FALSE;
    view->isHeld = FALSE;
    view->isWhole = FALSE;
    view->showsSky = FALSE;
    view->textLayers = 0;
    view->wideLayers = 0;
    view->lightRadius = 0;
    view->left = ((s32)gViewWidth - SCREEN_WIDTH) / 2;
    view->top = ((s32)gViewHeight - SCREEN_HEIGHT) / 2;
    view->contentLeft = view->left;
    view->contentTop = view->top;
    view->contentRight = view->left + SCREEN_WIDTH;
    view->contentBottom = view->top + SCREEN_HEIGHT;
}

void view_set_size(u32 width, u32 height)
{
    if ((width == gViewWidth && height == gViewHeight) || gView.isHeld || gViewShown.isHeld)
        return;

    gViewWidth = width;
    gViewHeight = height;
    if (gView.showsMap) /* fits again in the next frame */
        return;
    show_screen_only(&gView);
    show_screen_only(&gViewShown);
}

/* FALSE: at the original's size, where the picture is drawn as it always was */
static bool32 begin_picture(u32 picture)
{
    sMapShown = TRUE;
    gView.picture = picture;
    if (gViewWidth != SCREEN_WIDTH || gViewHeight != SCREEN_HEIGHT)
        return TRUE;
    show_screen_only(&gView);
    return FALSE;
}

static s32 lower(s32 a, s32 b)
{
    return a < b ? a : b;
}

static s32 clamp(s32 value, s32 highest)
{
    if (value > highest)
        value = highest;
    return value < 0 ? 0 : value;
}

s32 view_safe_x(void)
{
    return lower(gViewWidth * gViewSafeArea / 100, (gViewWidth - SCREEN_WIDTH) / 2);
}

s32 view_safe_y(void)
{
    return lower(gViewHeight * gViewSafeArea / 100, (gViewHeight - SCREEN_HEIGHT) / 2);
}

/* Where the view begins on the map: around the camera, but not past the edges by more than the TV hides; a small map
 * is in the middle. */
static s32 view_start(s32 camera, s32 mapSize, s32 screenSize, s32 viewSize, s32 safe)
{
    if (mapSize + 2 * safe < viewSize)
        return -(viewSize - mapSize) / 2;
    return clamp(camera - (viewSize - screenSize) / 2 + safe, mapSize + 2 * safe - viewSize) - safe;
}

/* A layer that follows the camera at its own speed: as the game would show it for a camera in the middle of
 * the view. Returns its origin; from, to: the part that the game can show, beyond which there may be nothing. */
static s32 place_layer(s32 start, s32 base, s32 speed, s32 mapSize, s32 screenSize, s32 viewSize,
                       struct ViewRange *range)
{
    s32 margin = (viewSize - screenSize) / 2;
    s32 scroll = base + ((start + margin) * speed >> 2);
    s32 end = mapSize - screenSize;

    end = base + ((end < 0 ? 0 : end) * speed >> 2);
    if (range->wraps && (base < 0 || end > range->size - screenSize))
        return scroll - margin;

    range->wraps = FALSE;
    range->from = clamp(base, range->size - screenSize);
    range->to = clamp(end, range->size - screenSize) + screenSize;
    range->mirrors = TRUE;
    scroll = clamp(scroll, range->size - screenSize) - margin;
    if (range->to - range->from >= viewSize)
        scroll = range->from + clamp(scroll - range->from, range->to - range->from - viewSize);
    return scroll;
}

/* Where a room ends within the view, its layers go on mirrored. */
static void mirror_ends(struct ViewRange *range, s32 mapSize, bool32 isSeen)
{
    if (!isSeen || range->wraps || range->mirrors)
        return;

    range->mirrors = TRUE;
    range->to = lower(range->size, mapSize);
}

/* Beyond the edges of a room that fills the view, which only show with a safe area, it is black. */
static const struct RoomEnds *find_ends(const struct FieldMap *map, const struct RoomEnds *before)
{
    static struct RoomEnds ends[2]; /* one for the view that is shown */
    const struct RoomEnds *found = room_ends_find(map->selector & 0x7FFF);
    struct RoomEnds *own = before == &ends[0] ? &ends[1] : &ends[0];
    u32 sides = 0;

    if (view_safe_x() != 0 && map->pixelW[MAP_MAIN] >= (s32)gViewWidth)
        sides |= 1 << SIDE_LEFT | 1 << SIDE_RIGHT;
    if (view_safe_y() != 0 && map->pixelH[MAP_MAIN] >= (s32)gViewHeight)
        sides |= 1 << SIDE_TOP | 1 << SIDE_BOTTOM;
    if (sides == 0 || (found != NULL && (found->sides & sides) == sides))
        return found;

    if (found != NULL)
        *own = *found;
    else
        memset(own, 0, sizeof(*own));
    own->sides |= sides;
    return own;
}

/* The Koopa Cruiser, a layer of its own, stops as soon as it is off the GBA's screen. In a larger view it flies farther,
 * and its layer doesn't repeat. */
#define CRUISER_ROOM  0x14D
#define CRUISER_WAY   256 /* on the GBA's screen */
#define CRUISER_RIGHT 253 /* its right end on the screen before it starts */
#define CRUISER_BELOW 105 /* the riders are above this, the Toads on the ground below */

static void fly_on(struct View *view, const struct FieldMap *map)
{
    struct ViewRange *range = &view->layers[1 + MAP_BG1].x;
    s32 way = map->screenX[MAP_BG1] - map->screenX[MAP_MAIN];

    view->cruiserWay = 0;
    if ((map->selector & 0x7FFF) != CRUISER_ROOM || way <= 0 || way > CRUISER_WAY)
        return;

    range->wraps = range->mirrors = FALSE;
    view->cruiserWay = way;
    view->layers[1 + MAP_BG1].originX += way * (view->left + 16) / CRUISER_WAY;
}

static void move_riders(void)
{
    s32 end = CRUISER_RIGHT - gViewShown.cruiserWay;
    u32 i;

    if (gViewShown.cruiserWay == 0)
        return;
    for (i = 0; i < sSpritesShown.count; i++)
    {
        struct ViewSprite *sprite = &sSpritesShown.sprites[i];

        if (sprite->x < end && sprite->y < CRUISER_BELOW)
            sprite->x -= gViewShown.cruiserWay * (gViewShown.left + 16) / CRUISER_WAY;
    }
}

extern void *gRoom;

#define MIDDLE_STEPS    32
#define TEXT_PALETTE    15
#define DARK_PALETTES   12 /* of those below it */

static bool32 is_black(u32 from, u32 to)
{
    const u16 *colours = (const u16 *)gHwPltt;

    for (; from < to; from++)
        if (from % 16 != 0 && colours[from] != RGB_BLACK)
            return FALSE;
    return TRUE;
}

/* Text on a room whose colours aren't on the screen yet */
static bool32 is_caption(void)
{
    return (gSys.bgPalDirty & BG_PALETTES_BUT_TEXT) == 0 && is_black(0, TEXT_PALETTE * 16) &&
           !is_black(TEXT_PALETTE * 16, 16 * 16);
}

/* How far the room is faded to black around sprites that stay, or to another colour */
static void find_fade(struct View *view, const struct Room *room)
{
    const struct PaletteFader *fader = room->fader;
    static u32 colour; /* the fader forgets it at the end */
    u32 count = 0;
    u32 frames;
    u32 level;
    u32 i;

    view->darkness = is_caption() ? VIEW_DARK : 0;
    view->flash = 0;
    if (fader == NULL || view->darkness != 0)
        return;

    if (fader->fadeFrames != 0)
        colour = fader->fadeColour;
    for (i = 0; i < TEXT_PALETTE; i++)
        count += fader->fadeBgMask >> i & 1;
    frames = fader->fadeFrames != 0 ? fader->fadeFrames : fader->savedFrames;
    if (frames != 0)
        level = fader->fadeLevel * VIEW_DARK / frames;
    else
        level = fader->fadeLevel != 0 ? VIEW_DARK : 0;

    if (colour != RGB_BLACK && count == TEXT_PALETTE)
    {
        view->flash = level * VIEW_LIGHT_FULL / VIEW_DARK;
        view->flashColour = colour;
    }
    else if (colour == RGB_BLACK && count >= DARK_PALETTES &&
             (fader->fadeObjMask & BG_PALETTES_BUT_TEXT) != BG_PALETTES_BUT_TEXT)
    {
        view->darkness = level;
    }
}

#define CRANE_ROOM      488
#define CRANE_HALL      491
#define CRANE_HALL_ROPE 0x25F /* the metatile with the rope */
#define CRANE_HALL_TOP  160   /* of the rope in the crane's layer; above it is part of the next one */

/* The crane is a layer of its own, which doesn't repeat, and whose rope goes on upwards. */
static bool32 show_crane(const struct FieldMap *map, u32 i, struct ViewLayer *layer)
{
    static u16 withoutRope[LAYER_METATILES];
    u32 room = map->selector & 0x7FFF;
    u32 k;

    if (room != CRANE_ROOM && (room != CRANE_HALL || map->baseY[MAP_BG1] == 0))
        return FALSE;
    if (i == MAP_BG1)
    {
        layer->x.wraps = layer->y.wraps = FALSE;
        layer->y.mirrors = TRUE;
        layer->y.from = room == CRANE_HALL ? CRANE_HALL_TOP : 0;
        layer->y.to = 2 * layer->y.size; /* not mirrored there */
        return TRUE;
    }
    if (i == MAP_BG2 && room == CRANE_HALL)
    {
        for (k = 0; k < LAYER_METATILES; k++)
            withoutRope[k] = layer->metatileNumbers[k] == CRANE_HALL_ROPE ? 0 : layer->metatileNumbers[k];
        layer->metatileNumbers = withoutRope;
    }
    return FALSE;
}

static s32 ease(s32 step)
{
    return step * step * (3 * MIDDLE_STEPS - 2 * step) / (MIDDLE_STEPS * MIDDLE_STEPS);
}

/* How far the view has moved from its place in the room until the GBA's screen is in its middle, up to MIDDLE_STEPS:
 * for the games against the clock, and while the room is dark around sprites that talk. */
static s32 find_middle(const struct FieldMap *map, u32 darkness)
{
    static s32 steps;
    static u32 selector;
    const struct Room *room = gRoom;
    bool32 hasText = is_caption() || (room->fader != NULL && !(room->fader->fadeBgMask >> TEXT_PALETTE & 1));
    s32 dark = hasText ? ((s32)darkness * 2 - VIEW_DARK) * MIDDLE_STEPS / VIEW_DARK : 0;

    if (selector != map->selector)
        steps = 0;
    selector = map->selector;
    if (gScreenTimer != NULL && gScreenTimer->shown && !room->cameraFollows)
        steps = lower(steps + 1, MIDDLE_STEPS);
    else if (steps > 0)
        steps--;
    return ease(dark > steps ? dark : steps);
}

void view_show_map(const struct FieldMap *map)
{
    struct View *view = &gView;
    s32 safeX = view_safe_x();
    s32 safeY = view_safe_y();
    s32 startX = view_start(map->screenX[MAP_MAIN], map->pixelW[MAP_MAIN], SCREEN_WIDTH, gViewWidth, safeX);
    s32 startY = view_start(map->screenY[MAP_MAIN], map->pixelH[MAP_MAIN], SCREEN_HEIGHT, gViewHeight, safeY);
    bool32 isSeenX;
    bool32 isSeenY;
    s32 middle;
    u32 i;

    if (map->phase != MAP_PHASE_READY || !begin_picture(PICTURE_ROOM))
        return;

    find_fade(view, gRoom);
    middle = find_middle(map, view->darkness);
    startX += (map->screenX[MAP_MAIN] - ((s32)gViewWidth - SCREEN_WIDTH) / 2 - startX) * middle / MIDDLE_STEPS;
    startY += (map->screenY[MAP_MAIN] - ((s32)gViewHeight - SCREEN_HEIGHT) / 2 - startY) * middle / MIDDLE_STEPS;
    isSeenX = map->pixelW[MAP_MAIN] - 2 * safeX < (s32)gViewWidth ||
              (middle != 0 && (startX < -safeX || startX + (s32)gViewWidth > map->pixelW[MAP_MAIN] + safeX));
    isSeenY = map->pixelH[MAP_MAIN] - 2 * safeY < (s32)gViewHeight ||
              (middle != 0 && (startY < -safeY || startY + (s32)gViewHeight > map->pixelH[MAP_MAIN] + safeY));

    view->ends = find_ends(map, view->ends);
    view->hasBars = LAYER_LAYOUT(map, MAP_MAIN) == THRONE_ROOM || LAYER_LAYOUT(map, MAP_MAIN) == THRONE_ROOM_PAST;
    if (view->hasBars)
        startY = map->screenY[MAP_MAIN] - ((s32)gViewHeight - SCREEN_HEIGHT) / 2;

    if ((map->selector & 0x7FFF) == SCROLL_ROOM)
    {
        startX = map->screenX[MAP_MAIN] - ((s32)gViewWidth - SCREEN_WIDTH) / 2;
        startY = map->screenY[MAP_MAIN] - ((s32)gViewHeight - SCREEN_HEIGHT) / 2;
    }

    view->isOpen = (map->selector & 0x7FFF) == AIRPORT_ROOM;
    view->hasRopes = (map->selector & 0x7FFF) == ROPES_ROOM;
    view->showsMap = TRUE;
    view->isWhole = FALSE;
    view->showsSky = FALSE;
    view->wideLayers = 0;
    view->isBattle = FALSE;
    view->isHeld = FALSE;
    view->lightRadius = 0;
    view->left = map->screenX[MAP_MAIN] - startX;
    view->top = map->screenY[MAP_MAIN] - startY;
    view->metatiles = (const u16(*)[4])map->metatiles;
    view->contentLeft = startX < 0 ? -startX : 0;
    view->contentTop = startY < 0 ? -startY : 0;
    view->contentRight = lower(map->pixelW[MAP_MAIN] - startX, gViewWidth);
    view->contentBottom = lower(map->pixelH[MAP_MAIN] - startY, gViewHeight);
    if (view->darkness == VIEW_DARK)
    {
        view->contentLeft = view->contentTop = 0;
        view->contentRight = gViewWidth;
        view->contentBottom = gViewHeight;
    }
    view->layers[0].isMap = FALSE;

    for (i = MAP_BG1; i <= MAP_MAIN; i++)
    {
        struct ViewLayer *layer = &view->layers[1 + i];

        layer->isMap = TRUE;
        layer->screenBase = i * 2;
        layer->metatileNumbers = LAYER_LAYOUT(map, i) != NO_LAYOUT ? map->tilemap + i * LAYER_METATILES : NULL;
        layer->stride = map->stride[i];
        layer->x.size = layer->x.to = map->pixelW[i];
        layer->y.size = layer->y.to = map->pixelH[i];
        layer->x.from = layer->y.from = 0;
        layer->x.mirrors = layer->y.mirrors = FALSE;
        layer->scrollX = map->screenX[i];
        layer->scrollY = map->screenY[i];
        layer->originX = map->screenX[i] - view->left;
        layer->originY = map->screenY[i] - view->top;
        layer->x.wraps = layer->y.wraps = (map->layerFlags[i] & MAP_LAYER_WRAPS) != 0;
        layer->isMask = FALSE;
        if (show_crane(map, i, layer))
            continue;
        if (i == MAP_MAIN || map->layerFlags[i] & MAP_LAYER_DRIFTS)
        {
            mirror_ends(&layer->x, map->pixelW[MAP_MAIN], isSeenX);
            mirror_ends(&layer->y, map->pixelH[MAP_MAIN], isSeenY);
            continue;
        }

        layer->isMask = ((map->scaleX[i] == 0 && map->scaleY[i] == 0) ||
                         (layer->x.size == SCREEN_WIDTH && layer->y.size == SCREEN_HEIGHT &&
                          (view->ends == NULL || map->pixelW[MAP_MAIN] != SCREEN_WIDTH ||
                           map->pixelH[MAP_MAIN] != SCREEN_HEIGHT))) &&
                        (BG_CNT_BUF(1 + i) & 3) < (BG_CNT_BUF(1 + MAP_MAIN) & 3);
        if (layer->isMask)
        {
            layer->x.from = map->screenX[i];
            layer->x.to = layer->x.from + SCREEN_WIDTH;
            layer->y.from = map->screenY[i];
            layer->y.to = layer->y.from + SCREEN_HEIGHT;
            continue;
        }

        if (map->scaleX[i] != SPEED_OF_MAP || layer->x.size < map->pixelW[MAP_MAIN])
            layer->originX = place_layer(startX, (s16)map->baseX[i], map->scaleX[i], map->pixelW[MAP_MAIN],
                                         SCREEN_WIDTH, gViewWidth, &layer->x);
        if (map->scaleY[i] != SPEED_OF_MAP || layer->y.size < map->pixelH[MAP_MAIN])
            layer->originY = place_layer(startY, (s16)map->baseY[i], map->scaleY[i], map->pixelH[MAP_MAIN],
                                         SCREEN_HEIGHT, gViewHeight, &layer->y);
        mirror_ends(&layer->x, map->pixelW[MAP_MAIN], isSeenX);
        mirror_ends(&layer->y, map->pixelH[MAP_MAIN], isSeenY);
        /* The pieces were chosen to fit all of the map. */
        if (view->ends != NULL && view->ends->pieceCount != 0 && layer->y.mirrors)
            layer->y.to = layer->y.size;
    }
    fly_on(view, map);
}

#define ROPE_SHAPE 2 /* 8x16 */

/* The places up to OAM_ENTRIES belong to what is in the OAM. */
static void add_sprite(const struct ViewSprite *sprite)
{
    static const struct ViewSprite hidden = {{0x200}};

    while (sSpritesShown.first + sSpritesShown.count < ARRAY_COUNT(sSpritesShown.entries))
        sSpritesShown.sprites[sSpritesShown.count++] = hidden;
    if (sSpritesShown.count < VIEW_SPRITES_MAX)
        sSpritesShown.sprites[sSpritesShown.count++] = *sprite;
}

/* A rope is a pile of the same sprite, which ends above the GBA's screen. */
static void lengthen_ropes(void)
{
    u32 count = sSpritesShown.count;
    u32 i;

    if (!gViewShown.hasRopes || !gViewShown.showsMap || gViewShown.isBattle)
        return;
    for (i = 1; i < count; i++)
    {
        const struct ViewSprite *below = &sSpritesShown.sprites[i - 1];
        struct ViewSprite piece = sSpritesShown.sprites[i];

        if (piece.attrs[0] >> 14 != ROPE_SHAPE || piece.attrs[1] >> 14 != 0 || piece.owner != below->owner ||
            piece.attrs[2] != below->attrs[2] || piece.y != below->y - 16 || piece.y > 0)
            continue;
        if (i + 1 < count && sSpritesShown.sprites[i + 1].owner == piece.owner)
            continue;
        while (piece.y > -gViewShown.top)
        {
            piece.y -= 16;
            add_sprite(&piece);
        }
    }
}

#define BATTLE_ROWS       (BATTLE_LAYER_HEIGHT / 16)
#define BATTLE_ROWS_ADDED 8
#define BATTLE_ROW_SIZE   (BATTLE_LAYER_WIDTH / 16)

/* The backgrounds that end below the floor, in black: in a larger view the floor goes on. */
static const struct
{
    u8 selector;
    u8 from;
    u8 end;
} sBattleFloors[] = {
    {14, 10, 13}, /* the cellar of the brewery */
    {26, 12, 14}, /* the hall of the queen */
};

static u16 sBattleRows[2][(BATTLE_ROWS + BATTLE_ROWS_ADDED) * BATTLE_ROW_SIZE];

static bool32 add_battle_floor(const struct BattleMap *map)
{
    u32 k;
    u32 i;

    for (k = 0; k < ARRAY_COUNT(sBattleFloors) && sBattleFloors[k].selector != map->selector; k++)
        ;
    if (k == ARRAY_COUNT(sBattleFloors) || gViewHeight == SCREEN_HEIGHT)
        return FALSE;

    for (i = 0; i < BATTLE_ROWS + BATTLE_ROWS_ADDED; i++)
    {
        u32 end = sBattleFloors[k].end;
        u32 row = i < end ? i : sBattleFloors[k].from + (i - end) % (end - sBattleFloors[k].from);

        memcpy(&sBattleRows[0][i * BATTLE_ROW_SIZE], &map->tilemap[row * BATTLE_ROW_SIZE], BATTLE_ROW_SIZE * 2);
        row = i < BATTLE_ROWS ? i : BATTLE_ROWS - 1;
        memcpy(&sBattleRows[1][i * BATTLE_ROW_SIZE], &map->tilemap[BATTLE_LAYER_METATILES + row * BATTLE_ROW_SIZE],
               BATTLE_ROW_SIZE * 2);
    }
    return TRUE;
}

/* The background of a battle is painted for a camera that moves: it is larger than the view, mostly above the
 * screen, and repeats. */
void view_show_battle(const struct BattleMap *map)
{
    struct View *view = &gView;
    s32 marginY = gViewHeight - SCREEN_HEIGHT;
    s32 start = map->groundY - marginY / 2;
    bool32 hasFloor = add_battle_floor(map);
    s32 height = BATTLE_LAYER_HEIGHT + (hasFloor ? BATTLE_ROWS_ADDED * 16 : 0);
    bool32 mirrors = start < 0 || start > height - (s32)gViewHeight;
    u32 i;

    if (!begin_picture(PICTURE_BATTLE))
        return;

    view->showsMap = TRUE;
    view->isWhole = FALSE;
    view->showsSky = FALSE;
    view->darkness = 0;
    view->flash = 0;
    view->wideLayers = 0;
    view->isBattle = TRUE;
    view->isHeld = FALSE;
    view->left = ((s32)gViewWidth - SCREEN_WIDTH) / 2;
    view->top = marginY / 2;
    view->ends = NULL;
    view->metatiles = (const u16(*)[4])map->metatiles;
    view->contentLeft = 0;
    view->contentTop = 0;
    view->contentRight = gViewWidth;
    view->contentBottom = gViewHeight;

    for (i = 0; i < VIEW_LAYERS; i++)
    {
        struct ViewLayer *layer = &view->layers[i];

        layer->isMap = i < 2;
        if (!layer->isMap)
            continue;

        layer->screenBase = 26 + i * 2;
        layer->metatileNumbers = hasFloor ? sBattleRows[i] : map->tilemap + i * BATTLE_LAYER_METATILES;
        layer->stride = BATTLE_LAYER_WIDTH / 16;
        layer->x.size = BATTLE_LAYER_WIDTH;
        layer->y.size = height;
        layer->x.wraps = TRUE;
        layer->x.mirrors = FALSE;
        layer->y.wraps = !mirrors;
        layer->y.mirrors = mirrors;
        layer->y.from = 0;
        layer->y.to = height;
        layer->isMask = FALSE;
        layer->scrollX = i == 0 ? map->backX : map->groundX;
        layer->scrollY = i == 0 ? map->backY : map->groundY;
        layer->originX = layer->scrollX - view->left;
        layer->originY = layer->scrollY - view->top;
    }
}

static void show_whole(struct View *view)
{
    show_screen_only(view);
    view->isWhole = TRUE;
    view->contentLeft = 0;
    view->contentTop = 0;
    view->contentRight = gViewWidth;
    view->contentBottom = gViewHeight;
}

void view_show_logos(void)
{
    if (!begin_picture(PICTURE_OTHER))
        return;

    show_whole(&gView);
}

void view_show_title(void)
{
    view_show_logos();
    gView.picture = PICTURE_TITLE;
    gView.showsSky = gView.isWhole;
}

void view_show_scene(u32 textLayers, u32 wideLayers)
{
    u32 i;

    if (!begin_picture(PICTURE_OTHER))
        return;

    show_screen_only(&gView);
    gView.textLayers = textLayers;
    gView.wideLayers = wideLayers;
    for (i = 0; i < VIEW_LAYERS; i++)
        gView.layers[i].tiles = NULL;
    if (wideLayers != 0)
    {
        gView.contentLeft = 0;
        gView.contentRight = gViewWidth;
    }
}

void view_set_tiles(u32 bg, const u16 *tiles, u32 width, u32 height, s32 x, s32 y, bool32 wraps)
{
    struct ViewLayer *layer = &gView.layers[bg];

    layer->tiles = tiles;
    layer->stride = width;
    layer->x.size = width * 8;
    layer->y.size = height * 8;
    layer->x.wraps = wraps;
    layer->x.mirrors = !wraps;
    layer->x.from = 0;
    layer->x.to = layer->x.size;
    layer->y.wraps = TRUE;
    layer->originX = x;
    layer->originY = y;
}

void view_set_light(s32 x, s32 y, s32 radius)
{
    gView.lightX = x;
    gView.lightY = y;
    gView.lightRadius = radius;
}

void view_set_circle(s32 x, s32 y, s32 radius)
{
    gView.hasCircle = TRUE;
    gView.circleX = x;
    gView.circleY = y;
    gView.circleRadius = radius;
}

void view_end_circle(void)
{
    gView.hasCircle = FALSE;
}

void view_set_rings(const u8 *rings, u32 firstTile)
{
    gView.rings = rings;
    gView.ringTile = firstTile;
    gView.ringControl = REG_BUF_BG0CNT;
}

/* As large as any view, whatever the size is now */
static void keep_sky(void)
{
    static struct View shown;
    u32 width = gViewWidth;
    u32 height = gViewHeight;

    shown = gViewShown;
    gViewWidth = VIEW_WIDTH_MAX;
    gViewHeight = VIEW_HEIGHT_MAX;
    show_whole(&gViewShown);
    gViewShown.showsSky = TRUE;
    video_keep_room();
    gViewShown = shown;
    gViewWidth = width;
    gViewHeight = height;
}

void view_keep_room(void)
{
    if ((gViewShown.picture != PICTURE_ROOM && gViewShown.picture != PICTURE_TITLE) || sMenuIsOpen)
        return;
    sRoomIsKept = TRUE;
    if (gViewShown.picture == PICTURE_TITLE)
        keep_sky();
    else
        video_keep_room();
}

void view_open_menu(void)
{
    if (!sRoomIsKept || sMenuIsOpen)
        return;
    sMenuIsOpen = TRUE;
    sMenuWasShown = FALSE;
    sRoomLeaves = FALSE;
    sBackFrames = 0;
}

void view_leave_room(void)
{
    sRoomLeaves = TRUE;
}

void view_forget_room(void)
{
    sRoomIsKept = FALSE;
    sMenuIsOpen = FALSE;
    gView.backdrop = 0;
}

void view_fade(u32 level, u32 frames)
{
    gView.light = VIEW_LIGHT_FULL - level * VIEW_LIGHT_FULL / frames;
}

void view_blank_room(bool32 isBlank)
{
    gView.isBlank = isBlank;
}

static void step_backdrop(void)
{
    if (!sMenuIsOpen)
        return;

    if (gView.picture == PICTURE_OTHER)
        sMenuWasShown = TRUE;
    else if (gView.picture == PICTURE_BATTLE || (sMenuWasShown && gView.light == VIEW_LIGHT_FULL))
        view_forget_room();
    else if (sMenuWasShown && ++sBackFrames == BACK_FRAMES_MAX)
        sRoomLeaves = TRUE;

    if (sRoomLeaves && gView.backdrop > 0)
        gView.backdrop--;
    else if (sRoomLeaves)
        view_forget_room();
    else if (sMenuIsOpen && gView.backdrop < VIEW_LIGHT_FULL)
        gView.backdrop += 2;
}

void view_hold(void)
{
    if (!gView.showsMap)
        return;
    sMapShown = TRUE;
    gView.isHeld = TRUE;
    gView.faceCount = 0;
}

void view_draw_face(const s32 (*points)[2], const u8 *corners, u32 count, u32 colour)
{
    struct ViewFace *face;
    bool32 isWide = gViewWidth * SCREEN_HEIGHT > gViewHeight * SCREEN_WIDTH;
    s32 size = isWide ? gViewWidth : gViewHeight;
    s32 screenSize = isWide ? SCREEN_WIDTH : SCREEN_HEIGHT;
    u32 i;

    if (!gView.isHeld || gView.faceCount == VIEW_FACES_MAX)
        return;

    face = &gView.faces[gView.faceCount++];
    face->colour = colour;
    face->count = count;
    for (i = 0; i < count; i++)
    {
        face->corners[i][0] = points[corners[i]][0] * size / screenSize + (s32)gViewWidth * VIEW_FACE_UNIT / 2;
        face->corners[i][1] = points[corners[i]][1] * size / screenSize + (s32)gViewHeight * VIEW_FACE_UNIT / 2;
    }
}

bool32 view_contains(s32 x, s32 y, s32 width, s32 height)
{
    s32 left = 0;
    s32 top = 0;
    s32 right = SCREEN_WIDTH;
    s32 bottom = SCREEN_HEIGHT;

    if (gView.showsMap || gView.isWhole || gView.wideLayers != 0)
    {
        left = -gView.left - SMOOTH_MARGIN;
        top = -gView.top - SMOOTH_MARGIN;
        right = gViewWidth - gView.left + SMOOTH_MARGIN;
        bottom = gViewHeight - gView.top + SMOOTH_MARGIN;
    }
    return x >= left - width && x < right && y >= top - height && y < bottom;
}

void view_clear_sprites(void)
{
    struct SpriteList *list = &sSprites[gSys.oamBank];
    u32 i;

    list->count = 0;
    for (i = 0; i < ARRAY_COUNT(list->entries); i++)
    {
        list->entries[i].place = ENTRY_ON_SCREEN;
        list->entries[i].level = VIEW_SPRITE_FULL;
    }
}

void view_add_sprite(const struct OamSlot *slot, const struct OamNode *node)
{
    struct SpriteList *list = &sSprites[gSys.oamBank];
    struct ViewSprite *sprite;

    if (list->count == 0)
        list->first = slot - (const struct OamSlot *)gSys.oam[gSys.oamBank];
    if (list->count == VIEW_SPRITES_MAX)
        return;

    sprite = &list->sprites[list->count++];
    sprite->attrs[0] = node->attr0;
    sprite->attrs[1] = node->attr1;
    sprite->attrs[2] = node->attr2;
    sprite->owner = node->placed ? node->owner : NULL;
    sprite->isFixed = gView.picture == PICTURE_ROOM && sprite->owner != NULL && ((const struct Sprite *)sprite->owner)->hasFixedPriority;
    sprite->level = VIEW_SPRITE_FULL;
    sprite->ownerX = node->ownerX;
    sprite->ownerY = node->ownerY;
    if (node->placed)
    {
        sprite->x = node->x;
        sprite->y = node->y;
    }
    else
    {
        sprite->x = node->attr1 & 0x1FF;
        if (sprite->x >= (s32)gViewWidth - gView.left)
            sprite->x -= 0x200;
        sprite->y = node->attr0 & 0xFF;
        if (sprite->y >= (s32)gViewHeight - gView.top)
            sprite->y -= 0x100;
    }
}

struct OamNode *view_own_nodes(struct OamNode *node, struct OamNode *end, const void *owner, s32 x, s32 y)
{
    for (; node != end; node = node->next)
    {
        node->owner = owner;
        node->ownerX = x;
        node->ownerY = y;
    }
    return end;
}

static struct EntryInfo *entry_info(const u16 *entry)
{
    return &sSprites[gSys.oamBank].entries[(entry - (const u16 *)gSys.oam[gSys.oamBank]) / 4 & 127];
}

void view_place_entry(const u16 *entry, s32 x, s32 y)
{
    struct EntryInfo *info = entry_info(entry);

    info->place = ENTRY_PLACED;
    info->x = x;
    info->y = y;
}

void view_anchor_top_right(const u16 *start, const u16 *end)
{
    for (; start < end; start += 4)
        entry_info(start)->place = ENTRY_TOP_RIGHT;
}

void view_anchor_bottom(const u16 *start, const u16 *end)
{
    for (; start < end; start += 4)
    {
        view_place_entry(start, (s16)(start[1] << 7) >> 7, start[0] & 0xFF);
        entry_info(start)->place = ENTRY_BOTTOM;
    }
}

bool32 view_shown_place(u32 entry, struct ViewSprite *place)
{
    const struct EntryInfo *info = &sSpritesShown.entries[entry];
    const u16 *attrs = (const u16 *)gHwOam + entry * 4;

    if (info->place == ENTRY_PLACED)
    {
        place->x = info->x;
        place->y = info->y;
    }
    else if (info->place == ENTRY_TOP_RIGHT)
    {
        s32 right = lower(gViewShown.contentRight, gViewWidth - view_safe_x()) - gViewShown.left;
        s32 top = gViewShown.contentTop - gViewShown.top;

        if (gViewShown.contentTop < view_safe_y())
            top = view_safe_y() - gViewShown.top;
        place->x = (attrs[1] & 0x1FF) + (right > SCREEN_WIDTH ? right - SCREEN_WIDTH : 0);
        place->y = (s8)attrs[0] + top;
    }
    else if (info->place == ENTRY_BOTTOM)
    {
        place->x = info->x;
        place->y = info->y + gViewHeight - gViewShown.top - SCREEN_HEIGHT - view_safe_y();
    }
    place->level = info->level;
    return info->place != ENTRY_ON_SCREEN;
}

const struct ViewSprite *view_shown_sprites(u32 *first, u32 *count)
{
    *first = sSpritesShown.first;
    *count = sSpritesShown.count;
    return sSpritesShown.sprites;
}

static s32 distance(s32 a, s32 b)
{
    return a < b ? b - a : a - b;
}

#define PARKED_MAX    64
#define PARKED_FRAMES 30
#define PARKED_SHAKE  3
#define FADE_STEP     2 /* pixels for each level */
#define FADE_MOST     4 /* levels in a frame */

#define SHADOW_WIDTH  32

/* Something new that comes in from the right is put where the GBA's screen would begin to show it. In a larger view it
 * comes from farther away, and slows down to its own speed. */
#define ARRIVAL_WAY(outside) ((outside) * (outside) * 3 / 8)
#define ARRIVAL_MOST         64
#define ARRIVAL_SHADOW       8 /* how far from its sprite a shadow is still shown */

static void move_arrival(u32 from, u32 to, s32 way)
{
    for (; from < to; from++)
    {
        sSpritesShown.sprites[from].x += way;
        sSpritesShown.sprites[from].ownerX += way;
    }
}

/* The shadow of a sprite that waits or fades isn't shown beyond the GBA's screen either. */
static void fade_shadows(s32 ownerX, u32 level)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sSpritesShown.entries); i++)
    {
        struct EntryInfo *entry = &sSpritesShown.entries[i];
        struct ViewSprite shadow;

        if (entry->place != ENTRY_PLACED || distance(entry->x + SHADOW_WIDTH / 2, ownerX) > SHADOW_WIDTH)
            continue;
        memcpy(shadow.attrs, (const u16 *)gHwOam + i * 4, sizeof(shadow.attrs));
        shadow.x = entry->x;
        shadow.y = entry->y;
        if (!video_sprite_is_on_screen(&shadow))
            entry->level = lower(entry->level, level);
    }
}

/* What stands still beyond the GBA's screen in a battle or minigame waits there to be used. Something new counts as
 * still, and what has just left the screen or moved gets a while. In a battle, what leaves at the sides fades as it goes,
 * as most of it stops after 20 pixels, and what comes from there is whole when it reaches the screen. */
static void fade_sprites_outside(void)
{
    static struct Waiting
    {
        const void *owner;
        s16 x;
        s16 y;
        u8 frames;
        u8 level;
        bool8 isComing;
        bool8 isNew; /* and has not been on the screen */
    } lists[2][PARKED_MAX];
    static u32 counts[2];
    static u32 now;
    const struct Waiting *before = lists[now];
    u32 beforeCount = counts[now];
    s32 scrollX = gViewShown.isBattle ? gViewShown.layers[1].scrollX : 0;
    s32 scrollY = gViewShown.isBattle ? gViewShown.layers[1].scrollY : 0;
    s32 middle = scrollX + SCREEN_WIDTH / 2;
    u32 count = 0;
    u32 i;
    u32 k;

    now ^= 1;
    counts[now] = 0;
    if ((!gViewShown.isBattle && gViewShown.wideLayers == 0) || gViewWidth == SCREEN_WIDTH)
        return;

    for (i = 0; i < sSpritesShown.count; i = k)
    {
        struct ViewSprite *first = &sSpritesShown.sprites[i];
        struct Waiting *own = &lists[now][count];
        bool32 isSeen = FALSE;
        bool32 isBeside;
        s32 outside;
        s32 way = 0;
        s32 arrival = 0;
        u32 n;

        for (k = i; k < sSpritesShown.count && sSpritesShown.sprites[k].owner == first->owner; k++)
            isSeen |= video_sprite_is_on_screen(&sSpritesShown.sprites[k]);
        if (first->owner == NULL || count == PARKED_MAX)
            continue;

        outside = first->ownerX < 0 ? -first->ownerX : first->ownerX - (SCREEN_WIDTH - 1);
        isBeside = gViewShown.isBattle && outside > 0;
        own->owner = first->owner;
        own->x = first->ownerX + scrollX;
        own->y = first->ownerY + scrollY;
        own->frames = isSeen ? 0 : PARKED_FRAMES;
        own->level = isSeen ? VIEW_SPRITE_FULL : 0;
        own->isComing = FALSE;
        own->isNew = gViewShown.isBattle && !isSeen && first->ownerX >= SCREEN_WIDTH;
        for (n = 0; n < beforeCount && before[n].owner != own->owner; n++)
            ;
        if (n < beforeCount)
        {
            const struct Waiting *last = &before[n];

            own->level = last->level;
            own->isNew = last->isNew && outside > 0;
            if (!isSeen && distance(last->x, own->x) <= PARKED_SHAKE && distance(last->y, own->y) <= PARKED_SHAKE)
            {
                own->x = last->x;
                own->y = last->y;
                own->frames = last->frames < PARKED_FRAMES ? last->frames + 1 : PARKED_FRAMES;
                own->isComing = last->isComing;
            }
            else
            {
                way = distance(own->x, last->x);
                own->frames = 0;
                own->isComing = distance(own->x, middle) < distance(last->x, middle);
            }

            if (own->frames == PARKED_FRAMES)
                own->isComing = FALSE;
            if (isSeen || own->isComing || (!isBeside && own->frames < PARKED_FRAMES))
            {
                s32 least = isBeside ? VIEW_SPRITE_FULL - outside / FADE_STEP : VIEW_SPRITE_FULL;

                own->level = own->level + 1 < least ? least : lower(own->level + 1, VIEW_SPRITE_FULL);
            }
            else if (own->level > 0)
            {
                s32 step = lower(way + 1, FADE_MOST);

                own->level = isBeside && own->level > step ? own->level - step : 0;
            }
        }

        if (own->isNew)
        {
            arrival = lower(ARRIVAL_WAY(outside), ARRIVAL_MOST);
            own->level = lower(own->level, clamp(VIEW_SPRITE_FULL - outside, VIEW_SPRITE_FULL));
        }
        for (n = i; n < k; n++)
            sSpritesShown.sprites[n].level = own->level;
        if (gViewShown.isBattle && own->level < VIEW_SPRITE_FULL)
            fade_shadows(first->ownerX, arrival > ARRIVAL_SHADOW ? 0 : own->level);
        move_arrival(i, k, arrival);
        count++;
    }
    counts[now] = count;
}

#define THROUGH_LEVEL 5
#define THROUGH_WIDTH 14 /* how near one has to be to cover the other */
#define THROUGH_UP    8
#define THROUGH_DOWN  36

static struct
{
    const void *owner;
    bool8 covers;
    u8 level;
} sThrough = {NULL, FALSE, VIEW_SPRITE_FULL};

bool8 gHelpsPlay;

void view_look_through(const void *owner, s32 x, s32 y, s32 hiddenX, s32 hiddenY)
{
    sThrough.owner = owner;
    sThrough.covers = gHelpsPlay && distance(x, hiddenX) < THROUGH_WIDTH && y > hiddenY - THROUGH_UP && y < hiddenY + THROUGH_DOWN;
}

static void show_through(void)
{
    u32 i;

    if (sThrough.covers && sThrough.level > THROUGH_LEVEL)
        sThrough.level--;
    else if (!sThrough.covers && sThrough.level < VIEW_SPRITE_FULL)
        sThrough.level++;
    sThrough.covers = FALSE;
    if (sThrough.level == VIEW_SPRITE_FULL || gViewShown.isBattle)
        return;

    for (i = 0; i < sSpritesShown.count; i++)
        if (sSpritesShown.sprites[i].owner == sThrough.owner)
            sSpritesShown.sprites[i].level = sThrough.level;
}

static void keep_moment(struct Moment *moment)
{
    moment->view = gViewShown;
    moment->sprites = sSpritesShown;
    moment->width = gViewWidth;
    moment->height = gViewHeight;
}

#define CUT_DISTANCE  32 /* what moves further than this in a frame has jumped */
#define NEAR_DISTANCE 12 /* the same for a sprite without an owner, which is only known by its looks */

/* A part of a way, rounded the same in both directions */
static s32 part_of(s32 way, u32 step)
{
    s32 rest = VIEW_STEPS - step;

    return way < 0 ? -((-way * rest + VIEW_STEPS / 2) / VIEW_STEPS) : (way * rest + VIEW_STEPS / 2) / VIEW_STEPS;
}

/* How far a layer has moved, backwards */
static s32 layer_way(s32 before, s32 now, const struct ViewRange *range)
{
    s32 way = before - now;

    if (range->wraps && range->size != 0)
        way = ((way + range->size / 2) % range->size + range->size) % range->size - range->size / 2;
    return way;
}

static const struct ViewSprite *find_sprite_before(const struct ViewSprite *sprite, u32 *next)
{
    const struct SpriteList *list = &sLast.sprites;
    const struct ViewSprite *nearest = NULL;
    s32 least = NEAR_DISTANCE;
    u32 i;

    for (i = 0; i < list->count; i++)
    {
        const struct ViewSprite *other = &list->sprites[(*next + i) % list->count];

        if (other->owner != sprite->owner)
            continue;
        if (sprite->owner != NULL)
        {
            *next = (*next + i) % list->count;
            return other;
        }
        if (other->attrs[2] == sprite->attrs[2] && !((other->attrs[0] ^ sprite->attrs[0]) & 0xC000) &&
            !((other->attrs[1] ^ sprite->attrs[1]) & 0xC000))
        {
            s32 far = distance(other->x, sprite->x) + distance(other->y, sprite->y);

            if (far < least)
            {
                least = far;
                nearest = other;
            }
        }
    }
    return nearest;
}

/* The same for the OAM entries that have a place, such as the shadows in a battle */
static const struct EntryInfo *find_entry_before(const struct EntryInfo *entry)
{
    const struct EntryInfo *nearest = NULL;
    s32 least = NEAR_DISTANCE;
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sLast.sprites.entries); i++)
    {
        const struct EntryInfo *other = &sLast.sprites.entries[i];
        s32 far = distance(other->x, entry->x) + distance(other->y, entry->y);

        if (other->place == entry->place && other->attr2 == entry->attr2 && far < least)
        {
            least = far;
            nearest = other;
        }
    }
    return nearest;
}

bool32 view_go_between(u32 step)
{
    struct View *view = &gViewShown;
    const struct View *before = &sLast.view;
    u32 ground = view->isBattle ? 1 : 1 + MAP_MAIN;
    struct ViewLayer *main = &view->layers[ground];
    s32 cameraX;
    s32 cameraY;
    s32 leftWay;
    s32 topWay;
    u32 next = 0;
    u32 i;

    if (!view->showsMap || !before->showsMap || view->isHeld || before->isHeld || view->isBattle != before->isBattle ||
        view->metatiles != before->metatiles || sLast.width != gViewWidth || sLast.height != gViewHeight ||
        main->metatileNumbers != before->layers[ground].metatileNumbers || main->x.size != before->layers[ground].x.size)
        return FALSE;

    cameraX = layer_way(before->layers[ground].originX, main->originX, &main->x);
    cameraY = layer_way(before->layers[ground].originY, main->originY, &main->y);
    leftWay = before->left - view->left;
    topWay = before->top - view->top;
    if (distance(cameraX, 0) > CUT_DISTANCE || distance(cameraY, 0) > CUT_DISTANCE ||
        distance(leftWay, 0) > CUT_DISTANCE || distance(topWay, 0) > CUT_DISTANCE)
        return FALSE;

    keep_moment(&sKept);
    for (i = 0; i < sSpritesShown.count; i++)
    {
        struct ViewSprite *sprite = &sSpritesShown.sprites[i];
        const struct ViewSprite *other = find_sprite_before(sprite, &next);
        s32 x;
        s32 y;

        if (other == NULL)
        {
            x = cameraX;
            y = cameraY;
        }
        else
        {
            x = other->owner != NULL ? other->ownerX - sprite->ownerX : other->x - sprite->x;
            y = other->owner != NULL ? other->ownerY - sprite->ownerY : other->y - sprite->y;
            x += leftWay + cameraX;
            y += topWay + cameraY;
        }
        if (distance(x, 0) > CUT_DISTANCE || distance(y, 0) > CUT_DISTANCE)
            x = y = 0;
        sprite->x += part_of(x, step) - part_of(cameraX, step) - part_of(leftWay, step);
        sprite->y += part_of(y, step) - part_of(cameraY, step) - part_of(topWay, step);
    }

    for (i = 0; i < ARRAY_COUNT(sSpritesShown.entries); i++)
    {
        struct EntryInfo *entry = &sSpritesShown.entries[i];
        bool32 moves = entry->place == ENTRY_PLACED || entry->place == ENTRY_BOTTOM;
        const struct EntryInfo *other = moves ? find_entry_before(entry) : NULL;

        if (other == NULL)
            continue;
        if (entry->place == ENTRY_BOTTOM)
        {
            entry->x += part_of(other->x - entry->x, step);
            entry->y += part_of(other->y - entry->y, step);
            continue;
        }
        entry->x += part_of(other->x - entry->x + leftWay + cameraX, step) - part_of(cameraX, step) - part_of(leftWay, step);
        entry->y += part_of(other->y - entry->y + topWay + cameraY, step) - part_of(cameraY, step) - part_of(topWay, step);
    }

    for (i = 0; i < VIEW_LAYERS; i++)
    {
        struct ViewLayer *layer = &view->layers[i];
        const struct ViewLayer *last = &before->layers[i];
        s32 x;
        s32 y;

        if (!layer->isMap || !last->isMap || layer->metatileNumbers != last->metatileNumbers)
            continue;
        x = layer_way(last->originX, layer->originX, &layer->x);
        y = layer_way(last->originY, layer->originY, &layer->y);
        if (distance(x, 0) > CUT_DISTANCE || distance(y, 0) > CUT_DISTANCE)
            continue;
        layer->originX += part_of(x, step);
        layer->originY += part_of(y, step);
        if (layer->isMask)
        {
            layer->x.from += part_of(last->x.from - layer->x.from, step);
            layer->x.to += part_of(last->x.to - layer->x.to, step);
            layer->y.from += part_of(last->y.from - layer->y.from, step);
            layer->y.to += part_of(last->y.to - layer->y.to, step);
        }
    }

    view->left += part_of(leftWay, step);
    view->top += part_of(topWay, step);
    view->contentLeft += part_of(before->contentLeft - view->contentLeft, step);
    view->contentTop += part_of(before->contentTop - view->contentTop, step);
    view->contentRight += part_of(before->contentRight - view->contentRight, step);
    view->contentBottom += part_of(before->contentBottom - view->contentBottom, step);
    return TRUE;
}

void view_go_back(void)
{
    gViewShown = sKept.view;
    sSpritesShown = sKept.sprites;
}

void view_flip(void)
{
    if (!sMapShown)
    {
        show_screen_only(&gView);
        gView.picture = PICTURE_OTHER;
    }
    sMapShown = FALSE;
    step_backdrop();
    if (gMotionIsSmooth)
        keep_moment(&sLast);
    gViewShown = gView;
    if (gViewWidth == SCREEN_WIDTH && gViewHeight == SCREEN_HEIGHT)
        gViewShown.backdrop = 0;
    if (gView.showsMap || gView.isWhole || gView.wideLayers != 0)
    {
        u32 i;

        sSpritesShown = sSprites[gSys.oamBank ^ gSys.oamSwap];
        move_riders();
        lengthen_ropes();
        for (i = 0; i < ARRAY_COUNT(sSpritesShown.entries); i++)
            sSpritesShown.entries[i].attr2 = ((const u16 *)gHwOam)[i * 4 + 2];
        fade_sprites_outside();
        show_through();
    }
}
