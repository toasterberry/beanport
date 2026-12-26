#include "global.h"
#include "field/map_data.h"
#include "platform/view.h"
#include "struct/field_map.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"

#define SPRITES_MAX      512
#define SPEED_OF_MAP     4  /* FieldMap.scaleX: moves with the main layer */
#define SMOOTH_MARGIN    32 /* sprites are placed before the camera has moved */

struct SpriteList
{
    u8 anchored[128];
    u32 first;
    u32 count;
    struct ViewSprite sprites[SPRITES_MAX];
};

u32 gViewWidth = SCREEN_WIDTH;
u32 gViewHeight = SCREEN_HEIGHT;
struct View gView;
struct View gViewShown;

static bool8 sMapShown; /* since the last VBlank */
static struct SpriteList sSprites[2]; /* for the two OAM buffers */
static struct SpriteList sSpritesShown;

static void show_screen_only(struct View *view)
{
    view->showsMap = FALSE;
    view->left = ((s32)gViewWidth - SCREEN_WIDTH) / 2;
    view->top = ((s32)gViewHeight - SCREEN_HEIGHT) / 2;
}

void view_set_size(u32 width, u32 height)
{
    gViewWidth = width;
    gViewHeight = height;
    show_screen_only(&gView);
    show_screen_only(&gViewShown);
}

static s32 clamp(s32 value, s32 highest)
{
    if (value > highest)
        value = highest;
    return value < 0 ? 0 : value;
}

/* Where the view begins on the map: around the camera, but not past the edges; a small map is in the middle. */
static s32 view_start(s32 camera, s32 mapSize, s32 screenSize, s32 viewSize)
{
    if (mapSize < viewSize)
        return -(viewSize - mapSize) / 2;
    return clamp(camera - (viewSize - screenSize) / 2, mapSize - viewSize);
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

void view_show_map(const struct FieldMap *map)
{
    struct View *view = &gView;
    s32 startX = view_start(map->screenX[MAP_MAIN], map->pixelW[MAP_MAIN], SCREEN_WIDTH, gViewWidth);
    s32 startY = view_start(map->screenY[MAP_MAIN], map->pixelH[MAP_MAIN], SCREEN_HEIGHT, gViewHeight);
    u32 i;

    if (map->phase != MAP_PHASE_READY || (gViewWidth == SCREEN_WIDTH && gViewHeight == SCREEN_HEIGHT))
        return;

    sMapShown = TRUE;
    view->showsMap = TRUE;
    view->left = map->screenX[MAP_MAIN] - startX;
    view->top = map->screenY[MAP_MAIN] - startY;
    view->metatiles = (const u16(*)[4])map->metatiles;
    view->cornerX = gViewWidth - view->left;
    if (view->cornerX > map->pixelW[MAP_MAIN] - map->screenX[MAP_MAIN])
        view->cornerX = map->pixelW[MAP_MAIN] - map->screenX[MAP_MAIN];
    if (view->cornerX < SCREEN_WIDTH)
        view->cornerX = SCREEN_WIDTH;
    view->cornerY = -view->top;
    if (view->cornerY < -map->screenY[MAP_MAIN])
        view->cornerY = -map->screenY[MAP_MAIN];

    for (i = 0; i < VIEW_LAYERS; i++)
    {
        struct ViewLayer *layer = &view->layers[i];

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
        if (i == MAP_MAIN || map->layerFlags[i] & MAP_LAYER_DRIFTS)
            continue;

        layer->isMask = ((map->scaleX[i] == 0 && map->scaleY[i] == 0) ||
                         (layer->x.size == SCREEN_WIDTH && layer->y.size == SCREEN_HEIGHT)) &&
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
    }
}

bool32 view_contains(s32 x, s32 y, s32 width, s32 height)
{
    s32 left = 0;
    s32 top = 0;
    s32 right = SCREEN_WIDTH;
    s32 bottom = SCREEN_HEIGHT;

    if (gView.showsMap)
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
    for (i = 0; i < ARRAY_COUNT(list->anchored); i++)
        list->anchored[i] = FALSE;
}

void view_add_sprite(const struct OamSlot *slot, const struct OamNode *node)
{
    struct SpriteList *list = &sSprites[gSys.oamBank];
    struct ViewSprite *sprite;

    if (list->count == 0)
        list->first = slot - (const struct OamSlot *)gSys.oam[gSys.oamBank];
    if (list->count == SPRITES_MAX)
        return;

    sprite = &list->sprites[list->count++];
    sprite->attrs[0] = node->attr0;
    sprite->attrs[1] = node->attr1;
    sprite->attrs[2] = node->attr2;
    sprite->x = node->placed ? node->x : (s16)(node->attr1 << 7) >> 7;
    sprite->y = node->placed ? node->y : (node->attr0 & 0xFF) < SCREEN_HEIGHT ? node->attr0 & 0xFF : (s8)node->attr0;
}

void view_anchor_top_right(const u16 *start, const u16 *end)
{
    const u16 *bank = (const u16 *)gSys.oam[gSys.oamBank];

    for (; start < end; start += 4)
        sSprites[gSys.oamBank].anchored[(start - bank) / 4] = TRUE;
}

bool32 view_shown_is_anchored(u32 entry)
{
    return sSpritesShown.anchored[entry];
}

const struct ViewSprite *view_shown_sprites(u32 *first, u32 *count)
{
    *first = sSpritesShown.first;
    *count = sSpritesShown.count;
    return sSpritesShown.sprites;
}

void view_flip(void)
{
    if (!sMapShown)
        show_screen_only(&gView);
    sMapShown = FALSE;
    gViewShown = gView;
    if (gView.showsMap)
        sSpritesShown = sSprites[gSys.oamBank ^ gSys.oamSwap];
}
