#ifndef GUARD_PLATFORM_VIEW_H
#define GUARD_PLATFORM_VIEW_H

#include "gba/types.h"

/* The picture may be larger than the GBA's screen. The game still works on its screen of 240x160, which lies
 * somewhere within the view; around it the view shows more of the room, or a black border. */

#define VIEW_WIDTH_MAX  640
#define VIEW_HEIGHT_MAX 360

#define VIEW_LAYERS 4 /* BG0 to BG3 */

struct BattleMap;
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

/* A layer of the room or of a battle's background; origins are what the upper left corner of the view shows, in pixels. */
struct ViewLayer
{
    const u16 *metatileNumbers; /* NULL: the layer is empty */
    bool8 isMap;                /* or the background shows something else */
    u8 screenBase;              /* the map in VRAM that the game uses for it */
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
    bool8 isBattle;
    s32 left; /* the place of the GBA's screen in the view */
    s32 top;
    s32 contentLeft; /* the part of the view that shows anything */
    s32 contentTop;
    s32 contentRight;
    s32 contentBottom;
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

/* Called in every frame in which the room's map or the battle's background is shown */
void view_show_map(const struct FieldMap *map);
void view_show_battle(const struct BattleMap *map);

/* Whether a rectangle on the GBA's screen is in the view */
bool32 view_contains(s32 x, s32 y, s32 width, s32 height);

void view_clear_sprites(void);
void view_add_sprite(const struct OamSlot *slot, const struct OamNode *node);

/* An OAM entry at its place on the screen in full */
void view_place_entry(const u16 *entry, s32 x, s32 y);

/* OAM entries that belong to the upper right corner of the picture */
void view_anchor_top_right(const u16 *start, const u16 *end);

/* The sprites of the picture on the screen: OAM entry `first` and those behind it */
const struct ViewSprite *view_shown_sprites(u32 *first, u32 *count);

/* The place of any other entry, if known */
bool32 view_shown_place(u32 entry, struct ViewSprite *place);

/* At VBlank */
void view_flip(void);

#endif /* GUARD_PLATFORM_VIEW_H */
