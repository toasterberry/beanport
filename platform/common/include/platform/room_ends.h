#ifndef GUARD_PLATFORM_ROOM_ENDS_H
#define GUARD_PLATFORM_ROOM_ENDS_H

#include "gba/types.h"

/* How rooms smaller than the view go on beyond their sides, where the rule in video.c isn't good enough. What is seen
 * there is the room itself, from another place in it; where no patch lies it is black. */

enum Side
{
    SIDE_LEFT,
    SIDE_RIGHT,
    SIDE_TOP,
    SIDE_BOTTOM,
    SIDES
};

#define END_CELL 8 /* pixels */

enum EndKind
{
    END_TILES,
    END_MIRROR, /* the same, turned around in the direction away from the side */
    END_FLAT,   /* all of the colour that the pixel (fromX, fromY) of the room has */
    END_STRETCH /* above and below: all rows like the row of pixels fromY */
};

/* Part of what lies beyond a side. Along the side it begins at `along`; away from it, at `out`, and it comes again every
 * `period` from there. All in cells; where patches overlap, the first one
 * counts. */
struct EndPatch
{
    u8 side; /* enum Side */
    u8 kind; /* enum EndKind */
    u8 layers; /* a bit for each BG that it is for; 0: all but those that repeat, which go on by themselves */
    u8 out;
    u8 depth;
    u8 period;
    u16 along;
    u16 length;
    u16 fromX; /* the place in the room for its upper left corner: cells, but pixels for a flat one */
    u16 fromY;
};

/* Part of what lies around a room, from the map of any room that has the same tiles there. Places are in cells; x and y
 * are from the upper left corner of the room that is shown, or of the layer if it repeats. */
struct FramePiece
{
    s16 x;
    s16 y;
    u16 width;
    u16 height;
    u8 periodX; /* it begins again after so many cells */
    u8 periodY;
    u8 phaseX; /* and starts there */
    u8 phaseY;
    u8 layers; /* a bit for each BG */
    u16 fromX;
    u16 fromY;
    u16 room;
};

struct RoomEnds
{
    u16 room;
    u8 sides; /* a bit for each side that is described here */
    u8 fades; /* and for those that get darker from the room on, until they are black */
    u8 stack; /* so many patches at one place are drawn, the first one in front */
    u16 count;
    const struct EndPatch *patches;
    u16 pieceCount;
    const struct FramePiece *pieces; /* instead of patches */
};

/* NULL: there is nothing special about the room. */
const struct RoomEnds *room_ends_find(u32 room);

#define END_STACK_MAX  4
#define END_CHOSEN_MAX 32
#define END_PIECES_MAX 64

struct EndSource
{
    bool8 isShown;
    bool8 isFlat;
    bool8 isMirrored; /* the pixels go to the left */
    s32 x; /* in the room */
    s32 y;
    s32 stepY; /* what y changes by in the next row; it's the same for all rows of a cell */
    u32 count; /* so many pixels to the right come from the pixels beside it */
    const struct FramePiece *piece; /* x and y are in its room; NULL: in the one that is shown */
};

struct EndLayer
{
    u32 bg;
    s32 width; /* 0: it doesn't repeat */
    s32 shift; /* from the room to the layer; above and below, patches for single layers have their places in the layer */
    s32 y; /* the row in the layer */
    u32 behind; /* which one of the patches that lie at a place */
    const struct EndPatch *chosen[SIDES][END_CHOSEN_MAX]; /* those that the row may show */
    u32 chosenCount[SIDES];
    const struct FramePiece *pieces[END_PIECES_MAX];
    u32 pieceCount;
};

/* Finds layer->chosen and layer->pieces for row y, before room_ends_look_up. */
void room_ends_choose(const struct RoomEnds *ends, struct EndLayer *layer, s32 y, s32 height);

/* What a layer shows at (x, y) of a room of the given size, which may be outside of it */
void room_ends_look_up(const struct RoomEnds *ends, const struct EndLayer *layer, s32 x, s32 y, s32 width, s32 height,
                       struct EndSource *source);

#endif /* GUARD_PLATFORM_ROOM_ENDS_H */
