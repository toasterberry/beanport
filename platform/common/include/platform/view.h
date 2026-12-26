#ifndef GUARD_PLATFORM_VIEW_H
#define GUARD_PLATFORM_VIEW_H

#include "gba/types.h"

/* The picture may be larger than the GBA's screen. The game still works on its screen of 240x160, which lies
 * somewhere within the view; around it the view shows more of the room, or a black border. */

#define VIEW_WIDTH_MAX  640
#define VIEW_HEIGHT_MAX 360

#define VIEW_LAYERS 3 /* enum MapLayer */

struct FieldMap;
struct OamNode;
struct OamSlot;

/* The part of a layer that is shown, in one direction; it can go on mirrored from there. */
struct ViewRange
{
    s32 size; /* of the whole layer */
    s32 from;
    s32 to;
    bool8 wraps;
    bool8 mirrors;
};

/* A layer of the room; origins are what the upper left corner of the view shows, in pixels. */
struct ViewLayer
{
    const u16 *metatileNumbers; /* NULL: the layer is empty */
    s32 stride;
    struct ViewRange x;
    struct ViewRange y;
    s32 originX;
    s32 originY;
    u16 scrollX; /* what the game has written to the scroll registers */
    u16 scrollY;
    bool8 isMask; /* stays on the GBA's screen, in front, like that of the binoculars; its edges go on */
};

struct View
{
    bool8 showsMap;
    s32 left; /* the place of the GBA's screen in the view */
    s32 top;
    s32 cornerX; /* the upper right corner of what shows anything, on the GBA's screen */
    s32 cornerY;
    const u16 (*metatiles)[4];
    struct ViewLayer layers[VIEW_LAYERS];
};

/* A sprite whose place is known beyond what the OAM can hold */
struct ViewSprite
{
    u16 attrs[3];
    s16 x;
    s16 y;
};

extern u32 gViewWidth;
extern u32 gViewHeight;
extern struct View gView;      /* for what the game draws now */
extern struct View gViewShown; /* for the picture on the screen */

void view_set_size(u32 width, u32 height);

/* Called in every frame in which the room's map is shown */
void view_show_map(const struct FieldMap *map);

/* Whether a rectangle on the GBA's screen is in the view */
bool32 view_contains(s32 x, s32 y, s32 width, s32 height);

void view_clear_sprites(void);
void view_add_sprite(const struct OamSlot *slot, const struct OamNode *node);

/* OAM entries that belong to the upper right corner of the picture */
void view_anchor_top_right(const u16 *start, const u16 *end);

/* The sprites of the picture on the screen: OAM entry `first` and those behind it */
const struct ViewSprite *view_shown_sprites(u32 *first, u32 *count);
bool32 view_shown_is_anchored(u32 entry);

/* At VBlank */
void view_flip(void);

#endif /* GUARD_PLATFORM_VIEW_H */
