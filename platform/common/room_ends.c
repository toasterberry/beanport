#include "global.h"
#include "platform/room_ends.h"

#define LEFT   (1 << SIDE_LEFT)
#define RIGHT  (1 << SIDE_RIGHT)
#define TOP    (1 << SIDE_TOP)
#define BOTTOM (1 << SIDE_BOTTOM)
#define WHOLE  0xFFFF /* of a side */
#define BG1    (1 << 1)
#define BG2    (1 << 2)
#define BG3    (1 << 3)

#define FLAT(side, layers, x, y)        {side, END_FLAT, layers, 0, 1, 1, 0, WHOLE, x, y}
#define BLACK(room, sides)              {room, sides, 0, 0, 0, NULL, 0, NULL}
#define ENDS(room, sides, patches)      {room, sides, 0, 1, ARRAY_COUNT(patches), patches, 0, NULL}
#define FADES(room, sides, patches)     {room, sides, sides, 1, ARRAY_COUNT(patches), patches, 0, NULL}
#define STACK(room, sides, n, patches)  {room, sides, 0, n, ARRAY_COUNT(patches), patches, 0, NULL}
#define FRAME(room, pieces)             {room, LEFT | RIGHT | TOP | BOTTOM, 0, 1, 0, NULL, ARRAY_COUNT(pieces), pieces}

static const struct FramePiece sFrame11[] = {
    {-26, 8, 24, 36, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {32, 16, 24, 28, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {38, -4, 18, 18, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
    {-26, -4, 26, 12, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
    {6, -4, 32, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
    {-26, 40, 38, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {30, -4, 8, 10, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
    {36, 14, 20, 30, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {30, 20, 2, 16, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {30, 6, 4, 8, 4, 8, 0, 0, BG1 | BG2 | BG3, 18, 0, 11},
    {16, 40, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 24, 32, 11},
    {-26, 20, 26, 12, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {22, 40, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 6, 36, 501},
    {-26, 8, 26, 10, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {34, 10, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 18, 0, 11},
    {10, 40, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 2, 30, 501},
    {28, 40, 4, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {-26, -4, 30, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
    {34, -4, 4, 14, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
    {-2, 32, 2, 6, 2, 6, 0, 0, BG1 | BG2 | BG3, 28, 20, 501},
    {30, 12, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {30, 16, 2, 8, 2, 8, 0, 0, BG1 | BG2 | BG3, 2, 32, 11},
    {30, 34, 2, 10, 2, 10, 0, 0, BG1 | BG2 | BG3, 2, 30, 11},
    {-2, 14, 2, 6, 2, 6, 0, 0, BG1 | BG2 | BG3, 26, 32, 11},
    {34, 14, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 14, 11},
    {-26, 34, 26, 10, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 11},
    {4, -2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 10, 38, 465},
    {-26, -4, 32, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
};

static const struct EndPatch sEnds12[] = {
    FLAT(SIDE_LEFT, 0, 0, 0),
    FLAT(SIDE_RIGHT, 0, 0, 0),
    FLAT(SIDE_TOP, 0, 0, 0),
    FLAT(SIDE_BOTTOM, 0, 0, 0),
};

static const struct EndPatch sEnds15[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 0, WHOLE, 29, 0},
    FLAT(SIDE_TOP, 0, 0, 0),
    FLAT(SIDE_BOTTOM, 0, 0, 159),
};

static const struct EndPatch sEnds16[] = {
    {SIDE_TOP, END_MIRROR, BG2, 0, 1, 255, 12, 4, 12, 0},
    {SIDE_TOP, END_MIRROR, BG2, 0, 1, 255, 42, 6, 42, 0},
    FLAT(SIDE_TOP, BG1 | BG2 | BG3, 300, 2),
    {SIDE_BOTTOM, END_TILES, BG1, 0, 7, 255, 11, 8, 19, 1},
    {SIDE_BOTTOM, END_TILES, BG1, 7, 1, 255, 13, 4, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 6, 255, 21, 8, 19, 2},
    {SIDE_BOTTOM, END_TILES, BG1, 6, 1, 255, 23, 4, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 6, 255, 49, 8, 19, 2},
    {SIDE_BOTTOM, END_TILES, BG1, 6, 1, 255, 51, 4, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 5, 255, 5, 8, 19, 3},
    {SIDE_BOTTOM, END_TILES, BG1, 5, 1, 255, 7, 4, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 5, 255, 33, 8, 19, 3},
    {SIDE_BOTTOM, END_TILES, BG1, 5, 1, 255, 35, 4, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 5, 255, 55, 5, 19, 3},
    {SIDE_BOTTOM, END_TILES, BG1, 5, 1, 255, 57, 3, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 4, 255, 0, 5, 22, 4},
    {SIDE_BOTTOM, END_TILES, BG1, 4, 1, 255, 0, 3, 22, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 4, 255, 15, 8, 19, 4},
    {SIDE_BOTTOM, END_TILES, BG1, 4, 1, 255, 17, 4, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG1, 0, 4, 255, 43, 8, 19, 4},
    {SIDE_BOTTOM, END_TILES, BG1, 4, 1, 255, 45, 4, 21, 8},
    {SIDE_BOTTOM, END_TILES, BG3, 8, 1, 255, 13, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 9, 3, 255, 13, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 7, 1, 255, 23, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 8, 3, 255, 23, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 7, 1, 255, 51, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 8, 3, 255, 51, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 6, 1, 255, 7, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 7, 3, 255, 7, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 6, 1, 255, 35, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 7, 3, 255, 35, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 6, 1, 255, 57, 3, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 7, 3, 255, 57, 3, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 5, 1, 255, 0, 3, 44, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 6, 3, 255, 0, 3, 44, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 5, 1, 255, 17, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 6, 3, 255, 17, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 5, 1, 255, 45, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 6, 3, 255, 45, 4, 43, 10},
    {SIDE_BOTTOM, END_TILES, BG3, 0, 3, 6, 0, 19, 41, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 0, 9, 51, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 9, 10, 41, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 0, 3, 6, 19, 19, 41, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 19, 9, 51, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 28, 10, 41, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 0, 3, 6, 38, 19, 41, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 38, 9, 51, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 47, 10, 41, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 0, 3, 6, 57, 19, 41, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 57, 9, 51, 13},
    {SIDE_BOTTOM, END_TILES, BG3, 3, 3, 6, 66, 10, 41, 13},
    {SIDE_LEFT, END_MIRROR, BG1 | BG2 | BG3, 0, 60, 60, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_MIRROR, BG1 | BG2 | BG3, 0, 60, 60, 0, WHOLE, 0, 0},
};

static const struct EndPatch sEnds20[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 1, 2, 0, 19, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 1, 1, 2, 0, 19, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 1, 2, 0, 19, 29, 0},
    {SIDE_RIGHT, END_TILES, 0, 1, 1, 2, 0, 19, 29, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 12, 19, 81, 0, 19},
    {SIDE_LEFT, END_TILES, 0, 6, 6, 12, 19, 81, 0, 19},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 6, 12, 19, 81, 24, 19},
    {SIDE_RIGHT, END_TILES, 0, 6, 6, 12, 19, 81, 24, 19},
};

static const struct EndPatch sEnds32[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 4, 255, 0, 56, 26, 0},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 4, 0, 50, 4, 0},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 2, 50, 4, 24, 50},
    {SIDE_LEFT, END_TILES, 0, 4, 8, 8, 54, 2, 2, 54},
    {SIDE_LEFT, END_TILES, 0, 0, 10, 10, 56, 4, 0, 56},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 255, 0, 54, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 6, 255, 54, 2, 0, 54},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 4, 0, 50, 22, 0},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 2, 50, 4, 4, 50},
    {SIDE_RIGHT, END_TILES, 0, 6, 8, 8, 54, 2, 2, 54},
    {SIDE_RIGHT, END_TILES, 0, 0, 10, 10, 56, 4, 20, 56},
};

static const struct FramePiece sFrame33[] = {
    {-26, 8, 24, 36, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {32, 16, 24, 28, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {38, -4, 18, 18, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 33},
    {-26, -4, 26, 12, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 33},
    {6, -4, 32, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 33},
    {-26, 40, 38, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {30, -4, 8, 10, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 33},
    {36, 14, 20, 30, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {30, 6, 4, 8, 4, 8, 0, 0, BG1 | BG2 | BG3, 18, 0, 33},
    {30, 20, 2, 16, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {22, 40, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 6, 36, 501},
    {-26, 20, 26, 12, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {16, 40, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 24, 32, 33},
    {-26, 8, 26, 10, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {30, 34, 2, 10, 2, 10, 0, 0, BG1 | BG2 | BG3, 2, 30, 33},
    {34, 10, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 18, 0, 33},
    {10, 40, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 2, 30, 501},
    {-26, -4, 30, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 33},
    {34, -4, 4, 14, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 33},
    {-2, 32, 2, 6, 2, 6, 0, 0, BG1 | BG2 | BG3, 28, 20, 501},
    {28, 40, 2, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {30, 12, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 33},
    {30, 16, 2, 8, 2, 8, 0, 0, BG1 | BG2 | BG3, 2, 32, 33},
    {4, -2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 10, 38, 465},
    {-26, 34, 26, 10, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 16, 33},
    {-2, 14, 2, 6, 2, 6, 0, 0, BG1 | BG2 | BG3, 26, 32, 33},
    {34, 14, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 14, 33},
    {-26, -4, 32, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 0, 33},
};

static const struct EndPatch sEnds93[] = {
    FLAT(SIDE_TOP, BG2, 100, 2),
    FLAT(SIDE_BOTTOM, BG2, 100, 158),
    FLAT(SIDE_TOP, BG1, 2, 2),
    FLAT(SIDE_BOTTOM, BG1, 2, 2),
    FLAT(SIDE_TOP, 0, 2, 2),
    FLAT(SIDE_BOTTOM, 0, 2, 2),
};

static const struct FramePiece sFrame106[] = {
    {32, 0, 24, 60, 2, 2, 0, 0, BG1 | BG3, 20, 0, 106},
    {-26, 6, 24, 54, 2, 2, 0, 0, BG1 | BG3, 20, 0, 106},
    {-26, 0, 20, 60, 2, 2, 0, 0, BG1 | BG3, 20, 0, 106},
    {30, 6, 2, 54, 2, 2, 0, 0, BG1 | BG3, 20, 0, 106},
    {-26, 12, 26, 48, 2, 2, 0, 0, BG1 | BG3, 20, 0, 106},
    {-10, 0, 8, 10, 8, 10, 0, 0, BG1 | BG3, 38, 0, 19},
    {30, 0, 2, 4, 2, 4, 0, 0, BG1 | BG3, 96, 6, 29},
    {-2, 8, 2, 8, 2, 8, 0, 0, BG1 | BG3, 12, 8, 99},
    {-14, 4, 14, 4, 14, 4, 0, 0, BG1 | BG3, 34, 4, 19},
    {-2, 0, 2, 4, 2, 4, 0, 0, BG1 | BG3, 50, 0, 139},
    {30, 4, 2, 4, 2, 4, 0, 0, BG1 | BG3, 12, 4, 104},
    {32, 0, 24, 60, 24, 60, 0, 0, BG2, 4, 0, 106},
    {-26, 8, 26, 52, 26, 52, 0, 0, BG2, 8, 8, 116},
    {-26, 0, 22, 60, 22, 60, 0, 0, BG2, 8, 0, 116},
    {30, 34, 2, 26, 2, 26, 0, 0, BG2, 2, 34, 106},
    {30, 6, 2, 24, 2, 24, 0, 0, BG2, 52, 8, 99},
    {-4, 0, 4, 8, 2, 8, 0, 0, BG2, 112, 2, 29},
    {30, 0, 2, 14, 2, 14, 0, 0, BG2, 2, 0, 106},
    {30, 20, 2, 18, 2, 18, 0, 0, BG2, 156, 18, 29},
};

static const struct FramePiece sFrame138[] = {
    {32, -4, 24, 48, 24, 2, 0, 0, BG1 | BG3, 166, 6, 19},
    {-26, -4, 22, 48, 22, 2, 0, 0, BG1 | BG3, 174, 2, 19},
    {-18, 2, 18, 20, 18, 4, 0, 2, BG1 | BG3, 148, 16, 29},
    {30, -4, 2, 30, 2, 2, 0, 0, BG1 | BG3, 164, 6, 19},
    {-10, 32, 10, 12, 10, 12, 0, 0, BG1 | BG3, 0, 48, 106},
    {12, 40, 12, 4, 12, 4, 0, 0, BG1 | BG3, 12, 0, 465},
    {24, 40, 8, 4, 8, 4, 0, 0, BG1 | BG3, 158, 12, 34},
    {2, -4, 8, 4, 8, 4, 0, 0, BG1 | BG3, 8, 0, 139},
    {12, -4, 8, 4, 8, 4, 0, 0, BG1 | BG3, 6, 0, 107},
    {0, 40, 6, 4, 6, 4, 0, 0, BG1 | BG3, 242, 4, 34},
    {6, 40, 6, 4, 6, 4, 0, 0, BG1 | BG3, 10, 0, 465},
    {20, -4, 4, 4, 4, 4, 0, 0, BG1 | BG3, 26, 4, 104},
    {-18, -4, 16, 28, 16, 4, 0, 0, BG1 | BG3, 148, 16, 29},
    {-2, -4, 4, 4, 2, 2, 0, 0, BG1 | BG3, 56, 0, 99},
    {24, -4, 4, 4, 4, 4, 0, 0, BG1 | BG3, 20, 2, 139},
    {30, 24, 2, 8, 2, 8, 0, 0, BG1 | BG3, 50, 24, 29},
    {-26, 26, 24, 18, 24, 2, 0, 0, BG1 | BG3, 174, 2, 19},
    {30, 36, 2, 8, 2, 8, 0, 0, BG1 | BG3, 18, 48, 106},
    {30, 32, 2, 4, 2, 4, 0, 0, BG1 | BG3, 26, 32, 106},
    {28, -4, 2, 4, 2, 2, 0, 0, BG1 | BG3, 56, 0, 99},
    {-8, 24, 8, 2, 8, 2, 0, 0, BG1 | BG3, 216, 4, 19},
    {10, -4, 2, 4, 2, 4, 0, 0, BG1 | BG3, 162, 4, 34},
    {-2, 30, 2, 14, 2, 14, 0, 0, BG1 | BG3, 8, 46, 106},
    {-6, 28, 6, 2, 6, 2, 0, 0, BG1 | BG3, 262, 8, 34},
    {-2, 22, 2, 2, 2, 2, 0, 0, BG1 | BG3, 28, 20, 107},
    {-2, -4, 2, 6, 2, 2, 0, 0, BG1 | BG3, 56, 0, 99},
    {-6, 26, 6, 2, 6, 2, 0, 0, BG1 | BG3, 0, 40, 106},
    {32, 0, 24, 40, 24, 40, 0, 0, BG2, 10, 2, 118},
    {-26, 0, 22, 40, 22, 40, 0, 0, BG2, 16, 2, 108},
    {-26, 10, 26, 30, 26, 30, 0, 0, BG2, 16, 12, 108},
    {-4, 0, 4, 10, 4, 10, 0, 0, BG2, 2, 2, 108},
    {30, 28, 2, 12, 2, 12, 0, 0, BG2, 42, 24, 29},
    {30, 0, 2, 10, 2, 10, 0, 0, BG2, 42, 2, 108},
    {30, 20, 2, 10, 2, 10, 0, 0, BG2, 8, 22, 118},
    {30, 14, 2, 6, 2, 6, 0, 0, BG2, 0, 20, 139},
    {30, 10, 2, 4, 2, 4, 0, 0, BG2, 8, 12, 118},
};

static const struct EndPatch sEnds160[] = {
    FLAT(SIDE_LEFT, 0, 2, 2),
    FLAT(SIDE_RIGHT, 0, 236, 2),
};

static const struct FramePiece sFrame194[] = {
    {-26, -4, 24, 48, 2, 48, 0, 0, BG2 | BG3, 0, 12, 4},
    {34, -4, 22, 48, 2, 48, 0, 0, BG2 | BG3, 0, 12, 4},
    {0, -4, 30, 4, 30, 4, 0, 0, BG2 | BG3, 0, 0, 194},
    {14, 40, 16, 4, 16, 4, 0, 0, BG2 | BG3, 0, 54, 193},
    {30, -4, 4, 16, 2, 16, 0, 0, BG2 | BG3, 0, 12, 4},
    {-26, -4, 26, 30, 2, 30, 0, 0, BG2 | BG3, 0, 12, 4},
    {30, 22, 4, 14, 2, 14, 0, 0, BG2 | BG3, 0, 38, 4},
    {6, 40, 8, 4, 2, 4, 0, 0, BG2 | BG3, 0, 56, 4},
    {0, 40, 6, 4, 6, 4, 0, 0, BG2 | BG3, 6, 36, 194},
    {-4, 24, 4, 12, 8, 12, 6, 0, BG2 | BG3, 4, 0, 206},
    {32, 20, 2, 24, 2, 24, 0, 0, BG2 | BG3, 0, 36, 4},
    {30, 10, 2, 8, 4, 8, 0, 0, BG2 | BG3, 34, 0, 199},
    {32, -4, 2, 22, 2, 22, 0, 0, BG2 | BG3, 0, 12, 4},
    {-26, 38, 26, 6, 2, 6, 0, 0, BG2 | BG3, 0, 54, 4},
    {30, 18, 4, 2, 4, 2, 0, 0, BG2 | BG3, 26, 36, 273},
    {30, 40, 2, 4, 2, 4, 0, 0, BG2 | BG3, 0, 56, 4},
    {30, 36, 2, 2, 2, 2, 0, 0, BG2 | BG3, 28, 56, 205},
    {30, 38, 2, 2, 2, 2, 0, 0, BG2 | BG3, 26, 20, 193},
    {30, 20, 2, 2, 2, 2, 0, 0, BG2 | BG3, 28, 58, 205},
    {-2, 32, 2, 6, 2, 6, 0, 0, BG2 | BG3, 36, 4, 199},
    {-200, -20, 400, 80, 30, 40, 10, 20, BG1, 0, 0, 194},
};

static const struct EndPatch sEnds205[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 0, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 4, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 8, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 12, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 16, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 20, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 24, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 28, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 32, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 36, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 40, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 44, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 48, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 52, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 56, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 60, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 64, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 68, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 72, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 76, 4, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 0, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 4, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 8, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 12, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 16, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 20, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 24, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 28, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 32, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 36, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 40, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 44, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 48, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 52, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 56, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 60, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 64, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 68, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 72, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 76, 4, 2, 0},
};

static const struct EndPatch sEnds233[] = {
    FLAT(SIDE_LEFT, 0, 2, 317),
    FLAT(SIDE_RIGHT, 0, 236, 296),
};

static const struct EndPatch sEnds242[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 7, 3, 0, 7},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 24, 4, 20, 28},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 2, 4, 28, 2},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 32, 4, 28, 32},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 27, 2, 6, 32},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 23, 2, 2, 30},
    {SIDE_LEFT, END_TILES, 0, 29, 4, 31, 3, 3, 22, 24},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 1, 2, 26, 8},
    {SIDE_LEFT, END_TILES, 0, 3, 4, 31, 17, 4, 20, 28},
    {SIDE_LEFT, END_TILES, 0, 14, 4, 31, 1, 3, 6, 36},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 28, 2, 2, 4},
    {SIDE_LEFT, END_TILES, 0, 18, 4, 31, 7, 3, 4, 19},
    {SIDE_LEFT, END_TILES, 0, 10, 4, 31, 19, 3, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 27, 2, 31, 26, 2, 6, 32},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 12, 2, 2, 30},
    {SIDE_LEFT, END_TILES, 0, 8, 4, 31, 6, 3, 22, 24},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 36, 2, 26, 8},
    {SIDE_LEFT, END_TILES, 0, 20, 4, 31, 34, 4, 20, 28},
    {SIDE_LEFT, END_TILES, 0, 28, 4, 31, 15, 3, 6, 36},
    {SIDE_LEFT, END_TILES, 0, 8, 2, 31, 1, 2, 2, 4},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 31, 9, 3, 4, 19},
    {SIDE_LEFT, END_TILES, 0, 20, 4, 31, 28, 3, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 33, 2, 6, 32},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 26, 2, 2, 30},
    {SIDE_LEFT, END_TILES, 0, 14, 4, 31, 11, 3, 22, 24},
    {SIDE_LEFT, END_TILES, 0, 22, 2, 31, 22, 2, 26, 8},
    {SIDE_LEFT, END_TILES, 0, 27, 4, 31, 30, 4, 20, 28},
    {SIDE_LEFT, END_TILES, 0, 9, 4, 31, 23, 3, 6, 36},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 29, 2, 6, 32},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 13, 2, 2, 30},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 4, 3, 22, 24},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 38, 2, 26, 8},
    {SIDE_RIGHT, END_TILES, 0, 23, 4, 31, 24, 4, 20, 28},
    {SIDE_RIGHT, END_TILES, 0, 17, 4, 31, 21, 3, 6, 36},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 5, 2, 2, 4},
    {SIDE_RIGHT, END_TILES, 0, 7, 4, 31, 14, 3, 4, 19},
    {SIDE_RIGHT, END_TILES, 0, 6, 4, 31, 8, 3, 26, 13},
    {SIDE_RIGHT, END_TILES, 0, 22, 2, 31, 33, 2, 6, 32},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 11, 2, 2, 30},
    {SIDE_RIGHT, END_TILES, 0, 10, 4, 31, 36, 3, 22, 24},
    {SIDE_RIGHT, END_TILES, 0, 27, 2, 31, 15, 2, 26, 8},
    {SIDE_RIGHT, END_TILES, 0, 5, 4, 31, 23, 4, 20, 28},
    {SIDE_RIGHT, END_TILES, 0, 9, 4, 31, 32, 3, 6, 36},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 16, 2, 2, 4},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 18, 3, 4, 19},
    {SIDE_RIGHT, END_TILES, 0, 19, 4, 31, 12, 3, 26, 13},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 2, 2, 6, 32},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 9, 2, 2, 30},
    {SIDE_RIGHT, END_TILES, 0, 15, 4, 31, 28, 3, 22, 24},
    {SIDE_RIGHT, END_TILES, 0, 8, 2, 31, 28, 2, 26, 8},
    {SIDE_RIGHT, END_TILES, 0, 24, 4, 31, 36, 4, 20, 28},
    {SIDE_RIGHT, END_TILES, 0, 18, 4, 31, 1, 3, 6, 36},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 40, 20, 164},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 40, 20, 164},
};

static const struct EndPatch sEnds264[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 3, 3, 0, 3},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 12, 12, 0, 12},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 6, 6, 44, 52},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 14, 3, 28, 14},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 29, 2, 8, 34},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 13, 2, 28, 28},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 4, 4, 24, 36},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 38, 2, 28, 2},
    {SIDE_RIGHT, END_TILES, 0, 23, 2, 31, 24, 2, 8, 34},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 21, 2, 28, 28},
    {SIDE_RIGHT, END_TILES, 0, 18, 4, 31, 5, 4, 24, 36},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 14, 2, 28, 2},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 1, 2, 8, 34},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 8, 2, 28, 28},
    {SIDE_RIGHT, END_TILES, 0, 22, 4, 31, 33, 4, 24, 36},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 11, 2, 28, 2},
    {SIDE_RIGHT, END_TILES, 0, 10, 2, 31, 36, 2, 8, 34},
    {SIDE_RIGHT, END_TILES, 0, 27, 2, 31, 15, 2, 28, 28},
    {SIDE_RIGHT, END_TILES, 0, 5, 4, 31, 23, 4, 24, 36},
    {SIDE_RIGHT, END_TILES, 0, 9, 2, 31, 32, 2, 28, 2},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 16, 2, 8, 34},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 18, 2, 28, 28},
    {SIDE_RIGHT, END_TILES, 0, 12, 4, 31, 2, 4, 24, 36},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 6, 2, 28, 2},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 5, 2, 8, 34},
    {SIDE_RIGHT, END_TILES, 0, 20, 2, 31, 30, 2, 28, 28},
    {SIDE_RIGHT, END_TILES, 0, 3, 4, 31, 30, 4, 24, 36},
    {SIDE_RIGHT, END_TILES, 0, 5, 2, 31, 35, 2, 28, 2},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 37, 2, 28, 28},
    {SIDE_LEFT, END_TILES, 0, 9, 4, 31, 35, 4, 24, 36},
    {SIDE_LEFT, END_TILES, 0, 27, 2, 31, 27, 2, 28, 2},
    {SIDE_LEFT, END_TILES, 0, 15, 2, 31, 29, 2, 8, 34},
    {SIDE_LEFT, END_TILES, 0, 29, 2, 31, 24, 2, 28, 28},
    {SIDE_LEFT, END_TILES, 0, 8, 4, 31, 25, 4, 24, 36},
    {SIDE_LEFT, END_TILES, 0, 23, 2, 31, 36, 2, 28, 2},
    {SIDE_LEFT, END_TILES, 0, 23, 2, 31, 24, 2, 8, 34},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 28, 2, 28, 28},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 3, 164, 68},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 24, 16, 164, 68},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 24, 16, 164, 68},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 24, 164, 68},
};

static const struct EndPatch sEnds269[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 20, 2, 2, 6},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 22, 2, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 24, 2, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 26, 2, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 28, 2, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 30, 2, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 32, 2, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 34, 2, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 36, 1, 2, 13},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 36, 4, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 17, 2, 2, 6},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 19, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 21, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 23, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 25, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 27, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 29, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 31, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 33, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 35, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 37, 2, 2, 8},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 39, 1, 2, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 0, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 4, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 8, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 12, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 16, 4, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 0, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 4, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 8, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 12, 4, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 16, 4, 2, 0},
};

static const struct EndPatch sEnds273[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 12, 2, 22, 6},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 14, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 16, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 18, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 20, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 22, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 24, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 26, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 28, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 30, 2, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 32, 1, 22, 13},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 30, 7, 28, 30},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 0, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 4, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 8, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 12, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 16, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 20, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 24, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 28, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 32, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 36, 4, 0, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 0, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 4, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 8, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 12, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 16, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 20, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 24, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 28, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 32, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 36, 4, 2, 2},
};

static const struct EndPatch sEnds284[] = {
    FLAT(SIDE_LEFT, 0, 120, 156),
    FLAT(SIDE_RIGHT, 0, 120, 156),
    {SIDE_TOP, END_TILES, 0, 0, 1, 4, 2, 1, 10, 3},
    {SIDE_TOP, END_TILES, 0, 0, 1, 4, 27, 1, 19, 3},
    {SIDE_TOP, END_TILES, 0, 0, 4, 4, 3, 5, 11, 0},
    {SIDE_TOP, END_TILES, 0, 0, 4, 4, 22, 5, 14, 0},
    {SIDE_TOP, END_TILES, 0, 0, 4, 4, 0, WHOLE, 0, 0},
    FLAT(SIDE_BOTTOM, 0, 120, 156),
};

static const struct EndPatch sEnds316[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 0, 40, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 0, 40, 26, 0},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 4, 0, 7, 4, 0},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 4, 0, 7, 4, 0},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 2, 7, 2, 5, 7},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 2, 7, 2, 5, 7},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 9, 3, 52, 76},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 9, 3, 52, 76},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 4, 12, 3, 0, 12},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 4, 12, 3, 0, 12},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 15, 25, 44, 228},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 15, 25, 44, 228},
};

static const struct EndPatch sEnds321[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 3, 6, 68, 12, 0, 68},
    {SIDE_LEFT, END_TILES, 0, 3, 3, 6, 68, 12, 0, 68},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 3, 6, 68, 12, 27, 68},
    {SIDE_RIGHT, END_TILES, 0, 3, 3, 6, 68, 12, 27, 68},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 68, 4, 4},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 68, 4, 4},
};

static const struct EndPatch sEnds323[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 3, 6, 46, 14, 0, 46},
    {SIDE_LEFT, END_TILES, 0, 3, 3, 6, 46, 14, 0, 46},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 3, 6, 46, 14, 27, 46},
    {SIDE_RIGHT, END_TILES, 0, 3, 3, 6, 46, 14, 27, 46},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 46, 4, 4},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 46, 4, 4},
};

static const struct EndPatch sEnds332[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 3, 6, 26, 14, 0, 26},
    {SIDE_LEFT, END_TILES, 0, 3, 3, 6, 26, 14, 0, 26},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 3, 6, 26, 14, 27, 26},
    {SIDE_RIGHT, END_TILES, 0, 3, 3, 6, 26, 14, 27, 26},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 26, 4, 4},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 26, 4, 4},
};

static const struct EndPatch sEnds396[] = {
    {SIDE_LEFT, END_FLAT, BG2, 0, 1, 1, 0, 17, 2, 2},
    {SIDE_LEFT, END_MIRROR, BG2 | BG3, 0, 30, 30, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_FLAT, BG2, 0, 1, 1, 0, 17, 2, 2},
    {SIDE_RIGHT, END_MIRROR, BG2 | BG3, 0, 30, 30, 0, WHOLE, 0, 0},
    FLAT(SIDE_TOP, BG2, 2, 2),
    {SIDE_TOP, END_TILES, BG3, 0, 1, 1, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_TILES, BG2, 0, 1, 1, 0, WHOLE, 0, 19},
    FLAT(SIDE_BOTTOM, BG3, 2, 158),
};

static const struct EndPatch sEnds415[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 0, 21, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 0, 21, 28, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 2, 4, 4, 0, 21, 24, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 21, 39, 0, 21},
    {SIDE_RIGHT, END_TILES, 0, 0, 8, 8, 21, 39, 22, 21},
};

static const struct EndPatch sEnds425[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 38, 6, 0, 38},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 55, 5, 2, 1},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 37, 4, 16, 9},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 46, 2, 19, 2},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 31, 2, 15, 10},
    {SIDE_LEFT, END_TILES, 0, 24, 2, 31, 37, 2, 4, 12},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 20, 1, 9, 2},
    {SIDE_LEFT, END_TILES, 0, 23, 2, 31, 57, 1, 6, 3},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 52, 2, 24, 46},
    {SIDE_LEFT, END_TILES, 0, 17, 4, 31, 37, 4, 2, 2},
    {SIDE_LEFT, END_TILES, 0, 29, 4, 31, 20, 4, 24, 4},
    {SIDE_LEFT, END_TILES, 0, 11, 2, 31, 32, 2, 19, 2},
    {SIDE_LEFT, END_TILES, 0, 11, 2, 31, 24, 2, 15, 10},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 35, 2, 4, 12},
    {SIDE_LEFT, END_TILES, 0, 26, 2, 31, 10, 1, 9, 2},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 44, 1, 6, 3},
    {SIDE_LEFT, END_TILES, 0, 15, 2, 31, 24, 2, 24, 46},
    {SIDE_LEFT, END_TILES, 0, 6, 4, 31, 9, 4, 2, 2},
    {SIDE_LEFT, END_TILES, 0, 20, 4, 31, 50, 4, 24, 4},
    {SIDE_LEFT, END_TILES, 0, 19, 2, 31, 12, 2, 19, 2},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 2, 2, 15, 10},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 5, 2, 4, 12},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 16, 1, 9, 2},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 2, 1, 6, 3},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 36, 2, 24, 46},
    {SIDE_LEFT, END_TILES, 0, 28, 4, 31, 48, 4, 2, 2},
    {SIDE_LEFT, END_TILES, 0, 27, 4, 31, 5, 4, 24, 4},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 31, 12, 2, 19, 2},
    {SIDE_LEFT, END_TILES, 0, 22, 2, 31, 24, 2, 15, 10},
    {SIDE_LEFT, END_TILES, 0, 12, 2, 31, 29, 2, 4, 12},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 32, 1, 9, 2},
    {SIDE_LEFT, END_TILES, 0, 13, 2, 31, 36, 1, 6, 3},
    {SIDE_LEFT, END_TILES, 0, 25, 2, 31, 32, 2, 24, 46},
    {SIDE_LEFT, END_TILES, 0, 7, 4, 31, 50, 4, 2, 2},
    {SIDE_LEFT, END_TILES, 0, 27, 4, 31, 15, 4, 24, 4},
    {SIDE_LEFT, END_TILES, 0, 24, 2, 31, 44, 2, 19, 2},
    {SIDE_LEFT, END_TILES, 0, 8, 2, 31, 41, 2, 15, 10},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 19, 2, 4, 12},
    {SIDE_LEFT, END_TILES, 0, 6, 2, 31, 23, 1, 9, 2},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 20, 1, 6, 3},
    {SIDE_LEFT, END_TILES, 0, 18, 2, 31, 56, 2, 24, 46},
    {SIDE_LEFT, END_TILES, 0, 18, 4, 31, 44, 4, 2, 2},
    {SIDE_LEFT, END_TILES, 0, 26, 4, 31, 26, 4, 24, 4},
    {SIDE_RIGHT, END_TILES, 0, 14, 2, 31, 21, 2, 19, 2},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 44, 2, 15, 10},
    {SIDE_RIGHT, END_TILES, 0, 15, 2, 31, 14, 2, 4, 12},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 53, 1, 9, 2},
    {SIDE_RIGHT, END_TILES, 0, 13, 2, 31, 49, 1, 6, 3},
    {SIDE_RIGHT, END_TILES, 0, 31, 2, 31, 2, 2, 24, 46},
    {SIDE_RIGHT, END_TILES, 0, 8, 4, 31, 27, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 23, 4, 31, 21, 4, 24, 4},
    {SIDE_RIGHT, END_TILES, 0, 5, 2, 31, 17, 2, 19, 2},
    {SIDE_RIGHT, END_TILES, 0, 11, 2, 31, 9, 2, 15, 10},
    {SIDE_RIGHT, END_TILES, 0, 19, 2, 31, 52, 2, 4, 12},
    {SIDE_RIGHT, END_TILES, 0, 3, 2, 31, 55, 1, 9, 2},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 31, 1, 6, 3},
    {SIDE_RIGHT, END_TILES, 0, 10, 2, 31, 45, 2, 24, 46},
    {SIDE_RIGHT, END_TILES, 0, 29, 4, 31, 23, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 3, 4, 31, 11, 4, 24, 4},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 31, 8, 2, 19, 2},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 33, 2, 15, 10},
    {SIDE_RIGHT, END_TILES, 0, 29, 2, 31, 14, 2, 4, 12},
    {SIDE_RIGHT, END_TILES, 0, 14, 2, 31, 5, 1, 9, 2},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 38, 1, 6, 3},
    {SIDE_RIGHT, END_TILES, 0, 26, 2, 31, 8, 2, 24, 46},
    {SIDE_RIGHT, END_TILES, 0, 20, 4, 31, 55, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 29, 4, 31, 37, 4, 24, 4},
    {SIDE_RIGHT, END_TILES, 0, 23, 2, 31, 17, 2, 19, 2},
    {SIDE_RIGHT, END_TILES, 0, 27, 2, 31, 28, 2, 15, 10},
    {SIDE_RIGHT, END_TILES, 0, 22, 2, 31, 4, 2, 4, 12},
    {SIDE_RIGHT, END_TILES, 0, 11, 2, 31, 56, 1, 9, 2},
    {SIDE_RIGHT, END_TILES, 0, 19, 2, 31, 23, 1, 6, 3},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 42, 2, 24, 46},
    {SIDE_RIGHT, END_TILES, 0, 5, 4, 31, 48, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 18, 4, 31, 9, 4, 24, 4},
    {SIDE_RIGHT, END_TILES, 0, 5, 2, 31, 1, 2, 19, 2},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 44, 2, 15, 10},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 31, 23, 2, 4, 12},
    {SIDE_RIGHT, END_TILES, 0, 19, 2, 31, 18, 1, 9, 2},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 14, 1, 6, 3},
    {SIDE_RIGHT, END_TILES, 0, 9, 2, 31, 22, 2, 24, 46},
    {SIDE_RIGHT, END_TILES, 0, 20, 4, 31, 47, 4, 2, 2},
    {SIDE_RIGHT, END_TILES, 0, 10, 4, 31, 40, 4, 24, 4},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 60, 108, 44},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 60, 108, 44},
};

static const struct EndPatch sEnds427[] = {
    FLAT(SIDE_LEFT, 0, 20, 89),
    FLAT(SIDE_RIGHT, 0, 236, 467),
};

static const struct EndPatch sEnds428[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 4, 0, 24, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 2, 2, 4, 0, 24, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 4, 0, 24, 28, 0},
    {SIDE_RIGHT, END_TILES, 0, 2, 2, 4, 0, 24, 28, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 24, 1, 0, 24},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 24, 1, 0, 24},
    {SIDE_LEFT, END_MIRROR, 0, 0, 3, 255, 26, 7, 0, 26},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 255, 35, 3, 28, 29},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 38, 2, 28, 38},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 25, 4, 1, 29},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 33, 4, 0, 33},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 38, 2, 0, 38},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 25, 15, 84, 316},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 25, 15, 84, 316},
};

static const struct EndPatch sEnds434[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 4, 0, 28, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 2, 2, 4, 0, 28, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 4, 0, 28, 28, 0},
    {SIDE_RIGHT, END_TILES, 0, 2, 2, 4, 0, 28, 28, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 28, 1, 0, 28},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 28, 1, 0, 28},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 30, 6, 0, 30},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 255, 37, 3, 2, 30},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 32, 4, 0, 30},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 37, 3, 2, 30},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 29, 11, 164, 316},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 29, 11, 164, 316},
};

static const struct EndPatch sEnds439[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 6, 6, 0, 17, 12, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 6, 6, 0, 17, 12, 0},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 17, 1, 100, 140},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 17, 1, 100, 140},
    {SIDE_LEFT, END_MIRROR, 0, 0, 1, 2, 22, 8, 0, 22},
    {SIDE_LEFT, END_TILES, 0, 1, 1, 2, 22, 8, 0, 22},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 1, 2, 22, 8, 29, 22},
    {SIDE_RIGHT, END_TILES, 0, 1, 1, 2, 22, 8, 29, 22},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 19, 3, 0, 19},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 18, 4, 28, 18},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 18, 4, 108, 172},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 18, 4, 108, 172},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 37, 1, 24, 33},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 36, 1, 27, 32},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 31, 1, 10, 19},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 31, 1, 18, 18},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 35, 1, 20, 32},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 31, 1, 24, 33},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 38, 1, 24, 33},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 34, 1, 27, 32},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 32, 1, 10, 19},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 32, 1, 18, 18},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 36, 1, 20, 32},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 32, 1, 24, 33},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 30, 10, 116, 268},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 30, 10, 116, 268},
};

static const struct EndPatch sEnds441[] = {
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 48, 1, 29, 48},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 49, 6, 28, 49},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 0, 3, 10, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 10, 7, 28, 2},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 18, 7, 0, 18},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 40, 6, 20, 6},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 255, 77, 3, 5, 13},
    {SIDE_LEFT, END_TILES, 0, 29, 2, 31, 28, 2, 10, 8},
    {SIDE_LEFT, END_TILES, 0, 13, 4, 31, 64, 4, 20, 8},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 51, 2, 26, 8},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 22, 2, 17, 10},
    {SIDE_LEFT, END_TILES, 0, 23, 4, 31, 25, 4, 8, 10},
    {SIDE_LEFT, END_TILES, 0, 25, 2, 31, 54, 1, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 30, 2, 20, 14},
    {SIDE_LEFT, END_TILES, 0, 8, 2, 31, 60, 1, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 16, 4, 31, 50, 4, 12, 68},
    {SIDE_LEFT, END_TILES, 0, 25, 2, 31, 36, 2, 18, 70},
    {SIDE_LEFT, END_TILES, 0, 15, 2, 31, 29, 1, 17, 69},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 45, 1, 21, 68},
    {SIDE_LEFT, END_TILES, 0, 18, 2, 31, 5, 2, 2, 6},
    {SIDE_LEFT, END_TILES, 0, 13, 2, 31, 31, 2, 17, 2},
    {SIDE_LEFT, END_TILES, 0, 31, 2, 31, 73, 1, 18, 4},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 55, 1, 11, 4},
    {SIDE_LEFT, END_TILES, 0, 27, 2, 31, 66, 1, 8, 5},
    {SIDE_LEFT, END_TILES, 0, 6, 2, 31, 38, 2, 10, 8},
    {SIDE_LEFT, END_TILES, 0, 6, 4, 31, 44, 4, 20, 8},
    {SIDE_LEFT, END_TILES, 0, 31, 2, 31, 65, 2, 26, 8},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 3, 2, 17, 10},
    {SIDE_LEFT, END_TILES, 0, 24, 4, 31, 39, 4, 8, 10},
    {SIDE_LEFT, END_TILES, 0, 26, 2, 31, 64, 1, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 31, 70, 2, 20, 14},
    {SIDE_LEFT, END_TILES, 0, 6, 2, 31, 20, 1, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 23, 4, 31, 59, 4, 12, 68},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 75, 2, 18, 70},
    {SIDE_LEFT, END_TILES, 0, 17, 2, 31, 19, 1, 17, 69},
    {SIDE_LEFT, END_TILES, 0, 31, 2, 31, 20, 1, 21, 68},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 69, 2, 2, 6},
    {SIDE_LEFT, END_TILES, 0, 15, 2, 31, 76, 2, 17, 2},
    {SIDE_LEFT, END_TILES, 0, 24, 2, 31, 73, 1, 18, 4},
    {SIDE_LEFT, END_TILES, 0, 18, 2, 31, 1, 1, 11, 4},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 7, 1, 8, 5},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 31, 47, 2, 10, 8},
    {SIDE_LEFT, END_TILES, 0, 27, 4, 31, 10, 4, 20, 8},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 31, 75, 2, 26, 8},
    {SIDE_LEFT, END_TILES, 0, 6, 2, 31, 67, 2, 17, 10},
    {SIDE_LEFT, END_TILES, 0, 7, 4, 31, 25, 4, 8, 10},
    {SIDE_LEFT, END_TILES, 0, 18, 2, 31, 36, 1, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 2, 2, 20, 14},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 30, 1, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 31, 7, 4, 12, 68},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 47, 2, 18, 70},
    {SIDE_LEFT, END_TILES, 0, 11, 2, 31, 41, 1, 17, 69},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 35, 1, 21, 68},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 13, 2, 2, 6},
    {SIDE_LEFT, END_TILES, 0, 15, 2, 31, 69, 2, 17, 2},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 76, 1, 18, 4},
    {SIDE_LEFT, END_TILES, 0, 12, 2, 31, 15, 1, 11, 4},
    {SIDE_LEFT, END_TILES, 0, 24, 2, 31, 2, 1, 8, 5},
    {SIDE_LEFT, END_TILES, 0, 19, 2, 31, 62, 2, 10, 8},
    {SIDE_LEFT, END_TILES, 0, 24, 4, 31, 15, 4, 20, 8},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 78, 2, 26, 8},
    {SIDE_LEFT, END_TILES, 0, 22, 2, 31, 66, 2, 17, 10},
    {SIDE_LEFT, END_TILES, 0, 20, 4, 31, 10, 4, 8, 10},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 62, 1, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 38, 2, 20, 14},
    {SIDE_LEFT, END_TILES, 0, 27, 2, 31, 79, 1, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 17, 4, 31, 56, 4, 12, 68},
    {SIDE_LEFT, END_TILES, 0, 7, 2, 31, 57, 2, 18, 70},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 80, 68, 20},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 0, 3, 12, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 255, 3, 7, 6, 1},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 11, 3, 1, 15},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 22, 3, 4, 0},
    {SIDE_RIGHT, END_TILES, 0, 10, 2, 31, 12, 2, 10, 8},
    {SIDE_RIGHT, END_TILES, 0, 15, 4, 31, 11, 4, 20, 8},
    {SIDE_RIGHT, END_TILES, 0, 20, 2, 31, 27, 2, 26, 8},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 8, 2, 17, 10},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 34, 4, 8, 10},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 22, 1, 18, 12},
    {SIDE_RIGHT, END_TILES, 0, 14, 2, 31, 30, 2, 20, 14},
    {SIDE_RIGHT, END_TILES, 0, 28, 2, 31, 42, 1, 26, 13},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 31, 9, 4, 12, 68},
    {SIDE_RIGHT, END_TILES, 0, 16, 2, 31, 25, 2, 18, 70},
    {SIDE_RIGHT, END_TILES, 0, 16, 2, 31, 1, 1, 17, 69},
    {SIDE_RIGHT, END_TILES, 0, 8, 2, 31, 46, 1, 21, 68},
    {SIDE_RIGHT, END_TILES, 0, 16, 2, 31, 41, 2, 2, 6},
    {SIDE_RIGHT, END_TILES, 0, 8, 2, 31, 38, 2, 17, 2},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 47, 1, 18, 4},
    {SIDE_RIGHT, END_TILES, 0, 8, 2, 31, 22, 1, 11, 4},
    {SIDE_RIGHT, END_TILES, 0, 31, 2, 31, 6, 1, 8, 5},
    {SIDE_RIGHT, END_TILES, 0, 22, 2, 31, 40, 2, 10, 8},
    {SIDE_RIGHT, END_TILES, 0, 23, 4, 31, 17, 4, 20, 8},
    {SIDE_RIGHT, END_TILES, 0, 13, 2, 31, 20, 2, 26, 8},
    {SIDE_RIGHT, END_TILES, 0, 15, 2, 31, 36, 2, 17, 10},
    {SIDE_RIGHT, END_TILES, 0, 20, 4, 31, 3, 4, 8, 10},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 30, 1, 18, 12},
    {SIDE_RIGHT, END_TILES, 0, 30, 2, 31, 3, 2, 20, 14},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 42, 1, 26, 13},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 31, 28, 4, 12, 68},
    {SIDE_RIGHT, END_TILES, 0, 26, 2, 31, 12, 2, 18, 70},
    {SIDE_RIGHT, END_TILES, 0, 31, 2, 31, 45, 1, 17, 69},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 33, 1, 21, 68},
    {SIDE_RIGHT, END_TILES, 0, 31, 2, 31, 19, 2, 2, 6},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 29, 2, 17, 2},
    {SIDE_RIGHT, END_TILES, 0, 9, 2, 31, 17, 1, 18, 4},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 47, 1, 11, 4},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 30, 1, 8, 5},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 45, 2, 10, 8},
    {SIDE_RIGHT, END_TILES, 0, 11, 4, 31, 4, 4, 20, 8},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 48, 68, 20},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 68, 5, 0, 20},
    {SIDE_RIGHT, END_TILES, 0, 11, 4, 31, 73, 4, 20, 8},
    {SIDE_RIGHT, END_TILES, 0, 3, 2, 31, 61, 2, 26, 8},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 31, 69, 2, 17, 10},
    {SIDE_RIGHT, END_TILES, 0, 11, 4, 31, 67, 4, 8, 10},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 31, 66, 1, 18, 12},
    {SIDE_RIGHT, END_TILES, 0, 3, 2, 31, 73, 2, 20, 14},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 75, 1, 26, 13},
    {SIDE_RIGHT, END_TILES, 0, 16, 4, 31, 56, 4, 12, 68},
    {SIDE_RIGHT, END_TILES, 0, 10, 2, 31, 62, 2, 18, 70},
    {SIDE_RIGHT, END_TILES, 0, 8, 2, 31, 59, 1, 17, 69},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 78, 1, 21, 68},
    {SIDE_RIGHT, END_TILES, 0, 24, 2, 31, 78, 2, 2, 6},
    {SIDE_RIGHT, END_TILES, 0, 22, 2, 31, 70, 2, 17, 2},
    {SIDE_RIGHT, END_TILES, 0, 26, 2, 31, 73, 1, 18, 4},
    {SIDE_RIGHT, END_TILES, 0, 15, 2, 31, 63, 1, 11, 4},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 31, 76, 1, 8, 5},
    {SIDE_RIGHT, END_TILES, 0, 26, 2, 31, 67, 2, 10, 8},
    {SIDE_RIGHT, END_TILES, 0, 23, 4, 31, 56, 4, 20, 8},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 55, 25, 68, 20},
};

static const struct EndPatch sEnds442[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 8, 0, 12, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 8, 0, 12, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 8, 0, 12, 26, 0},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 8, 0, 12, 26, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 12, 1, 0, 12},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 12, 1, 0, 12},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 22, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 22, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 40, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 40, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 58, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 58, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 76, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 76, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 94, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 94, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 112, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 112, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 130, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 130, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 148, 11, 0, 58},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 148, 11, 0, 58},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 15, 3, 24, 55},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 14, 1, 21, 176},
    {SIDE_LEFT, END_TILES, 0, 13, 2, 31, 19, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 29, 2, 31, 21, 1, 3, 106},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 19, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 22, 2, 31, 20, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 16, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 13, 2, 31, 20, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 24, 2, 31, 21, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 22, 2, 31, 18, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 31, 2, 31, 16, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 16, 2, 31, 13, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 20, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 37, 3, 2, 177},
    {SIDE_LEFT, END_TILES, 0, 23, 4, 31, 37, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 12, 2, 31, 39, 1, 21, 176},
    {SIDE_LEFT, END_TILES, 0, 25, 2, 31, 35, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 19, 2, 31, 36, 1, 3, 106},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 38, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 21, 4, 31, 34, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 39, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 3, 2, 31, 34, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 29, 2, 31, 34, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 13, 2, 31, 33, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 53, 6, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 56, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 18, 2, 31, 51, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 54, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 22, 4, 31, 53, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 31, 2, 31, 53, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 15, 2, 31, 53, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 11, 2, 31, 55, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 30, 2, 31, 54, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 22, 4, 31, 54, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 11, 2, 31, 52, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 71, 6, 26, 87},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 73, 1, 21, 176},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 71, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 73, 1, 3, 106},
    {SIDE_LEFT, END_TILES, 0, 7, 2, 31, 70, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 71, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 23, 2, 31, 75, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 27, 2, 31, 72, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 15, 2, 31, 75, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 16, 2, 31, 71, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 69, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 12, 2, 31, 93, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 87, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 10, 4, 31, 87, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 12, 2, 31, 91, 1, 21, 176},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 88, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 88, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 87, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 17, 4, 31, 89, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 29, 2, 31, 89, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 14, 2, 31, 92, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 109, 3, 2, 177},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 106, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 19, 2, 31, 109, 1, 3, 106},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 105, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 111, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 111, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 109, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 13, 2, 31, 107, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 29, 2, 31, 106, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 11, 2, 31, 110, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 109, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 125, 6, 26, 13},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 124, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 22, 4, 31, 126, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 7, 2, 31, 125, 1, 21, 176},
    {SIDE_LEFT, END_TILES, 0, 24, 2, 31, 123, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 127, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 20, 2, 31, 124, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 20, 4, 31, 128, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 128, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 27, 2, 31, 124, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 126, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 143, 6, 26, 87},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 142, 1, 3, 106},
    {SIDE_LEFT, END_TILES, 0, 26, 2, 31, 145, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 147, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 15, 2, 31, 147, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 20, 4, 31, 145, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 14, 2, 31, 146, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 145, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 19, 2, 31, 144, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 141, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 27, 4, 31, 144, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 169, 6, 26, 13},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 168, 6, 28, 168},
    {SIDE_LEFT, END_TILES, 0, 21, 4, 31, 175, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 13, 2, 31, 171, 1, 21, 176},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 31, 177, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 19, 2, 31, 169, 1, 3, 106},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 166, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 172, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 165, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 28, 4, 31, 167, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 7, 2, 31, 168, 1, 21, 176},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 31, 175, 1, 3, 34},
    {SIDE_LEFT, END_TILES, 0, 17, 2, 31, 178, 1, 3, 106},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 165, 1, 27, 166},
    {SIDE_LEFT, END_TILES, 0, 11, 2, 31, 178, 1, 24, 167},
    {SIDE_LEFT, END_TILES, 0, 16, 2, 31, 174, 1, 4, 170},
    {SIDE_LEFT, END_TILES, 0, 17, 4, 31, 171, 2, 22, 172},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 162, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 12, 4, 31, 174, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 163, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 19, 2, 31, 161, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 174, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 178, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 159, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 164, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 26, 4, 31, 163, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 27, 2, 31, 176, 1, 21, 176},
    {SIDE_RIGHT, END_TILES, 0, 23, 2, 31, 176, 1, 3, 34},
    {SIDE_RIGHT, END_TILES, 0, 22, 2, 31, 164, 1, 3, 106},
    {SIDE_RIGHT, END_TILES, 0, 8, 2, 31, 164, 1, 27, 166},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 159, 1, 24, 167},
    {SIDE_RIGHT, END_TILES, 0, 31, 2, 31, 169, 1, 4, 170},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 173, 2, 22, 172},
    {SIDE_RIGHT, END_TILES, 0, 9, 2, 31, 172, 1, 21, 176},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 13, 167, 20, 268},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 13, 167, 20, 268},
};

static const struct EndPatch sEnds443[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 8, 0, 14, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 8, 0, 14, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 8, 0, 14, 26, 0},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 8, 0, 14, 26, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 14, 1, 0, 14},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 14, 1, 0, 14},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 40, 7, 0, 40},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 47, 1, 4, 380},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 15, 7, 14, 27},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 255, 37, 4, 18, 23},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 29, 1, 16, 50},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 27, 2, 18, 24},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 17, 1, 16, 32},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 16, 2, 17, 38},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 39, 1, 16, 50},
    {SIDE_LEFT, END_TILES, 0, 29, 2, 31, 24, 2, 18, 24},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 16, 1, 16, 32},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 36, 2, 17, 38},
    {SIDE_LEFT, END_TILES, 0, 17, 2, 31, 31, 1, 16, 50},
    {SIDE_LEFT, END_TILES, 0, 24, 2, 31, 19, 2, 18, 24},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 25, 1, 16, 32},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 22, 2, 17, 38},
    {SIDE_LEFT, END_TILES, 0, 8, 2, 31, 19, 1, 16, 50},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 34, 2, 18, 24},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 20, 1, 16, 32},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 33, 2, 17, 38},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 15, 25, 124, 204},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 52, 2, 18, 24},
    {SIDE_LEFT, END_TILES, 0, 26, 2, 31, 52, 1, 16, 32},
    {SIDE_LEFT, END_TILES, 0, 15, 2, 31, 54, 2, 17, 38},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 49, 1, 16, 50},
    {SIDE_LEFT, END_TILES, 0, 23, 2, 31, 54, 2, 18, 24},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 59, 1, 16, 32},
    {SIDE_LEFT, END_TILES, 0, 22, 2, 31, 51, 2, 17, 38},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 48, 12, 124, 204},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 28, 3, 19, 24},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 35, 3, 1, 19},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 43, 5, 14, 27},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 255, 55, 4, 19, 23},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 45, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 29, 2, 18, 24},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 20, 1, 16, 32},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 54, 2, 17, 38},
    {SIDE_RIGHT, END_TILES, 0, 26, 2, 31, 23, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 23, 2, 31, 40, 2, 18, 24},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 37, 1, 16, 32},
    {SIDE_RIGHT, END_TILES, 0, 30, 2, 31, 23, 2, 17, 38},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 21, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 30, 2, 18, 24},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 17, 1, 16, 32},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 24, 2, 17, 38},
    {SIDE_RIGHT, END_TILES, 0, 22, 2, 31, 49, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 27, 2, 18, 24},
    {SIDE_RIGHT, END_TILES, 0, 26, 2, 31, 59, 1, 16, 32},
    {SIDE_RIGHT, END_TILES, 0, 16, 2, 31, 30, 2, 17, 38},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 55, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 10, 2, 31, 21, 2, 18, 24},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 29, 1, 16, 32},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 55, 2, 17, 38},
    {SIDE_RIGHT, END_TILES, 0, 19, 2, 31, 46, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 29, 2, 31, 32, 2, 18, 24},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 34, 1, 16, 32},
    {SIDE_RIGHT, END_TILES, 0, 27, 2, 31, 49, 2, 17, 38},
    {SIDE_RIGHT, END_TILES, 0, 31, 2, 31, 45, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 18, 2, 18, 24},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 25, 1, 16, 32},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 42, 2, 17, 38},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 58, 1, 16, 50},
    {SIDE_RIGHT, END_TILES, 0, 12, 2, 31, 47, 2, 18, 24},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 15, 45, 124, 204},
};

static const struct EndPatch sEnds446[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 0, 40, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 0, 40, 0, 0},
};

static const struct EndPatch sEnds450[] = {
    {SIDE_LEFT, END_MIRROR, BG1 | BG2, 0, 30, 30, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_MIRROR, BG1 | BG2, 0, 30, 30, 0, WHOLE, 0, 0},
    {SIDE_LEFT, END_TILES, BG3, 0, 1, 1, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_TILES, BG3, 0, 1, 1, 0, WHOLE, 0, 0},
    FLAT(SIDE_TOP, BG3, 4, 2),
    FLAT(SIDE_BOTTOM, BG3, 4, 157),
};

static const struct EndPatch sEnds452[] = {
    {SIDE_LEFT, END_TILES, BG3, 0, 1, 1, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_TILES, BG3, 0, 1, 1, 0, WHOLE, 0, 0},
    {SIDE_TOP, END_MIRROR, BG1 | BG2, 0, 20, 20, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_MIRROR, BG1 | BG2, 0, 20, 20, 0, WHOLE, 0, 0},
    FLAT(SIDE_TOP, BG3, 4, 2),
    FLAT(SIDE_BOTTOM, BG3, 4, 157),
};

static const struct EndPatch sEnds453[] = {
    {SIDE_TOP, END_TILES, BG1 | BG2 | BG3, 0, 1, 1, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_TILES, BG1 | BG2 | BG3, 0, 4, 4, 0, WHOLE, 0, 16},
};

static const struct EndPatch sEnds456[] = {
    {SIDE_TOP, END_MIRROR, 0, 0, 1, 255, 57, 6, 57, 0},
    {SIDE_TOP, END_MIRROR, 0, 0, 1, 255, 151, 6, 151, 0},
    {SIDE_TOP, END_MIRROR, 0, 0, 1, 255, 283, 6, 283, 0},
    {SIDE_TOP, END_MIRROR, 0, 0, 1, 255, 266, 6, 266, 0},
    {SIDE_TOP, END_TILES, 0, 1, 2, 2, 268, 2, 268, 1},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 0, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 20, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 40, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 60, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 80, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 100, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 120, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 140, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 160, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 180, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 200, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 220, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 240, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 260, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 280, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 300, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 320, 20, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 340, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 0, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 20, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 40, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 60, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 80, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 100, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 120, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 140, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 160, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 180, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 200, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 220, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 240, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 260, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 280, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 300, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 320, 20, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 20, 20, 340, 20, 0, 0},
};

static const struct FramePiece sFrame465[] = {
    {-6, 2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {-12, 8, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {-20, 4, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {-16, -2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {-24, 12, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {-4, 10, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {32, 6, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {38, 0, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {36, 12, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {44, 8, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {50, 2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {52, 12, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {-6, 22, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-14, 28, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-22, 20, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-10, 36, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-20, 34, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {34, 24, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {40, 32, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {48, 22, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {44, 38, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {52, 28, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-26, -4, 26, 20, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {-26, 16, 26, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 0, 14, 11},
    {-26, 18, 26, 26, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {30, -4, 26, 20, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {30, 16, 26, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 0, 14, 11},
    {30, 18, 26, 26, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {-26, 40, 48, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 2, 465},
    {2, -4, 24, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 8, 465},
    {26, -4, 10, 4, 10, 4, 0, 0, BG1 | BG2 | BG3, 16, 0, 11},
    {26, 40, 6, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 2, 465},
    {8, -4, 10, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 0, 8, 465},
    {-2, -4, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 2, 0, 11},
    {22, 40, 4, 4, 4, 2, 0, 0, BG1 | BG2 | BG3, 22, 38, 465},
    {22, -2, 4, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 6, 12, 466},
    {4, -4, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 26, 6, 465},
    {18, -2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 8, 0, 465},
    {2, -4, 2, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 0, 8, 465},
    {20, -2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 12, 0, 465},
};

static const struct FramePiece sFrame466[] = {
    {-6, 2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {-12, 8, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {-20, 4, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {-16, -2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {-24, 12, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {-4, 10, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {32, 6, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {38, 0, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {36, 12, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {44, 8, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {50, 2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 2, 465},
    {52, 12, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 4, 2, 501},
    {-6, 22, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-14, 28, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-22, 20, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-10, 36, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-20, 34, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {34, 24, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {40, 32, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {48, 22, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {44, 38, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {52, 28, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 22, 465},
    {-26, -4, 26, 20, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {-26, 16, 26, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 0, 14, 11},
    {-26, 18, 26, 26, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {30, -4, 26, 20, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {30, 16, 26, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 0, 14, 11},
    {30, 18, 26, 26, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {4, -4, 14, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 26, 4, 465},
    {8, 42, 26, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 2, 466},
    {-26, 40, 30, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 2, 466},
    {26, -4, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 16, 0, 11},
    {24, 40, 10, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 2, 466},
    {4, 40, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 4, 36, 466},
    {0, -4, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 2, 2, 11},
    {4, -4, 22, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 4, 465},
    {22, -4, 4, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 26, 4, 465},
    {18, 40, 4, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 26, 34, 465},
    {8, 40, 4, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 2, 466},
    {14, 40, 4, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 2, 466},
    {20, -2, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 22, 0, 465},
    {20, 40, 4, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 14, 38, 466},
    {10, -2, 10, 2, 10, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 466},
    {12, 40, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 26, 465},
};

static const struct EndPatch sEnds467[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 10, 10, 0, 25, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 10, 10, 0, 25, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 255, 25, 2, 10, 38},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 255, 27, 4, 8, 25},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 32, 1, 14, 22},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 31, 2, 8, 26},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 39, 1, 12, 27},
    {SIDE_LEFT, END_TILES, 0, 4, 2, 31, 35, 1, 8, 38},
    {SIDE_LEFT, END_TILES, 0, 27, 2, 31, 26, 1, 14, 22},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 26, 2, 8, 26},
    {SIDE_LEFT, END_TILES, 0, 17, 2, 31, 33, 1, 12, 27},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 30, 1, 8, 38},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 29, 1, 14, 22},
    {SIDE_LEFT, END_TILES, 0, 8, 2, 31, 27, 2, 8, 26},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 33, 1, 14, 22},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 37, 2, 8, 26},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 37, 1, 12, 27},
    {SIDE_RIGHT, END_TILES, 0, 29, 2, 31, 29, 1, 8, 38},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 27, 1, 14, 22},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 31, 2, 8, 26},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 33, 1, 12, 27},
    {SIDE_RIGHT, END_TILES, 0, 5, 2, 31, 28, 1, 8, 38},
    {SIDE_RIGHT, END_TILES, 0, 10, 2, 31, 35, 1, 14, 22},
    {SIDE_RIGHT, END_TILES, 0, 29, 2, 31, 26, 2, 8, 26},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 25, 15, 108, 196},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 25, 15, 108, 196},
};

static const struct FramePiece sFrame470[] = {
    {30, -4, 26, 48, 26, 2, 0, 0, BG1 | BG3, 22, 0, 92},
    {-26, -4, 26, 48, 26, 2, 0, 0, BG1 | BG3, 0, 0, 92},
    {0, -4, 30, 4, 30, 4, 0, 0, BG1 | BG3, 0, 0, 470},
    {6, 40, 12, 4, 12, 4, 0, 0, BG1 | BG3, 6, 32, 474},
    {24, 40, 6, 4, 6, 2, 0, 0, BG1 | BG3, 16, 0, 92},
    {18, 40, 6, 4, 6, 4, 0, 0, BG1 | BG3, 250, 6, 34},
    {-26, 40, 32, 4, 32, 2, 0, 0, BG1 | BG3, 0, 0, 92},
    {30, 0, 26, 40, 26, 40, 0, 0, BG2, 44, 0, 469},
    {-26, 0, 26, 40, 26, 40, 0, 0, BG2, 14, 2, 108},
};

static const struct FramePiece sFrame474[] = {
    {-26, -4, 22, 48, 22, 2, 0, 0, BG1 | BG3, 16, 34, 475},
    {34, 0, 22, 44, 22, 2, 0, 0, BG1 | BG3, 168, 6, 19},
    {38, -4, 18, 10, 18, 10, 0, 0, BG1 | BG3, 182, 2, 19},
    {22, -4, 16, 4, 16, 4, 0, 0, BG1 | BG3, 22, 2, 108},
    {32, 2, 2, 30, 2, 2, 0, 0, BG1 | BG3, 166, 6, 19},
    {-2, -4, 14, 4, 14, 4, 0, 0, BG1 | BG3, 192, 2, 34},
    {-26, 24, 24, 20, 24, 2, 0, 0, BG1 | BG3, 16, 34, 475},
    {2, 40, 10, 4, 10, 4, 0, 0, BG1 | BG3, 234, 4, 34},
    {30, 34, 4, 10, 4, 2, 0, 0, BG1 | BG3, 8, 22, 475},
    {12, -4, 10, 4, 10, 4, 0, 0, BG1 | BG3, 6, 0, 107},
    {-26, -4, 24, 16, 24, 2, 0, 0, BG1 | BG3, 16, 34, 475},
    {18, 40, 6, 4, 6, 4, 0, 0, BG1 | BG3, 54, 34, 104},
    {24, 40, 6, 4, 4, 4, 2, 0, BG1 | BG3, 26, 32, 11},
    {-10, 12, 10, 6, 10, 6, 0, 0, BG1 | BG3, 0, 8, 469},
    {30, -4, 4, 12, 4, 12, 0, 0, BG1 | BG3, 30, 2, 108},
    {-4, 28, 4, 10, 4, 10, 0, 0, BG1 | BG3, 0, 30, 475},
    {10, 40, 6, 4, 6, 4, 0, 0, BG1 | BG3, 2, 0, 470},
    {30, 28, 4, 6, 4, 6, 0, 0, BG1 | BG3, 258, 4, 34},
    {-2, 4, 2, 8, 2, 8, 0, 0, BG1 | BG3, 0, 20, 471},
    {-6, 40, 8, 4, 8, 4, 0, 0, BG1 | BG3, 32, 56, 104},
    {30, 10, 2, 8, 2, 2, 0, 0, BG1 | BG3, 164, 6, 19},
    {30, 24, 2, 6, 2, 6, 0, 0, BG1 | BG3, 22, 42, 106},
    {-2, 22, 2, 4, 2, 4, 0, 0, BG1 | BG3, 44, 30, 104},
    {-24, 0, 24, 4, 24, 4, 0, 0, BG1 | BG3, 120, 6, 19},
    {-8, 18, 8, 2, 8, 2, 0, 0, BG1 | BG3, 20, 16, 476},
    {-4, 20, 2, 16, 2, 16, 0, 0, BG1 | BG3, 22, 6, 104},
    {30, 16, 2, 6, 2, 6, 0, 0, BG1 | BG3, 24, 34, 104},
    {16, 40, 2, 4, 2, 4, 0, 0, BG1 | BG3, 242, 6, 34},
    {-4, 26, 4, 2, 4, 2, 0, 0, BG1 | BG3, 8, 36, 474},
    {30, 4, 2, 6, 2, 6, 0, 0, BG1 | BG3, 38, 26, 104},
    {-2, 18, 2, 4, 2, 4, 0, 0, BG1 | BG3, 26, 16, 476},
    {-10, 38, 10, 2, 10, 2, 0, 0, BG1 | BG3, 28, 54, 104},
    {30, 22, 2, 4, 2, 2, 0, 0, BG1 | BG3, 228, 8, 19},
    {-26, 0, 26, 40, 26, 40, 0, 0, BG2, 8, 2, 104},
    {34, 0, 22, 40, 22, 40, 0, 0, BG2, 138, 0, 29},
    {30, 18, 4, 22, 4, 22, 0, 0, BG2, 134, 18, 29},
    {30, 0, 4, 14, 4, 14, 0, 0, BG2, 40, 0, 99},
    {30, 14, 4, 18, 4, 18, 0, 0, BG2, 48, 42, 108},
};

static const struct FramePiece sFrame476[] = {
    {-26, -4, 22, 48, 22, 2, 0, 0, BG1 | BG3, 168, 4, 19},
    {34, -4, 22, 48, 22, 2, 0, 0, BG1 | BG3, 32, 6, 93},
    {8, -4, 22, 4, 22, 4, 0, 0, BG1 | BG3, 0, 8, 470},
    {30, -4, 4, 16, 4, 2, 0, 0, BG1 | BG3, 28, 6, 93},
    {-26, -4, 26, 14, 26, 2, 0, 0, BG1 | BG3, 168, 4, 19},
    {32, 24, 2, 20, 2, 20, 0, 0, BG1 | BG3, 28, 14, 105},
    {-18, 14, 18, 10, 18, 10, 0, 0, BG1 | BG3, 148, 10, 29},
    {-26, 34, 26, 10, 26, 2, 0, 0, BG1 | BG3, 168, 4, 19},
    {-26, -4, 34, 4, 34, 2, 0, 0, BG1 | BG3, 168, 4, 19},
    {22, 40, 8, 4, 8, 2, 0, 0, BG1 | BG3, 226, 8, 19},
    {-6, 28, 6, 6, 6, 6, 0, 0, BG1 | BG3, 20, 12, 108},
    {16, 40, 6, 4, 6, 4, 0, 0, BG1 | BG3, 4, 36, 475},
    {2, 40, 6, 4, 6, 4, 0, 0, BG1 | BG3, 40, 30, 104},
    {30, 20, 4, 8, 4, 8, 0, 0, BG1 | BG3, 12, 2, 109},
    {8, 40, 6, 4, 2, 4, 0, 0, BG1 | BG3, 46, 32, 475},
    {30, 34, 2, 10, 2, 10, 0, 0, BG1 | BG3, 28, 24, 106},
    {30, 16, 4, 4, 4, 4, 0, 0, BG1 | BG3, 8, 8, 471},
    {-4, 0, 4, 14, 4, 14, 0, 0, BG1 | BG3, 12, 0, 110},
    {30, 30, 2, 4, 2, 4, 0, 0, BG1 | BG3, 26, 20, 105},
    {32, 12, 2, 4, 2, 4, 0, 0, BG1 | BG3, 32, 0, 469},
    {0, 40, 2, 4, 2, 4, 0, 0, BG1 | BG3, 0, 28, 469},
    {30, 2, 2, 14, 2, 14, 0, 0, BG1 | BG3, 28, 8, 106},
    {-6, 24, 6, 2, 6, 2, 0, 0, BG1 | BG3, 0, 22, 471},
    {30, 28, 2, 2, 2, 2, 0, 0, BG1 | BG3, 30, 16, 469},
    {-10, 26, 8, 6, 8, 6, 0, 0, BG1 | BG3, 16, 10, 108},
    {8, 40, 8, 2, 2, 2, 0, 0, BG1 | BG3, 46, 32, 475},
    {-2, 24, 2, 4, 2, 4, 0, 0, BG1 | BG3, 4, 22, 471},
    {14, 42, 2, 2, 2, 2, 0, 0, BG1 | BG3, 10, 32, 474},
    {-26, 0, 26, 40, 26, 40, 0, 0, BG2, 14, 2, 108},
    {30, 2, 26, 38, 26, 38, 0, 0, BG2, 40, 2, 469},
    {32, 0, 24, 40, 24, 40, 0, 0, BG2, 42, 0, 469},
    {30, 0, 2, 2, 2, 2, 0, 0, BG2, 6, 2, 108},
};

static const struct EndPatch sEnds479[] = {
    {SIDE_TOP, END_MIRROR, BG1 | BG2, 0, 20, 20, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_MIRROR, BG1 | BG2, 0, 20, 20, 0, WHOLE, 0, 0},
    FLAT(SIDE_TOP, BG3, 2, 2),
    FLAT(SIDE_BOTTOM, BG3, 2, 2),
};

static const struct EndPatch sEnds482[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 18, 7, 0, 18},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 18, 7, 28, 18},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 10, 3, 22, 34},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 12, 3, 10, 6},
    {SIDE_LEFT, END_TILES, 0, 9, 4, 31, 7, 3, 20, 35},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 12, 2, 2, 36},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 2, 2, 14, 12},
    {SIDE_LEFT, END_TILES, 0, 21, 4, 31, 1, 4, 16, 26},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 9, 2, 26, 30},
    {SIDE_LEFT, END_TILES, 0, 14, 4, 31, 1, 3, 20, 35},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 15, 2, 2, 36},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 7, 2, 14, 12},
    {SIDE_LEFT, END_TILES, 0, 7, 4, 31, 2, 4, 16, 26},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 8, 3, 20, 35},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 7, 2, 2, 36},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 3, 2, 14, 12},
    {SIDE_RIGHT, END_TILES, 0, 22, 4, 31, 12, 4, 16, 26},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 13, 2, 26, 30},
    {SIDE_RIGHT, END_TILES, 0, 13, 4, 31, 14, 3, 20, 35},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 3, 2, 2, 36},
    {SIDE_RIGHT, END_TILES, 0, 7, 2, 31, 8, 2, 14, 12},
    {SIDE_RIGHT, END_TILES, 0, 3, 4, 31, 1, 4, 16, 26},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 18, 36, 132},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 18, 36, 132},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 29, 2, 2, 36},
    {SIDE_LEFT, END_TILES, 0, 26, 2, 31, 38, 2, 14, 12},
    {SIDE_LEFT, END_TILES, 0, 10, 4, 31, 32, 4, 16, 26},
    {SIDE_LEFT, END_TILES, 0, 13, 2, 31, 26, 2, 26, 30},
    {SIDE_LEFT, END_TILES, 0, 25, 4, 31, 28, 3, 20, 35},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 30, 2, 2, 36},
    {SIDE_LEFT, END_TILES, 0, 17, 2, 31, 33, 2, 14, 12},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 32, 2, 2, 36},
    {SIDE_RIGHT, END_TILES, 0, 28, 2, 31, 35, 2, 14, 12},
    {SIDE_RIGHT, END_TILES, 0, 10, 4, 31, 32, 4, 16, 26},
    {SIDE_RIGHT, END_TILES, 0, 18, 2, 31, 37, 2, 26, 30},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 31, 27, 3, 20, 35},
    {SIDE_RIGHT, END_TILES, 0, 23, 2, 31, 26, 2, 2, 36},
    {SIDE_RIGHT, END_TILES, 0, 19, 2, 31, 32, 2, 14, 12},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 25, 15, 36, 132},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 25, 15, 36, 132},
};

static const struct EndPatch sEnds483[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 18, 7, 0, 18},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 18, 7, 28, 18},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 9, 3, 20, 33},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 255, 12, 2, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 4, 3, 6, 26},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 6, 3, 20, 14},
    {SIDE_LEFT, END_TILES, 0, 9, 4, 31, 7, 3, 20, 34},
    {SIDE_LEFT, END_TILES, 0, 28, 4, 31, 6, 4, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 32, 2, 31, 2, 2, 22, 4},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 1, 2, 6, 30},
    {SIDE_LEFT, END_TILES, 0, 3, 2, 31, 9, 2, 26, 30},
    {SIDE_LEFT, END_TILES, 0, 14, 4, 31, 1, 3, 20, 34},
    {SIDE_LEFT, END_TILES, 0, 17, 4, 31, 8, 4, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 24, 2, 31, 4, 2, 22, 4},
    {SIDE_LEFT, END_TILES, 0, 29, 2, 31, 11, 2, 6, 30},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 8, 3, 20, 34},
    {SIDE_RIGHT, END_TILES, 0, 26, 4, 31, 12, 4, 18, 12},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 3, 2, 22, 4},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 4, 2, 6, 30},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 11, 2, 26, 30},
    {SIDE_RIGHT, END_TILES, 0, 6, 4, 31, 8, 3, 20, 34},
    {SIDE_RIGHT, END_TILES, 0, 5, 4, 31, 3, 4, 18, 12},
    {SIDE_RIGHT, END_TILES, 0, 8, 2, 31, 14, 2, 22, 4},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 7, 2, 6, 30},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 18, 36, 132},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 18, 36, 132},
    {SIDE_LEFT, END_TILES, 0, 3, 4, 31, 29, 4, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 26, 2, 31, 38, 2, 22, 4},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 32, 2, 6, 30},
    {SIDE_LEFT, END_TILES, 0, 13, 2, 31, 26, 2, 26, 30},
    {SIDE_LEFT, END_TILES, 0, 25, 4, 31, 28, 3, 20, 34},
    {SIDE_LEFT, END_TILES, 0, 5, 4, 31, 36, 4, 18, 12},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 36, 2, 22, 4},
    {SIDE_RIGHT, END_TILES, 0, 15, 4, 31, 35, 4, 18, 12},
    {SIDE_RIGHT, END_TILES, 0, 10, 2, 31, 32, 2, 22, 4},
    {SIDE_RIGHT, END_TILES, 0, 11, 2, 31, 36, 2, 6, 30},
    {SIDE_RIGHT, END_TILES, 0, 5, 2, 31, 34, 2, 26, 30},
    {SIDE_RIGHT, END_TILES, 0, 4, 4, 31, 27, 3, 20, 34},
    {SIDE_RIGHT, END_TILES, 0, 29, 4, 31, 34, 4, 18, 12},
    {SIDE_RIGHT, END_TILES, 0, 23, 2, 31, 26, 2, 22, 4},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 25, 15, 164, 228},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 25, 15, 164, 228},
};

static const struct FramePiece sFrame494[] = {
    {-26, -4, 26, 24, 10, 24, 0, 0, BG1 | BG3, 18, 0, 495},
    {30, -4, 26, 24, 10, 24, 0, 0, BG1 | BG3, 18, 0, 495},
    {-26, -4, 56, 4, 10, 4, 0, 0, BG1 | BG3, 18, 0, 495},
    {-26, 0, 26, 20, 10, 20, 0, 0, BG2, 18, 0, 495},
    {30, 0, 26, 20, 10, 20, 0, 0, BG2, 18, 0, 495},
    {-26, -4, 82, 4, 10, 4, 0, 0, BG2, 18, 0, 495},
    {-26, 20, 26, 24, 26, 24, 0, 0, BG1 | BG2 | BG3, 2, 12, 497},
    {30, 20, 26, 24, 26, 24, 0, 0, BG1 | BG2 | BG3, 2, 12, 497},
    {0, 40, 30, 4, 30, 4, 0, 0, BG1 | BG2 | BG3, 0, 36, 496},
};

static const struct FramePiece sFrame495[] = {
    {30, 18, 26, 26, 26, 26, 0, 0, BG1 | BG2 | BG3, 2, 8, 497},
    {-26, 18, 26, 26, 26, 26, 0, 0, BG1 | BG2 | BG3, 2, 8, 497},
    {-26, -4, 82, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 8, 0, 495},
    {38, 0, 18, 24, 10, 24, 4, 0, BG1 | BG2 | BG3, 20, 0, 495},
    {-26, 0, 16, 24, 16, 24, 0, 0, BG1 | BG2 | BG3, 14, 0, 495},
    {-16, 0, 16, 24, 16, 24, 0, 0, BG1 | BG2 | BG3, 14, 0, 495},
    {0, 40, 30, 4, 30, 4, 0, 0, BG1 | BG2 | BG3, 0, 32, 495},
    {30, 0, 6, 24, 6, 24, 0, 0, BG1 | BG2 | BG3, 0, 0, 495},
    {34, 4, 4, 20, 4, 20, 0, 0, BG1 | BG2 | BG3, 10, 0, 494},
    {30, -4, 8, 8, 2, 8, 0, 0, BG1 | BG2 | BG3, 8, 0, 495},
};

static const struct EndPatch sEnds496[] = {
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 2, 12, 26, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 0, 22, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 0, 22, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 28, 6, 0, 28},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 28, 6, 0, 28},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 22, 38, 4, 196},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 22, 38, 4, 196},
};

static const struct EndPatch sEnds497[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 0, 9, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 6, 255, 0, 9, 20, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 0, 12, 4, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 0, 12, 4, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 14, 6, 0, 14},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 14, 6, 0, 14},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 12, 28, 4, 108},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 12, 28, 4, 108},
};

static const struct FramePiece sFrame498[] = {
    {-26, 0, 26, 54, 4, 54, 0, 0, BG1 | BG2 | BG3, 26, 0, 498},
    {30, 0, 26, 54, 4, 54, 0, 0, BG1 | BG2 | BG3, 26, 0, 498},
    {-26, 4, 24, 56, 4, 4, 0, 0, BG1 | BG2 | BG3, 26, 4, 498},
    {32, 4, 24, 56, 4, 4, 2, 0, BG1 | BG2 | BG3, 26, 4, 498},
    {-2, 0, 2, 60, 2, 60, 0, 0, BG1 | BG2 | BG3, 26, 0, 498},
    {30, 0, 2, 60, 2, 60, 0, 0, BG1 | BG2 | BG3, 2, 0, 498},
};

static const struct FramePiece sFrame501[] = {
    {-26, 18, 24, 26, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {34, 18, 22, 26, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {-26, -4, 22, 20, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {36, -4, 20, 20, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {-26, -4, 62, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {30, 30, 4, 14, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {30, -4, 6, 12, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {20, 40, 10, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {8, 40, 8, 4, 8, 4, 0, 0, BG1 | BG2 | BG3, 0, 30, 501},
    {-26, -4, 26, 12, 2, 2, 0, 0, BG1 | BG2 | BG3, 0, 0, 501},
    {30, 12, 4, 8, 4, 8, 0, 0, BG1 | BG2 | BG3, 0, 10, 11},
    {30, 8, 6, 4, 6, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 465},
    {-4, 8, 4, 6, 4, 6, 0, 0, BG1 | BG2 | BG3, 24, 10, 465},
    {-26, 40, 30, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {30, 18, 4, 6, 4, 6, 0, 0, BG1 | BG2 | BG3, 0, 30, 11},
    {16, 40, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 24, 30, 501},
    {-4, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {30, 24, 4, 4, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {-26, 26, 26, 8, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {34, 12, 2, 6, 2, 6, 0, 0, BG1 | BG2 | BG3, 0, 10, 11},
    {6, 40, 2, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 28, 26, 465},
    {44, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {-24, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {-8, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {-2, 22, 2, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 26, 34, 11},
    {-12, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {52, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {-16, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {4, 40, 2, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 4, 36, 501},
    {48, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {-20, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {-26, 36, 26, 8, 2, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {38, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {-2, 18, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 20, 4, 465},
    {-4, 20, 4, 2, 4, 2, 0, 0, BG1 | BG2 | BG3, 26, 20, 501},
    {42, 10, 2, 8, 2, 8, 0, 0, BG1 | BG2 | BG3, 0, 8, 11},
    {30, 26, 2, 4, 2, 4, 0, 0, BG1 | BG2 | BG3, 10, 36, 501},
    {34, 14, 4, 4, 4, 4, 0, 0, BG1 | BG2 | BG3, 0, 12, 11},
    {32, 28, 2, 2, 2, 2, 0, 0, BG1 | BG2 | BG3, 2, 26, 11},
    {-2, 30, 2, 6, 2, 6, 0, 0, BG1 | BG2 | BG3, 26, 32, 11},
    {-26, 10, 2, 8, 2, 8, 0, 0, BG1 | BG2 | BG3, 0, 8, 11},
};

static const struct EndPatch sEnds503[] = {
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 14, 22, 26, 14},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 0, 3, 14, 36},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 2, 2, 14, 38},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 21, 3, 2, 33},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 23, 3, 2, 35},
    {SIDE_LEFT, END_TILES, 0, 9, 2, 31, 28, 2, 2, 10},
    {SIDE_LEFT, END_TILES, 0, 28, 2, 31, 24, 2, 8, 32},
    {SIDE_LEFT, END_TILES, 0, 29, 4, 31, 4, 3, 2, 34},
    {SIDE_LEFT, END_TILES, 0, 21, 2, 31, 2, 2, 26, 2},
    {SIDE_LEFT, END_TILES, 0, 3, 4, 31, 18, 4, 22, 4},
    {SIDE_LEFT, END_TILES, 0, 14, 2, 31, 2, 2, 18, 14},
    {SIDE_LEFT, END_TILES, 0, 5, 2, 31, 29, 2, 2, 10},
    {SIDE_LEFT, END_TILES, 0, 18, 2, 31, 8, 2, 8, 32},
    {SIDE_LEFT, END_TILES, 0, 10, 4, 31, 20, 3, 2, 34},
    {SIDE_LEFT, END_TILES, 0, 27, 2, 31, 27, 2, 26, 2},
    {SIDE_LEFT, END_TILES, 0, 20, 4, 31, 13, 4, 22, 4},
    {SIDE_LEFT, END_TILES, 0, 8, 2, 31, 7, 2, 18, 14},
    {SIDE_LEFT, END_TILES, 0, 10, 2, 31, 37, 2, 2, 10},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 35, 2, 8, 32},
    {SIDE_LEFT, END_TILES, 0, 28, 4, 31, 16, 3, 2, 34},
    {SIDE_LEFT, END_TILES, 0, 8, 2, 31, 2, 2, 26, 2},
    {SIDE_LEFT, END_TILES, 0, 3, 4, 31, 10, 4, 22, 4},
    {SIDE_LEFT, END_TILES, 0, 25, 2, 31, 1, 2, 18, 14},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 31, 10, 2, 2, 10},
    {SIDE_LEFT, END_TILES, 0, 20, 2, 31, 29, 2, 8, 32},
    {SIDE_LEFT, END_TILES, 0, 26, 4, 31, 34, 3, 2, 34},
    {SIDE_LEFT, END_FLAT, 0, 0, 1, 1, 0, 40, 36, 68},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 8, 2, 2, 10},
    {SIDE_RIGHT, END_TILES, 0, 32, 2, 31, 12, 2, 8, 32},
    {SIDE_RIGHT, END_TILES, 0, 25, 4, 31, 4, 3, 2, 34},
    {SIDE_RIGHT, END_TILES, 0, 17, 2, 31, 6, 2, 26, 2},
    {SIDE_RIGHT, END_TILES, 0, 7, 4, 31, 4, 4, 22, 4},
    {SIDE_RIGHT, END_TILES, 0, 21, 2, 31, 1, 2, 18, 14},
    {SIDE_RIGHT, END_TILES, 0, 6, 2, 31, 12, 2, 2, 10},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 0, 14, 36, 68},
    {SIDE_RIGHT, END_TILES, 0, 25, 2, 31, 38, 2, 2, 10},
    {SIDE_RIGHT, END_FLAT, 0, 0, 1, 1, 36, 4, 36, 68},
};

static const struct RoomEnds sRoomEnds[] = {
    FRAME(11, sFrame11),
    ENDS(12, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
    FADES(15, LEFT | RIGHT | TOP | BOTTOM, sEnds15),
    STACK(16, LEFT | RIGHT | TOP | BOTTOM, 4, sEnds16),
    BLACK(18, TOP | BOTTOM),
    ENDS(20, LEFT | RIGHT, sEnds20),
    ENDS(32, LEFT | RIGHT, sEnds32),
    FRAME(33, sFrame33),
    BLACK(51, LEFT),
    BLACK(58, RIGHT),
    BLACK(59, LEFT | RIGHT),
    BLACK(60, LEFT),
    BLACK(61, RIGHT),
    BLACK(62, LEFT),
    BLACK(64, LEFT),
    BLACK(92, LEFT | RIGHT | TOP | BOTTOM),
    FADES(93, TOP | BOTTOM, sEnds93),
    BLACK(95, LEFT | RIGHT | TOP | BOTTOM),
    FRAME(106, sFrame106),
    BLACK(114, RIGHT),
    BLACK(115, LEFT | RIGHT | TOP | BOTTOM),
    BLACK(134, LEFT | RIGHT),
    BLACK(137, LEFT),
    FRAME(138, sFrame138),
    ENDS(160, LEFT | RIGHT, sEnds160),
    BLACK(187, LEFT),
    BLACK(193, LEFT | RIGHT),
    FRAME(194, sFrame194),
    BLACK(200, LEFT | RIGHT | TOP | BOTTOM),
    ENDS(205, LEFT | RIGHT, sEnds205),
    ENDS(218, LEFT | RIGHT, sEnds160),
    BLACK(219, LEFT),
    ENDS(221, LEFT | RIGHT, sEnds160),
    ENDS(222, LEFT | RIGHT, sEnds160),
    ENDS(223, LEFT | RIGHT, sEnds160),
    ENDS(224, LEFT | RIGHT, sEnds160),
    BLACK(226, LEFT | RIGHT),
    ENDS(227, LEFT | RIGHT, sEnds160),
    ENDS(228, LEFT | RIGHT, sEnds160),
    ENDS(229, LEFT | RIGHT, sEnds160),
    ENDS(230, LEFT | RIGHT, sEnds160),
    ENDS(231, LEFT | RIGHT, sEnds160),
    ENDS(233, LEFT | RIGHT, sEnds233),
    BLACK(234, LEFT),
    ENDS(236, LEFT | RIGHT, sEnds160),
    ENDS(238, LEFT | RIGHT, sEnds160),
    ENDS(239, LEFT | RIGHT, sEnds160),
    ENDS(240, LEFT | RIGHT, sEnds160),
    ENDS(241, LEFT | RIGHT, sEnds160),
    ENDS(242, LEFT | RIGHT, sEnds242),
    BLACK(252, LEFT | RIGHT),
    BLACK(258, LEFT | RIGHT),
    BLACK(260, LEFT | RIGHT),
    ENDS(264, LEFT | RIGHT, sEnds264),
    ENDS(267, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
    ENDS(269, LEFT | RIGHT, sEnds269),
    ENDS(273, LEFT | RIGHT, sEnds273),
    ENDS(276, LEFT | RIGHT, sEnds160),
    ENDS(278, LEFT | RIGHT, sEnds160),
    ENDS(281, LEFT | RIGHT, sEnds160),
    BLACK(282, LEFT | RIGHT),
    ENDS(284, LEFT | RIGHT | TOP | BOTTOM, sEnds284),
    ENDS(299, LEFT | RIGHT, sEnds160),
    BLACK(300, LEFT),
    ENDS(301, LEFT | RIGHT, sEnds160),
    BLACK(304, LEFT | RIGHT),
    BLACK(306, LEFT | RIGHT),
    BLACK(314, LEFT | RIGHT),
    ENDS(316, LEFT | RIGHT, sEnds316),
    ENDS(320, LEFT | RIGHT, sEnds160),
    ENDS(321, LEFT | RIGHT, sEnds321),
    ENDS(323, LEFT | RIGHT, sEnds323),
    BLACK(326, RIGHT),
    BLACK(327, LEFT | RIGHT),
    ENDS(332, LEFT | RIGHT, sEnds332),
    BLACK(339, LEFT | RIGHT),
    BLACK(341, RIGHT),
    BLACK(344, LEFT | RIGHT),
    BLACK(345, LEFT | RIGHT),
    BLACK(346, LEFT | RIGHT),
    BLACK(347, LEFT | RIGHT),
    BLACK(348, LEFT | RIGHT),
    BLACK(350, LEFT | RIGHT),
    BLACK(353, LEFT | RIGHT),
    BLACK(354, LEFT | RIGHT),
    BLACK(355, LEFT | RIGHT),
    BLACK(356, LEFT),
    BLACK(357, LEFT | RIGHT),
    BLACK(358, LEFT),
    BLACK(360, LEFT | RIGHT),
    BLACK(361, LEFT | RIGHT),
    BLACK(362, LEFT | RIGHT),
    BLACK(363, LEFT | RIGHT),
    BLACK(367, RIGHT),
    BLACK(370, LEFT | RIGHT),
    BLACK(371, LEFT | RIGHT),
    BLACK(375, LEFT | RIGHT),
    BLACK(376, LEFT | RIGHT),
    ENDS(379, LEFT | RIGHT, sEnds160),
    ENDS(380, LEFT | RIGHT, sEnds160),
    BLACK(381, LEFT),
    ENDS(382, LEFT | RIGHT, sEnds160),
    ENDS(383, LEFT | RIGHT, sEnds160),
    ENDS(384, LEFT | RIGHT, sEnds160),
    ENDS(386, LEFT | RIGHT, sEnds160),
    ENDS(387, LEFT | RIGHT, sEnds160),
    BLACK(389, LEFT | RIGHT),
    BLACK(392, LEFT | RIGHT),
    BLACK(393, LEFT | RIGHT),
    BLACK(394, LEFT),
    ENDS(395, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
    ENDS(396, LEFT | RIGHT | TOP | BOTTOM, sEnds396),
    BLACK(400, LEFT | RIGHT),
    ENDS(415, LEFT | RIGHT, sEnds415),
    ENDS(425, LEFT | RIGHT, sEnds425),
    BLACK(426, LEFT | RIGHT),
    ENDS(427, LEFT | RIGHT, sEnds427),
    ENDS(428, LEFT | RIGHT, sEnds428),
    ENDS(429, LEFT | RIGHT, sEnds160),
    BLACK(430, LEFT | RIGHT),
    ENDS(434, LEFT | RIGHT, sEnds434),
    ENDS(439, LEFT | RIGHT, sEnds439),
    ENDS(440, LEFT | RIGHT, sEnds434),
    ENDS(441, LEFT | RIGHT, sEnds441),
    ENDS(442, LEFT | RIGHT, sEnds442),
    ENDS(443, LEFT | RIGHT, sEnds443),
    ENDS(446, LEFT | RIGHT, sEnds446),
    ENDS(448, LEFT | RIGHT, sEnds446),
    ENDS(450, LEFT | RIGHT | TOP | BOTTOM, sEnds450),
    ENDS(451, LEFT | RIGHT | TOP | BOTTOM, sEnds450),
    ENDS(452, LEFT | RIGHT | TOP | BOTTOM, sEnds452),
    ENDS(453, TOP | BOTTOM, sEnds453),
    ENDS(456, TOP | BOTTOM, sEnds456),
    FRAME(465, sFrame465),
    FRAME(466, sFrame466),
    ENDS(467, LEFT | RIGHT, sEnds467),
    FRAME(470, sFrame470),
    FRAME(474, sFrame474),
    FRAME(476, sFrame476),
    FRAME(477, sFrame474),
    ENDS(479, TOP | BOTTOM, sEnds479),
    ENDS(482, LEFT | RIGHT, sEnds482),
    ENDS(483, LEFT | RIGHT, sEnds483),
    ENDS(485, LEFT | RIGHT, sEnds160),
    ENDS(486, LEFT | RIGHT, sEnds160),
    ENDS(487, LEFT | RIGHT, sEnds160),
    ENDS(488, LEFT | RIGHT, sEnds160),
    FRAME(494, sFrame494),
    FRAME(495, sFrame495),
    ENDS(496, LEFT | RIGHT, sEnds496),
    ENDS(497, LEFT | RIGHT, sEnds497),
    FRAME(498, sFrame498),
    FRAME(501, sFrame501),
    ENDS(503, LEFT | RIGHT, sEnds503),
    ENDS(504, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
};

const struct RoomEnds *room_ends_find(u32 room)
{
    u32 from = 0;
    u32 to = ARRAY_COUNT(sRoomEnds);

    while (from < to)
    {
        u32 middle = (from + to) / 2;

        if (sRoomEnds[middle].room == room)
            return &sRoomEnds[middle];
        if (sRoomEnds[middle].room < room)
            from = middle + 1;
        else
            to = middle;
    }
    return NULL;
}

static s32 clamp_cell(s32 at, s32 size)
{
    return (at < 0 ? 0 : at >= size ? size - 1 : at) / END_CELL;
}

static s32 floor_to_cell(s32 at)
{
    return at >= 0 ? at / END_CELL : -((END_CELL - 1 - at) / END_CELL);
}

static bool32 reaches(const struct EndPatch *patch, s32 out)
{
    return out >= patch->out && (out - patch->out) % patch->period < patch->depth;
}

static bool32 lies_at(const struct EndPatch *patch, s32 along)
{
    return along >= patch->along && along < patch->along + patch->length;
}

void room_ends_choose(const struct RoomEnds *ends, struct EndLayer *layer, s32 y, s32 height)
{
    enum Side sideY = y < 0 ? SIDE_TOP : SIDE_BOTTOM;
    s32 out = (y < 0 ? -1 - y : y - height) / END_CELL;
    bool32 isBeyond = y < 0 || y >= height;
    s32 row = clamp_cell(y, height);
    u32 i;

    for (i = 0; i < SIDES; i++)
        layer->chosenCount[i] = 0;
    for (i = 0; i < ends->count; i++)
    {
        const struct EndPatch *patch = &ends->patches[i];
        bool32 mayShow = patch->side < SIDE_TOP ? lies_at(patch, row) : isBeyond && patch->side == sideY && reaches(patch, out);

        if (mayShow && (patch->layers != 0 ? patch->layers >> layer->bg & 1 : layer->width == 0) &&
            layer->chosenCount[patch->side] < END_CHOSEN_MAX)
            layer->chosen[patch->side][layer->chosenCount[patch->side]++] = patch;
    }

    row = floor_to_cell(layer->width != 0 ? layer->y : y);
    layer->pieceCount = 0;
    for (i = 0; i < ends->pieceCount && layer->pieceCount < END_PIECES_MAX; i++)
    {
        const struct FramePiece *piece = &ends->pieces[i];

        if (piece->layers >> layer->bg & 1 && row >= piece->y && row < piece->y + piece->height)
            layer->pieces[layer->pieceCount++] = piece;
    }
}

/* out, along, alongLayer: in cells. alongLayer is for the patches of single layers. */
static const struct EndPatch *find_patch(const struct EndLayer *layer, enum Side side, s32 along, s32 alongLayer, s32 out)
{
    u32 behind = layer->behind;
    u32 i;

    for (i = 0; i < layer->chosenCount[side]; i++)
    {
        const struct EndPatch *patch = layer->chosen[side][i];

        if ((side < SIDE_TOP ? reaches(patch, out) : lies_at(patch, patch->layers != 0 ? alongLayer : along)) && behind-- == 0)
            return patch;
    }
    return NULL;
}

static s32 from_patch(const struct EndPatch *patch, s32 from, s32 beyond, bool32 isBackwards)
{
    s32 at = (beyond - patch->out * END_CELL) % (patch->period * END_CELL);

    return from * END_CELL + (isBackwards ? patch->depth * END_CELL - 1 - at : at);
}

static void set_flat(const struct EndPatch *patch, const struct EndLayer *layer, struct EndSource *source)
{
    source->isFlat = TRUE;
    source->x = patch->fromX - (patch->layers != 0 ? layer->shift : 0);
    source->y = patch->fromY;
    source->stepY = 0;
}

static u32 count_to_cell_end(s32 x, bool32 isMirrored)
{
    s32 at = x & (END_CELL - 1);

    return isMirrored ? at + 1 : END_CELL - at;
}

/* x, y: where source is, in the room or in a layer that repeats */
static void look_up_piece(const struct EndLayer *layer, s32 x, s32 y, struct EndSource *source)
{
    s32 column = floor_to_cell(x);
    s32 row = floor_to_cell(y);
    u32 i;

    for (i = 0; i < layer->pieceCount; i++)
    {
        const struct FramePiece *piece = layer->pieces[i];

        if (column < piece->x || column >= piece->x + piece->width)
            continue;
        source->piece = piece;
        source->x = x + (piece->fromX + (column - piece->x + piece->phaseX) % piece->periodX - column) * END_CELL;
        source->y = y + (piece->fromY + (row - piece->y + piece->phaseY) % piece->periodY - row) * END_CELL;
        return;
    }
}

void room_ends_look_up(const struct RoomEnds *ends, const struct EndLayer *layer, s32 x, s32 y, s32 width, s32 height,
                       struct EndSource *source)
{
    bool32 isBeside = x < 0 || x >= width;
    bool32 goesOn = layer->width != 0 && layer->behind == 0;
    const struct EndPatch *patch;
    s32 beyond;

    source->piece = NULL;
    source->isShown = TRUE;
    source->isFlat = FALSE;
    source->isMirrored = FALSE;
    source->stepY = 1;
    source->count = x < 0 ? count_to_cell_end(x, FALSE) : x >= width ? count_to_cell_end(x - width, FALSE) : (u32)(width - x);

    if (!isBeside && y >= 0 && y < height && layer->behind != 0)
    {
        source->isShown = FALSE;
        return;
    }

    if (ends->pieceCount != 0 && (isBeside || y < 0 || y >= height))
    {
        s32 inLayer = goesOn ? x + layer->shift : x;

        source->x = x;
        source->y = y;
        source->count = END_CELL - (inLayer & (END_CELL - 1));
        if (!goesOn || isBeside)
            look_up_piece(layer, inLayer, goesOn ? layer->y : y, source);
        source->isShown = goesOn || source->piece != NULL;
        return;
    }

    if (isBeside)
    {
        enum Side side = x < 0 ? SIDE_LEFT : SIDE_RIGHT;
        s32 row = clamp_cell(y, height);

        if (!(ends->sides >> side & 1))
        {
            source->x = x;
            source->y = y;
            return;
        }
        beyond = x < 0 ? -1 - x : x - width;
        patch = find_patch(layer, side, row, row, beyond / END_CELL);
        source->isShown = patch != NULL || goesOn;
        if (!source->isShown)
            return;
        if (patch != NULL && patch->kind == END_FLAT)
        {
            set_flat(patch, layer, source);
            return;
        }
        if (patch != NULL)
        {
            source->isMirrored = patch->kind == END_MIRROR;
            x = from_patch(patch, patch->fromX, beyond, (x < 0) != source->isMirrored);
            if (y >= 0 && y < height)
                y += (patch->fromY - patch->along) * END_CELL;
        }
    }

    if (y < 0 || y >= height)
    {
        enum Side side = y < 0 ? SIDE_TOP : SIDE_BOTTOM;

        if (ends->sides >> side & 1)
        {
            s32 inLayer = x + layer->shift;
            u32 count = count_to_cell_end(x, source->isMirrored);

            if (count > count_to_cell_end(inLayer, source->isMirrored))
                count = count_to_cell_end(inLayer, source->isMirrored);
            if (source->count > count)
                source->count = count;
            if (layer->width != 0)
                inLayer = (inLayer % layer->width + layer->width) % layer->width;
            beyond = y < 0 ? -1 - y : y - height;
            patch = find_patch(layer, side, clamp_cell(x, width), inLayer < 0 ? 0 : inLayer / END_CELL, beyond / END_CELL);
            source->isShown = patch != NULL || goesOn;
            if (!source->isShown)
                return;
            if (patch != NULL && patch->kind == END_FLAT)
            {
                set_flat(patch, layer, source);
                return;
            }
            if (patch != NULL)
            {
                x += (patch->fromX - patch->along) * END_CELL;
                y = patch->kind == END_STRETCH ? patch->fromY
                                               : from_patch(patch, patch->fromY, beyond, (y < 0) != (patch->kind == END_MIRROR));
                source->stepY = patch->kind == END_STRETCH ? 0 : patch->kind == END_MIRROR ? -1 : 1;
            }
        }
    }
    source->x = x;
    source->y = y;
}
