#ifndef GUARD_PLATFORM_VIEW_H
#define GUARD_PLATFORM_VIEW_H

#include "gba/types.h"
#include "platform/room_ends.h"

/* The picture may be larger than the GBA's screen. The game still works on its screen of 240x160, which lies
 * somewhere within the view; around it the view shows more of the room, or a black border. */

#define VIEW_WIDTH_MAX  640
#define VIEW_HEIGHT_MAX 360

#define VIEW_SPRITES_MAX 512

#define VIEW_LAYERS 4 /* BG0 to BG3 */

#define VIEW_FACES_MAX        26
#define VIEW_FACE_CORNERS_MAX 4
#define VIEW_FACE_UNIT        16 /* of a corner's place, for a pixel of the GBA's screen */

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
    const u16 *tiles;           /* in a scene: its map, larger than the one in VRAM, or NULL */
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

#define VIEW_LIGHT_FULL 16
#define VIEW_DARK       64

struct ViewFace
{
    u8 colour; /* of the backgrounds' palettes */
    u8 count;
    s32 corners[VIEW_FACE_CORNERS_MAX][2];
};

enum Picture
{
    PICTURE_OTHER,
    PICTURE_ROOM,
    PICTURE_BATTLE,
    PICTURE_TITLE
};

struct View
{
    u8 picture; /* enum Picture, also at the original's size, where nothing below is set */
    bool8 showsMap;
    bool8 isBattle;
    bool8 isWhole;  /* a screen that goes on over the whole view, with its sprites: the logos and the title */
    bool8 showsSky; /* the title */
    bool8 hasBars;  /* a room with black bars above and below, which go on */
    bool8 isOpen;   /* a room with sprites that fly in over its edge */
    bool8 hasRopes; /* sprites that go on above the GBA's screen */
    bool8 isHeld;    /* the last picture stays, with the faces in front of it */
    u8 faceCount;
    u8 textLayers; /* in a scene: bits of the layers that don't go on around the screen, */
    u8 wideLayers; /* and of those that go on to its sides, and the sprites with them */
    u8 backdrop; /* 0 to VIEW_LIGHT_FULL: how much of the room that was kept is seen behind a menu */
    u8 light;    /* the same for the picture itself while its palettes fade from or to black */
    u8 darkness; /* 0 to VIEW_DARK: how far a room is black around sprites that stay */
    u8 flash;    /* 0 to VIEW_LIGHT_FULL: how far it is faded to flashColour */
    u16 flashColour;
    s32 lightX; /* a round light, done with window 0 */
    s32 lightY;
    s32 lightRadius;
    bool8 isBlank; /* the room has faded to a colour other than black */
    bool8 hasCircle; /* the room is seen through one, done with windows 0 and 1 */
    s32 circleX;     /* its middle on the GBA's screen */
    s32 circleY;
    s32 circleRadius;
    const u8 *rings; /* of the wipe with rings, while BG0 shows its map: see view_set_rings */
    u16 ringTile;
    u16 ringControl; /* what BG0CNT is meanwhile */
    s32 left; /* the place of the GBA's screen in the view */
    s32 top;
    s32 contentLeft; /* the part of the view that shows anything */
    s32 contentTop;
    s32 contentRight;
    s32 contentBottom;
    const struct RoomEnds *ends; /* of the room, or NULL */
    s32 cruiserWay; /* see fly_on */
    const u16 (*metatiles)[4];
    struct ViewLayer layers[VIEW_LAYERS];
    struct ViewFace faces[VIEW_FACES_MAX];
};

#define VIEW_SPRITE_FULL 16

/* A sprite whose place is known beyond what the OAM can hold */
struct ViewSprite
{
    u16 attrs[3];
    s16 x;
    s16 y;
    const void *owner; /* see OamNode */
    s16 ownerX;
    s16 ownerY;
    bool8 isFixed; /* its priority doesn't follow the room */
    u8 level;       /* how much of it is seen */
};

extern u32 gViewWidth;
extern u32 gViewHeight;
extern bool8 gHelpsPlay; /* view_look_through does something */
extern u32 gViewSafeArea; /* percent of the view that a TV may hide at each side */
extern struct View gView;      /* for what the game draws now */
extern struct View gViewShown; /* for the picture on the screen */

/* The margin at each side, in pixels, that text and other signs keep free; never larger than what lies around the
 * GBA's screen */
s32 view_safe_x(void);
s32 view_safe_y(void);

/* While the star before a battle is shown, the size can't change; so call it in every frame. */
void view_set_size(u32 width, u32 height);

/* Called in every frame in which the room's map or the battle's background is shown */
void view_show_map(const struct FieldMap *map);
void view_show_battle(const struct BattleMap *map);
void view_show_title(void);
void view_show_logos(void);

/* Called in every frame of a minigame or of the credits. Without wide layers the picture goes on softened and
 * mirrored. */
void view_show_scene(u32 textLayers, u32 wideLayers);

/* A wide layer from a map of tiles, scrolled to x and y. Its sides follow each other, or go on mirrored. */
void view_set_tiles(u32 bg, const u16 *tiles, u32 width, u32 height, s32 x, s32 y, bool32 wraps);
void view_set_light(s32 x, s32 y, s32 radius);

/* The circle that a room opens or closes with. It is larger in a larger view. */
void view_set_circle(s32 x, s32 y, s32 radius);
void view_end_circle(void);

#define VIEW_RINGS_WIDTH  15
#define VIEW_RINGS_HEIGHT 10

/* A room opens or closes with rings of tiles. rings: the tile for each place in the upper left quarter of the GBA's
 * screen, from firstTile on. In a larger view there are more of them, around its middle. */
void view_set_rings(const u8 *rings, u32 firstTile);

/* The room has faded to a colour, or comes back from it. */
void view_blank_room(bool32 isBlank);

/* Called in every frame in which the star before a battle is shown: the room is gone from memory by then */
void view_hold(void);

/* Draws a convex face of the star, larger in a larger view. The corners are given from the middle of the screen. */
void view_draw_face(const s32 (*points)[2], const u8 *corners, u32 count, u32 colour);

/* A room fades out, maybe for a menu; or the title does */
void view_keep_room(void);

/* The menu shows the room that was kept behind it, until a room is back in full light. */
void view_open_menu(void);
void view_forget_room(void);

/* The menu fades to black together with what is behind it. */
void view_leave_room(void);

/* The palettes fade: at `level` of `frames` they are black. */
void view_fade(u32 level, u32 frames);

/* Whether a rectangle on the GBA's screen is in the view */
/* What is in front of a sprite, at x and y, that is hard to see: it becomes see-through. In every frame */
void view_look_through(const void *owner, s32 x, s32 y, s32 hiddenX, s32 hiddenY);

bool32 view_contains(s32 x, s32 y, s32 width, s32 height);

void view_clear_sprites(void);
void view_add_sprite(const struct OamSlot *slot, const struct OamNode *node);

/* The nodes before `end` belong to something that is at x and y on the screen. Returns `end`. */
struct OamNode *view_own_nodes(struct OamNode *node, struct OamNode *end, const void *owner, s32 x, s32 y);

/* An OAM entry at its place on the screen in full */
void view_place_entry(const u16 *entry, s32 x, s32 y);

/* OAM entries that belong to the upper right corner of the picture */
void view_anchor_top_right(const u16 *start, const u16 *end);

/* OAM entries that keep their distance to the bottom of the picture; they lie in the lower half of the screen. */
void view_anchor_bottom(const u16 *start, const u16 *end);

/* The sprites of the picture on the screen: OAM entry `first` and those behind it */
const struct ViewSprite *view_shown_sprites(u32 *first, u32 *count);

/* The place of any other entry, if known */
bool32 view_shown_place(u32 entry, struct ViewSprite *place);

/* At VBlank */
void view_flip(void);

#define VIEW_STEPS 256 /* from one frame to the next */

/* Moves what is on the screen back to where it was between the last frame and this one, for pictures in between. FALSE:
 * nothing can be shown there, as after a cut. */
bool32 view_go_between(u32 step);
void view_go_back(void);

#endif /* GUARD_PLATFORM_VIEW_H */
