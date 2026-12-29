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
#define BLACK(room, sides)              {room, sides, 0, 0, 0, NULL}
#define ENDS(room, sides, patches)      {room, sides, 0, 1, ARRAY_COUNT(patches), patches}
#define FADES(room, sides, patches)     {room, sides, sides, 1, ARRAY_COUNT(patches), patches}
#define STACK(room, sides, n, patches)  {room, sides, 0, n, ARRAY_COUNT(patches), patches}

static const struct EndPatch sEnds2[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 60, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 60, 0, 0},
};

static const struct EndPatch sEnds10[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 0, 1, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 1, 1, 18, 2, 0, 18},
    FLAT(SIDE_LEFT, 0, 2, 20),
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 0, 1, 29, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 1, 1, 18, 2, 29, 18},
    FLAT(SIDE_RIGHT, 0, 2, 20),
    FLAT(SIDE_TOP, 0, 23, 2),
    {SIDE_BOTTOM, END_STRETCH, BG1, 0, 1, 1, 0, WHOLE, 0, 159},
    FLAT(SIDE_BOTTOM, 0, 50, 155),
};

static const struct EndPatch sEnds11[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 40, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 40, 0, 0},
};

static const struct EndPatch sEnds12[] = {
    FLAT(SIDE_LEFT, 0, 0, 0),
    FLAT(SIDE_RIGHT, 0, 0, 0),
    FLAT(SIDE_TOP, 0, 0, 0),
    FLAT(SIDE_BOTTOM, 0, 0, 0),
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

static const struct EndPatch sEnds18[] = {
    FLAT(SIDE_TOP, BG2, 100, 2),
    FLAT(SIDE_BOTTOM, BG2, 100, 158),
    FLAT(SIDE_TOP, BG1, 2, 2),
    FLAT(SIDE_BOTTOM, BG1, 2, 2),
    FLAT(SIDE_TOP, 0, 2, 2),
    FLAT(SIDE_BOTTOM, 0, 2, 2),
};

static const struct EndPatch sEnds20[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 100, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 100, 0, 0},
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

static const struct EndPatch sEnds56[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 18, 4, 0, 18},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 22, 4, 28, 22},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 255, 26, 6, 26, 26},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 32, 8, 0, 32},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 0, 14, 0, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 4, 14, 4, 0, 14},
    {SIDE_LEFT, END_MIRROR, 0, 2, 4, 4, 18, 4, 2, 18},
    {SIDE_LEFT, END_TILES, 0, 2, 4, 4, 22, 4, 24, 22},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 4, 26, 6, 22, 26},
    {SIDE_LEFT, END_MIRROR, 0, 4, 4, 4, 32, 8, 4, 32},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 6, 40, 32, 0, 40},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 4, 72, 8, 0, 72},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 16, 24, 0, 16},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 72, 2, 2, 72},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 4, 0, 16, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 2, 2, 4, 0, 16, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 2, 4, 4, 16, 2, 0, 16},
    {SIDE_RIGHT, END_TILES, 0, 2, 4, 4, 18, 22, 2, 18},
    {SIDE_RIGHT, END_TILES, 0, 0, 6, 6, 40, 32, 0, 40},
    {SIDE_RIGHT, END_MIRROR, 0, 2, 2, 4, 72, 2, 0, 72},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 4, 72, 2, 0, 72},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 4, 74, 6, 0, 74},
    {SIDE_RIGHT, END_TILES, 0, 2, 2, 4, 74, 6, 0, 74},
};

static const struct EndPatch sEnds91[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 6, 255, 0, 2, 2, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 2, 6, 0, 2},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 12, 4, 0, 12},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 255, 16, 2, 0, 16},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 255, 22, 2, 0, 22},
    {SIDE_LEFT, END_MIRROR, 0, 6, 2, 30, 0, 2, 28, 0},
    {SIDE_LEFT, END_TILES, 0, 8, 28, 30, 0, 2, 2, 0},
    {SIDE_LEFT, END_MIRROR, 0, 4, 4, 30, 2, 6, 26, 2},
    {SIDE_LEFT, END_TILES, 0, 8, 26, 30, 2, 6, 4, 2},
    {SIDE_LEFT, END_MIRROR, 0, 0, 8, 30, 8, 4, 22, 8},
    {SIDE_LEFT, END_TILES, 0, 8, 22, 30, 8, 4, 8, 8},
    {SIDE_LEFT, END_MIRROR, 0, 4, 4, 30, 12, 4, 26, 12},
    {SIDE_LEFT, END_TILES, 0, 8, 26, 30, 12, 4, 4, 12},
    {SIDE_LEFT, END_MIRROR, 0, 6, 24, 30, 16, 2, 6, 16},
    {SIDE_LEFT, END_TILES, 0, 30, 6, 30, 16, 2, 24, 16},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 18, 4, 0, 18},
    {SIDE_LEFT, END_MIRROR, 0, 6, 24, 30, 22, 2, 6, 22},
    {SIDE_LEFT, END_TILES, 0, 30, 6, 30, 22, 2, 24, 22},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 24, 4, 0, 24},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 28, 32, 0, 28},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 6, 255, 4, 4, 22, 4},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 6, 255, 12, 4, 22, 12},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 255, 16, 2, 12, 16},
    {SIDE_RIGHT, END_TILES, 0, 0, 6, 255, 22, 2, 20, 22},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 10, 30, 0, 4, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 10, 20, 30, 0, 4, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 6, 4, 30, 4, 4, 0, 4},
    {SIDE_RIGHT, END_TILES, 0, 10, 26, 30, 4, 4, 0, 4},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 30, 8, 4, 0, 8},
    {SIDE_RIGHT, END_TILES, 0, 2, 28, 30, 8, 4, 0, 8},
    {SIDE_RIGHT, END_MIRROR, 0, 6, 24, 30, 12, 4, 0, 12},
    {SIDE_RIGHT, END_TILES, 0, 30, 6, 30, 12, 4, 0, 12},
    {SIDE_RIGHT, END_MIRROR, 0, 4, 26, 30, 16, 2, 0, 16},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 30, 16, 2, 0, 16},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 18, 4, 0, 18},
    {SIDE_RIGHT, END_MIRROR, 0, 6, 24, 30, 22, 2, 0, 22},
    {SIDE_RIGHT, END_TILES, 0, 30, 6, 30, 22, 2, 0, 22},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 24, 4, 0, 24},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 28, 32, 0, 28},
};

static const struct EndPatch sEnds92[] = {
    {SIDE_TOP, END_MIRROR, BG2, 0, 1, 255, 18, 4, 18, 0},
    {SIDE_TOP, END_MIRROR, BG2, 0, 1, 255, 41, 4, 41, 0},
    FLAT(SIDE_TOP, BG1 | BG2 | BG3, 2, 2),
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 0, 10, 20, 158},
    {SIDE_BOTTOM, END_MIRROR, BG1, 0, 1, 255, 11, 3, 11, 19},
    {SIDE_BOTTOM, END_TILES, BG1, 1, 1, 1, 11, 3, 11, 18},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 10, 1, 2, 2},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 14, 1, 2, 2},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 15, 10, 140, 158},
    {SIDE_BOTTOM, END_MIRROR, BG1, 0, 1, 255, 26, 3, 26, 19},
    {SIDE_BOTTOM, END_TILES, BG1, 1, 1, 1, 26, 3, 26, 18},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 25, 1, 2, 2},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 29, 1, 2, 2},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 30, 10, 260, 158},
    {SIDE_BOTTOM, END_MIRROR, BG1, 0, 1, 255, 41, 3, 41, 19},
    {SIDE_BOTTOM, END_TILES, BG1, 1, 1, 1, 41, 3, 41, 18},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 40, 1, 2, 2},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 44, 1, 2, 2},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 45, 10, 380, 158},
    {SIDE_BOTTOM, END_MIRROR, BG1, 0, 1, 255, 56, 3, 56, 19},
    {SIDE_BOTTOM, END_TILES, BG1, 1, 1, 1, 56, 3, 56, 18},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 55, 1, 2, 2},
    {SIDE_BOTTOM, END_FLAT, BG1, 0, 1, 1, 59, 1, 2, 2},
    FLAT(SIDE_BOTTOM, BG2, 36, 84),
    FLAT(SIDE_BOTTOM, BG3, 2, 2),
    FLAT(SIDE_LEFT, BG3, 2, 2),
    FLAT(SIDE_RIGHT, BG3, 2, 2),
};

static const struct EndPatch sEnds138[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 40, 0, 0},
};

static const struct EndPatch sEnds142[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 0, WHOLE, 0, 0},
};

static const struct EndPatch sEnds156[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 140, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 140, 0, 0},
};

static const struct EndPatch sEnds160[] = {
    FLAT(SIDE_LEFT, 0, 2, 2),
    FLAT(SIDE_RIGHT, 0, 236, 2),
};

static const struct EndPatch sEnds205[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 80, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 80, 0, 0},
};

static const struct EndPatch sEnds233[] = {
    FLAT(SIDE_LEFT, 0, 2, 317),
    FLAT(SIDE_RIGHT, 0, 236, 296),
};

static const struct EndPatch sEnds242[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 0, 10, 0, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 24, 4, 0, 24},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 255, 32, 4, 0, 32},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 0, 10, 4, 0},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 0, 10, 26, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 10, 14, 0, 10},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 24, 4, 4, 24},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 24, 4, 26, 24},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 28, 4, 0, 28},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 32, 4, 4, 32},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 32, 4, 26, 32},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 36, 4, 0, 36},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 0, 10, 26, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 24, 4, 28, 24},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 32, 4, 26, 32},
    {SIDE_RIGHT, END_MIRROR, 0, 4, 26, 30, 0, 10, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 30, 0, 10, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 10, 14, 0, 10},
    {SIDE_RIGHT, END_MIRROR, 0, 2, 28, 30, 24, 4, 0, 24},
    {SIDE_RIGHT, END_TILES, 0, 30, 2, 30, 24, 4, 0, 24},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 28, 4, 0, 28},
    {SIDE_RIGHT, END_MIRROR, 0, 4, 26, 30, 32, 4, 0, 32},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 30, 32, 4, 0, 32},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 36, 4, 0, 36},
};

static const struct EndPatch sEnds264[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 2, 4, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 6, 6, 0, 2, 2, 0},
    {SIDE_LEFT, END_MIRROR, 0, 2, 4, 4, 2, 4, 2, 2},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 2, 6, 18, 0, 6},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 24, 2, 0, 24},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 4, 26, 4, 28, 24},
    {SIDE_LEFT, END_TILES, 0, 2, 2, 4, 26, 4, 28, 24},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 4, 30, 2, 28, 32},
    {SIDE_LEFT, END_TILES, 0, 2, 2, 4, 30, 2, 28, 32},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 4, 32, 2, 28, 32},
    {SIDE_LEFT, END_TILES, 0, 2, 2, 4, 32, 2, 28, 32},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 8, 34, 2, 26, 34},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 8, 34, 2, 26, 34},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 8, 36, 2, 26, 34},
    {SIDE_LEFT, END_TILES, 0, 4, 4, 8, 36, 2, 26, 34},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 4, 38, 2, 28, 36},
    {SIDE_LEFT, END_TILES, 0, 2, 2, 4, 38, 2, 28, 36},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 14, 4, 26, 14},
    {SIDE_RIGHT, END_TILES, 0, 0, 8, 8, 0, 2, 22, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 8, 8, 2, 12, 22, 2},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 2, 14, 2, 26, 16},
    {SIDE_RIGHT, END_TILES, 0, 4, 2, 2, 16, 2, 28, 18},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 18, 8, 28, 18},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 26, 2, 28, 24},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 2, 28, 2, 28, 26},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 30, 2, 28, 32},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 32, 2, 26, 34},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 4, 34, 2, 26, 34},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 36, 2, 26, 34},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 38, 2, 28, 36},
};

static const struct EndPatch sEnds273[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 8, 8, 0, 4, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 12, 12, 4, 6, 0, 4},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 10, 12, 0, 10},
    {SIDE_LEFT, END_TILES, 0, 0, 6, 6, 22, 10, 0, 22},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 4, 32, 8, 0, 32},
    {SIDE_RIGHT, END_TILES, 0, 0, 28, 28, 0, 14, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 10, 10, 14, 6, 4, 14},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 20, 2, 22, 20},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 22, 2, 26, 22},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 24, 12, 28, 24},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 36, 4, 2, 36},
};

static const struct EndPatch sEnds284[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 16, 4, 28, 16},
    {SIDE_LEFT, END_TILES, 0, 2, 8, 8, 16, 4, 10, 16},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 16, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 255, 16, 4, 0, 16},
    {SIDE_RIGHT, END_TILES, 0, 2, 8, 8, 16, 4, 10, 16},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 16, 0, 0},
    {SIDE_BOTTOM, END_TILES, 0, 0, 1, 1, 0, WHOLE, 0, 19},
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

static const struct EndPatch sEnds403[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 0, 2, 0, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 255, 2, 2, 0, 2},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 4, 2, 0, 4},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 6, 4, 0, 6},
    {SIDE_LEFT, END_TILES, 0, 0, 4, 255, 10, 2, 10, 10},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 12, 2, 0, 12},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 14, 2, 0, 14},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 16, 4, 0, 16},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 255, 22, 2, 0, 22},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 26, 2, 0, 26},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 30, 2, 0, 30},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 38, 2, 0, 38},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 0, 2, 4, 0},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 0, 2, 26, 0},
    {SIDE_LEFT, END_MIRROR, 0, 6, 24, 30, 2, 2, 6, 2},
    {SIDE_LEFT, END_TILES, 0, 30, 6, 30, 2, 2, 24, 2},
    {SIDE_LEFT, END_MIRROR, 0, 2, 14, 30, 4, 2, 16, 4},
    {SIDE_LEFT, END_TILES, 0, 16, 16, 30, 4, 2, 14, 4},
    {SIDE_LEFT, END_MIRROR, 0, 4, 12, 30, 6, 6, 18, 6},
    {SIDE_LEFT, END_TILES, 0, 16, 18, 30, 6, 6, 12, 6},
    {SIDE_LEFT, END_MIRROR, 0, 2, 14, 30, 12, 2, 16, 12},
    {SIDE_LEFT, END_TILES, 0, 16, 16, 30, 12, 2, 14, 12},
    {SIDE_LEFT, END_MIRROR, 0, 4, 12, 30, 14, 2, 18, 14},
    {SIDE_LEFT, END_TILES, 0, 16, 18, 30, 14, 2, 12, 14},
    {SIDE_LEFT, END_MIRROR, 0, 2, 28, 30, 16, 4, 2, 16},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 30, 16, 4, 28, 16},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 20, 2, 0, 20},
    {SIDE_LEFT, END_MIRROR, 0, 6, 24, 30, 22, 2, 6, 22},
    {SIDE_LEFT, END_TILES, 0, 30, 6, 30, 22, 2, 24, 22},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 24, 2, 0, 24},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 26, 2, 4, 26},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 26, 2, 26, 26},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 28, 2, 0, 28},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 30, 2, 4, 30},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 30, 2, 26, 30},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 32, 6, 0, 32},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 38, 2, 4, 38},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 38, 2, 26, 38},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 0, 2, 26, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 6, 255, 2, 2, 24, 2},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 18, 2, 28, 18},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 6, 255, 22, 2, 24, 22},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 26, 2, 26, 26},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 30, 2, 26, 30},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 4, 255, 38, 2, 26, 38},
    {SIDE_RIGHT, END_MIRROR, 0, 4, 26, 30, 0, 2, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 30, 0, 2, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 6, 24, 30, 2, 2, 0, 2},
    {SIDE_RIGHT, END_TILES, 0, 30, 6, 30, 2, 2, 0, 2},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 4, 14, 0, 4},
    {SIDE_RIGHT, END_MIRROR, 0, 2, 28, 30, 18, 2, 0, 18},
    {SIDE_RIGHT, END_TILES, 0, 30, 2, 30, 18, 2, 0, 18},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 20, 2, 0, 20},
    {SIDE_RIGHT, END_MIRROR, 0, 6, 24, 30, 22, 2, 0, 22},
    {SIDE_RIGHT, END_TILES, 0, 30, 6, 30, 22, 2, 0, 22},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 24, 2, 0, 24},
    {SIDE_RIGHT, END_MIRROR, 0, 4, 26, 30, 26, 2, 0, 26},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 30, 26, 2, 0, 26},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 28, 2, 0, 28},
    {SIDE_RIGHT, END_MIRROR, 0, 4, 26, 30, 30, 2, 0, 30},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 30, 30, 2, 0, 30},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 32, 6, 0, 32},
    {SIDE_RIGHT, END_MIRROR, 0, 4, 26, 30, 38, 2, 0, 38},
    {SIDE_RIGHT, END_TILES, 0, 30, 4, 30, 38, 2, 0, 38},
};

static const struct EndPatch sEnds415[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 30, 0, 60, 28, 0},
    {SIDE_LEFT, END_TILES, 0, 2, 28, 30, 0, 60, 2, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 60, 0, 0},
};

static const struct EndPatch sEnds427[] = {
    FLAT(SIDE_LEFT, 0, 20, 89),
    FLAT(SIDE_RIGHT, 0, 236, 467),
};

static const struct EndPatch sEnds428[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, WHOLE, 0, 0},
};

static const struct EndPatch sEnds442[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 180, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 180, 0, 0},
};

static const struct EndPatch sEnds450[] = {
    {SIDE_LEFT, END_MIRROR, BG1 | BG2 | BG3, 0, 30, 30, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_MIRROR, BG1 | BG2 | BG3, 0, 30, 30, 0, WHOLE, 0, 0},
    {SIDE_TOP, END_MIRROR, BG3, 0, 20, 20, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_MIRROR, BG3, 0, 20, 20, 0, WHOLE, 0, 0},
};

static const struct EndPatch sEnds452[] = {
    {SIDE_TOP, END_MIRROR, BG1 | BG2 | BG3, 0, 20, 20, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_MIRROR, BG1 | BG2 | BG3, 0, 20, 20, 0, WHOLE, 0, 0},
    {SIDE_LEFT, END_MIRROR, BG3, 0, 60, 60, 0, WHOLE, 0, 0},
    {SIDE_RIGHT, END_MIRROR, BG3, 0, 60, 60, 0, WHOLE, 0, 0},
};

static const struct EndPatch sEnds453[] = {
    {SIDE_TOP, END_TILES, BG1 | BG2 | BG3, 0, 1, 1, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_TILES, BG1 | BG2 | BG3, 0, 4, 4, 0, WHOLE, 0, 16},
};

static const struct EndPatch sEnds455[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 0, 2, 0, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 255, 2, 10, 0, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 6, 255, 12, 2, 6, 12},
    {SIDE_LEFT, END_MIRROR, 0, 2, 28, 30, 0, 2, 2, 0},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 30, 0, 2, 28, 0},
    {SIDE_LEFT, END_MIRROR, 0, 6, 24, 30, 2, 12, 6, 2},
    {SIDE_LEFT, END_TILES, 0, 30, 6, 30, 2, 12, 24, 2},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 14, 26, 0, 14},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 6, 255, 0, 4, 14, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 6, 255, 4, 10, 24, 4},
    {SIDE_RIGHT, END_MIRROR, 0, 6, 14, 30, 0, 14, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 20, 16, 30, 0, 14, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 14, 26, 0, 14},
};

static const struct EndPatch sEnds456[] = {
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 0, 19, 0, 0},
    {SIDE_TOP, END_TILES, 0, 0, 20, 20, 341, 19, 0, 0},
    {SIDE_TOP, END_MIRROR, 0, 0, 6, 255, 19, 322, 19, 0},
    {SIDE_TOP, END_TILES, 0, 6, 1, 1, 19, 322, 19, 5},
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

static const struct EndPatch sEnds478[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 12, 2, 0, 12},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 12, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 2, 26, 26, 12, 2, 2, 12},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 60, 14, 2, 0, 14},
    {SIDE_LEFT, END_TILES, 0, 30, 30, 60, 14, 2, 0, 14},
    {SIDE_LEFT, END_TILES, 0, 0, 16, 16, 16, 6, 8, 16},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 2, 22, 18, 0, 22},
    {SIDE_RIGHT, END_TILES, 0, 0, 28, 28, 0, 16, 2, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 60, 16, 14, 0, 16},
    {SIDE_RIGHT, END_TILES, 0, 30, 30, 60, 16, 14, 0, 16},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 30, 6, 26, 30},
    {SIDE_RIGHT, END_TILES, 0, 0, 2, 2, 36, 2, 28, 36},
    {SIDE_RIGHT, END_TILES, 0, 0, 12, 12, 38, 2, 10, 38},
};

static const struct EndPatch sEnds479[] = {
    {SIDE_TOP, END_MIRROR, BG1 | BG2, 0, 20, 20, 0, WHOLE, 0, 0},
    {SIDE_BOTTOM, END_MIRROR, BG1 | BG2, 0, 20, 20, 0, WHOLE, 0, 0},
    FLAT(SIDE_TOP, BG3, 2, 2),
    FLAT(SIDE_BOTTOM, BG3, 2, 2),
};

static const struct EndPatch sEnds484[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 60, 0, 80, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 30, 30, 60, 0, 80, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 60, 0, 66, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 30, 30, 60, 0, 66, 0, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 26, 26, 66, 14, 4, 66},
};

static const struct EndPatch sEnds494[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 6, 4, 24, 6},
    {SIDE_LEFT, END_TILES, 0, 0, 2, 255, 12, 2, 10, 12},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 0, 2, 0, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 2, 4, 0, 2},
    {SIDE_LEFT, END_MIRROR, 0, 2, 28, 30, 6, 4, 2, 6},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 30, 6, 4, 28, 6},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 10, 2, 0, 10},
    {SIDE_LEFT, END_MIRROR, 0, 2, 28, 30, 12, 2, 2, 12},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 30, 12, 2, 28, 12},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 14, 10, 0, 14},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 24, 16, 0, 24},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 6, 4, 28, 6},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 2, 255, 12, 2, 28, 12},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 0, 2, 0, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 2, 4, 0, 2},
    {SIDE_RIGHT, END_MIRROR, 0, 2, 28, 30, 6, 4, 0, 6},
    {SIDE_RIGHT, END_TILES, 0, 30, 2, 30, 6, 4, 0, 6},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 10, 2, 0, 10},
    {SIDE_RIGHT, END_MIRROR, 0, 2, 28, 30, 12, 2, 0, 12},
    {SIDE_RIGHT, END_TILES, 0, 30, 2, 30, 12, 2, 0, 12},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 30, 14, 10, 0, 14},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 24, 16, 0, 24},
};

static const struct EndPatch sEnds496[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 36, 0, 14, 24, 0},
    {SIDE_LEFT, END_TILES, 0, 6, 30, 36, 0, 14, 0, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 60, 14, 16, 0, 14},
    {SIDE_LEFT, END_TILES, 0, 30, 30, 60, 14, 16, 0, 14},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 30, 30, 0, 30},
    {SIDE_RIGHT, END_TILES, 0, 0, 24, 24, 0, 6, 6, 0},
    {SIDE_RIGHT, END_MIRROR, 0, 0, 30, 60, 6, 24, 0, 6},
    {SIDE_RIGHT, END_TILES, 0, 30, 30, 60, 6, 24, 0, 6},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 30, 30, 0, 30},
};

static const struct EndPatch sEnds497[] = {
    {SIDE_LEFT, END_TILES, 0, 0, 22, 22, 0, 10, 0, 0},
    {SIDE_LEFT, END_TILES, 0, 0, 30, 30, 10, 30, 0, 10},
    {SIDE_RIGHT, END_TILES, 0, 0, 22, 22, 0, 10, 8, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 30, 30, 10, 30, 0, 10},
};

static const struct EndPatch sEnds503[] = {
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 0, 2, 0, 0},
    {SIDE_LEFT, END_MIRROR, 0, 0, 2, 255, 2, 2, 0, 2},
    {SIDE_LEFT, END_MIRROR, 0, 0, 4, 255, 14, 14, 0, 14},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 255, 28, 4, 0, 28},
    {SIDE_LEFT, END_MIRROR, 0, 0, 6, 255, 32, 2, 4, 32},
    {SIDE_LEFT, END_TILES, 0, 0, 6, 255, 34, 6, 12, 34},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 0, 2, 4, 0},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 0, 2, 26, 0},
    {SIDE_LEFT, END_MIRROR, 0, 2, 28, 30, 2, 2, 2, 2},
    {SIDE_LEFT, END_TILES, 0, 30, 2, 30, 2, 2, 28, 2},
    {SIDE_LEFT, END_MIRROR, 0, 0, 30, 30, 4, 10, 0, 4},
    {SIDE_LEFT, END_MIRROR, 0, 4, 26, 30, 14, 14, 4, 14},
    {SIDE_LEFT, END_TILES, 0, 30, 4, 30, 14, 14, 26, 14},
    {SIDE_LEFT, END_MIRROR, 0, 6, 24, 30, 28, 2, 6, 28},
    {SIDE_LEFT, END_TILES, 0, 30, 6, 30, 28, 2, 24, 28},
    {SIDE_LEFT, END_MIRROR, 0, 6, 20, 30, 30, 10, 10, 30},
    {SIDE_LEFT, END_TILES, 0, 26, 10, 30, 30, 10, 20, 30},
    {SIDE_RIGHT, END_TILES, 0, 0, 14, 14, 0, 10, 16, 0},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 10, 6, 26, 10},
    {SIDE_RIGHT, END_TILES, 0, 0, 6, 6, 16, 6, 24, 16},
    {SIDE_RIGHT, END_TILES, 0, 0, 4, 4, 22, 12, 26, 22},
    {SIDE_RIGHT, END_TILES, 0, 0, 8, 8, 34, 6, 22, 34},
};

static const struct RoomEnds sRoomEnds[] = {
    ENDS(2, LEFT | RIGHT, sEnds2),
    ENDS(10, LEFT | RIGHT | TOP | BOTTOM, sEnds10),
    ENDS(11, LEFT | RIGHT, sEnds11),
    ENDS(12, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
    ENDS(13, LEFT | RIGHT | TOP | BOTTOM, sEnds10),
    STACK(16, LEFT | RIGHT | TOP | BOTTOM, 4, sEnds16),
    FADES(18, TOP | BOTTOM, sEnds18),
    BLACK(19, TOP | BOTTOM),
    ENDS(20, LEFT | RIGHT, sEnds20),
    BLACK(22, LEFT | RIGHT),
    BLACK(24, LEFT | RIGHT),
    BLACK(26, LEFT),
    BLACK(28, LEFT | RIGHT),
    ENDS(32, LEFT | RIGHT, sEnds32),
    ENDS(33, LEFT | RIGHT, sEnds11),
    BLACK(34, TOP | BOTTOM),
    BLACK(35, LEFT),
    BLACK(51, LEFT),
    BLACK(55, LEFT),
    ENDS(56, LEFT | RIGHT, sEnds56),
    BLACK(58, RIGHT),
    BLACK(59, LEFT | RIGHT),
    BLACK(60, LEFT),
    BLACK(61, RIGHT),
    BLACK(62, LEFT),
    BLACK(64, LEFT),
    BLACK(71, LEFT),
    BLACK(73, RIGHT),
    BLACK(75, LEFT | RIGHT),
    BLACK(76, RIGHT),
    BLACK(77, RIGHT),
    BLACK(78, RIGHT),
    BLACK(79, LEFT | RIGHT),
    BLACK(80, LEFT | RIGHT),
    BLACK(82, LEFT | RIGHT),
    BLACK(86, LEFT | RIGHT),
    BLACK(88, LEFT | RIGHT),
    BLACK(89, LEFT | RIGHT),
    ENDS(91, LEFT | RIGHT, sEnds91),
    ENDS(92, LEFT | RIGHT | TOP | BOTTOM, sEnds92),
    FADES(93, TOP | BOTTOM, sEnds18),
    ENDS(95, LEFT | RIGHT, sEnds2),
    BLACK(97, LEFT | RIGHT),
    BLACK(98, LEFT | RIGHT),
    BLACK(103, TOP | BOTTOM),
    BLACK(104, RIGHT),
    BLACK(105, LEFT | RIGHT),
    ENDS(106, LEFT | RIGHT, sEnds2),
    BLACK(107, LEFT | RIGHT),
    BLACK(108, RIGHT),
    BLACK(109, LEFT | RIGHT),
    BLACK(110, LEFT | RIGHT),
    BLACK(113, LEFT),
    BLACK(114, RIGHT),
    ENDS(115, LEFT | RIGHT, sEnds91),
    BLACK(116, RIGHT),
    BLACK(118, LEFT),
    BLACK(134, LEFT | RIGHT),
    BLACK(135, RIGHT),
    BLACK(136, RIGHT),
    BLACK(137, LEFT),
    ENDS(138, LEFT | RIGHT, sEnds138),
    BLACK(140, LEFT),
    ENDS(142, LEFT | RIGHT, sEnds142),
    BLACK(143, LEFT | RIGHT),
    BLACK(144, LEFT),
    ENDS(145, LEFT | RIGHT, sEnds142),
    BLACK(146, LEFT | RIGHT),
    BLACK(147, LEFT | RIGHT),
    BLACK(148, RIGHT),
    BLACK(149, LEFT | RIGHT),
    BLACK(150, LEFT | RIGHT),
    ENDS(151, LEFT | RIGHT, sEnds142),
    BLACK(152, LEFT),
    BLACK(153, RIGHT),
    ENDS(156, LEFT | RIGHT, sEnds156),
    ENDS(160, LEFT | RIGHT, sEnds160),
    BLACK(161, LEFT | RIGHT),
    BLACK(163, LEFT | RIGHT),
    BLACK(187, LEFT),
    BLACK(191, RIGHT),
    BLACK(192, LEFT | RIGHT),
    BLACK(193, LEFT | RIGHT),
    ENDS(194, LEFT | RIGHT, sEnds11),
    BLACK(196, LEFT | RIGHT),
    BLACK(197, LEFT | RIGHT),
    BLACK(198, LEFT | RIGHT),
    BLACK(199, LEFT | RIGHT),
    BLACK(200, LEFT | RIGHT | TOP | BOTTOM),
    BLACK(201, LEFT | RIGHT),
    BLACK(204, LEFT | RIGHT),
    ENDS(205, LEFT | RIGHT, sEnds205),
    BLACK(207, LEFT | RIGHT),
    ENDS(218, LEFT | RIGHT, sEnds160),
    BLACK(219, LEFT),
    ENDS(221, LEFT | RIGHT, sEnds160),
    ENDS(222, LEFT | RIGHT, sEnds160),
    ENDS(223, LEFT | RIGHT, sEnds160),
    ENDS(224, LEFT | RIGHT, sEnds160),
    BLACK(225, LEFT | RIGHT),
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
    BLACK(248, LEFT | RIGHT),
    BLACK(249, LEFT | RIGHT),
    BLACK(251, LEFT | RIGHT),
    BLACK(252, LEFT | RIGHT),
    BLACK(254, RIGHT),
    BLACK(255, LEFT),
    BLACK(256, LEFT | RIGHT),
    BLACK(257, LEFT | RIGHT),
    BLACK(258, LEFT | RIGHT),
    BLACK(260, LEFT | RIGHT),
    BLACK(262, RIGHT),
    ENDS(264, LEFT | RIGHT, sEnds264),
    BLACK(266, LEFT | RIGHT),
    ENDS(267, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
    ENDS(269, LEFT | RIGHT, sEnds11),
    BLACK(271, RIGHT),
    BLACK(272, LEFT | RIGHT),
    ENDS(273, LEFT | RIGHT, sEnds273),
    ENDS(275, LEFT | RIGHT, sEnds11),
    ENDS(276, LEFT | RIGHT, sEnds160),
    BLACK(277, RIGHT),
    ENDS(278, LEFT | RIGHT, sEnds160),
    BLACK(279, LEFT | RIGHT),
    ENDS(281, LEFT | RIGHT, sEnds160),
    BLACK(282, LEFT | RIGHT),
    ENDS(284, LEFT | RIGHT | TOP | BOTTOM, sEnds284),
    BLACK(292, RIGHT),
    BLACK(294, LEFT),
    BLACK(296, LEFT | RIGHT),
    BLACK(298, LEFT),
    ENDS(299, LEFT | RIGHT, sEnds160),
    BLACK(300, LEFT),
    ENDS(301, LEFT | RIGHT, sEnds160),
    BLACK(302, LEFT | RIGHT),
    BLACK(303, LEFT | RIGHT),
    BLACK(304, LEFT | RIGHT),
    BLACK(305, LEFT | RIGHT),
    BLACK(306, LEFT | RIGHT),
    BLACK(307, LEFT | RIGHT),
    BLACK(309, LEFT | RIGHT),
    BLACK(310, LEFT | RIGHT),
    BLACK(311, LEFT | RIGHT),
    BLACK(312, LEFT | RIGHT),
    BLACK(313, LEFT | RIGHT),
    BLACK(314, LEFT | RIGHT),
    BLACK(315, LEFT),
    ENDS(316, LEFT | RIGHT, sEnds11),
    BLACK(317, LEFT),
    BLACK(318, LEFT | RIGHT),
    BLACK(319, RIGHT),
    ENDS(320, LEFT | RIGHT, sEnds160),
    ENDS(321, LEFT | RIGHT, sEnds205),
    ENDS(323, LEFT | RIGHT, sEnds2),
    BLACK(326, RIGHT),
    BLACK(327, LEFT | RIGHT),
    ENDS(332, LEFT | RIGHT, sEnds11),
    BLACK(334, LEFT),
    BLACK(335, LEFT | RIGHT),
    BLACK(339, LEFT | RIGHT),
    BLACK(341, RIGHT),
    BLACK(342, LEFT | RIGHT),
    BLACK(343, LEFT | RIGHT),
    BLACK(344, LEFT | RIGHT),
    BLACK(345, LEFT | RIGHT),
    BLACK(346, LEFT | RIGHT),
    BLACK(347, LEFT | RIGHT),
    BLACK(348, LEFT | RIGHT),
    BLACK(350, LEFT | RIGHT),
    BLACK(351, LEFT | RIGHT),
    BLACK(352, LEFT | RIGHT),
    BLACK(353, LEFT | RIGHT),
    BLACK(354, LEFT | RIGHT),
    BLACK(355, LEFT | RIGHT),
    BLACK(356, LEFT),
    BLACK(357, LEFT | RIGHT),
    BLACK(358, LEFT),
    BLACK(359, LEFT | RIGHT),
    BLACK(360, LEFT | RIGHT),
    BLACK(361, LEFT | RIGHT),
    BLACK(362, LEFT | RIGHT),
    BLACK(363, LEFT | RIGHT),
    BLACK(364, LEFT),
    BLACK(365, LEFT | RIGHT),
    BLACK(366, LEFT | RIGHT),
    BLACK(367, RIGHT),
    BLACK(368, LEFT | RIGHT),
    BLACK(369, RIGHT),
    BLACK(370, LEFT | RIGHT),
    BLACK(371, LEFT | RIGHT),
    BLACK(372, LEFT | RIGHT),
    BLACK(373, LEFT | RIGHT),
    BLACK(375, LEFT | RIGHT),
    BLACK(376, LEFT | RIGHT),
    BLACK(377, LEFT | RIGHT),
    BLACK(378, LEFT),
    ENDS(379, LEFT | RIGHT, sEnds160),
    ENDS(380, LEFT | RIGHT, sEnds160),
    BLACK(381, LEFT),
    ENDS(382, LEFT | RIGHT, sEnds160),
    ENDS(383, LEFT | RIGHT, sEnds160),
    ENDS(384, LEFT | RIGHT, sEnds160),
    ENDS(386, LEFT | RIGHT, sEnds160),
    ENDS(387, LEFT | RIGHT, sEnds160),
    BLACK(389, LEFT | RIGHT),
    BLACK(390, LEFT | RIGHT),
    BLACK(391, LEFT),
    BLACK(392, LEFT | RIGHT),
    BLACK(393, LEFT | RIGHT),
    BLACK(394, LEFT),
    ENDS(395, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
    ENDS(396, LEFT | RIGHT | TOP | BOTTOM, sEnds396),
    BLACK(397, LEFT),
    BLACK(400, LEFT | RIGHT),
    BLACK(401, RIGHT),
    ENDS(403, LEFT | RIGHT, sEnds403),
    BLACK(408, LEFT | RIGHT),
    BLACK(409, LEFT | RIGHT),
    BLACK(410, LEFT | RIGHT),
    BLACK(411, LEFT | RIGHT),
    BLACK(413, LEFT | RIGHT),
    BLACK(414, RIGHT),
    ENDS(415, LEFT | RIGHT, sEnds415),
    ENDS(425, LEFT | RIGHT, sEnds142),
    BLACK(426, LEFT | RIGHT),
    ENDS(427, LEFT | RIGHT, sEnds427),
    ENDS(428, LEFT | RIGHT, sEnds428),
    ENDS(429, LEFT | RIGHT, sEnds160),
    BLACK(430, LEFT | RIGHT),
    BLACK(431, RIGHT),
    BLACK(432, TOP | BOTTOM),
    BLACK(433, RIGHT),
    ENDS(434, LEFT | RIGHT, sEnds428),
    BLACK(436, LEFT | RIGHT),
    BLACK(437, LEFT | RIGHT),
    ENDS(439, LEFT | RIGHT, sEnds11),
    ENDS(440, LEFT | RIGHT, sEnds428),
    ENDS(441, LEFT | RIGHT, sEnds142),
    ENDS(442, LEFT | RIGHT, sEnds442),
    ENDS(443, LEFT | RIGHT, sEnds2),
    ENDS(446, LEFT | RIGHT, sEnds428),
    ENDS(448, LEFT | RIGHT, sEnds11),
    ENDS(450, LEFT | RIGHT | TOP | BOTTOM, sEnds450),
    ENDS(451, LEFT | RIGHT | TOP | BOTTOM, sEnds450),
    ENDS(452, LEFT | RIGHT | TOP | BOTTOM, sEnds452),
    ENDS(453, TOP | BOTTOM, sEnds453),
    ENDS(455, LEFT | RIGHT, sEnds455),
    ENDS(456, TOP | BOTTOM, sEnds456),
    BLACK(463, RIGHT),
    BLACK(464, LEFT),
    ENDS(465, LEFT | RIGHT, sEnds11),
    ENDS(466, LEFT | RIGHT, sEnds11),
    ENDS(467, LEFT | RIGHT, sEnds428),
    ENDS(470, LEFT | RIGHT, sEnds11),
    BLACK(471, LEFT | RIGHT),
    BLACK(472, LEFT | RIGHT),
    BLACK(473, LEFT | RIGHT),
    ENDS(474, LEFT | RIGHT, sEnds11),
    ENDS(476, LEFT | RIGHT, sEnds428),
    ENDS(477, LEFT | RIGHT, sEnds11),
    ENDS(478, LEFT | RIGHT, sEnds478),
    ENDS(479, TOP | BOTTOM, sEnds479),
    ENDS(481, LEFT | RIGHT, sEnds428),
    ENDS(482, LEFT | RIGHT, sEnds11),
    ENDS(483, LEFT | RIGHT, sEnds11),
    ENDS(484, LEFT | RIGHT, sEnds484),
    ENDS(485, LEFT | RIGHT, sEnds160),
    ENDS(486, LEFT | RIGHT, sEnds160),
    ENDS(487, LEFT | RIGHT, sEnds160),
    ENDS(488, LEFT | RIGHT, sEnds160),
    BLACK(490, LEFT),
    BLACK(492, RIGHT),
    ENDS(494, LEFT | RIGHT, sEnds494),
    ENDS(495, LEFT | RIGHT, sEnds11),
    ENDS(496, LEFT | RIGHT, sEnds496),
    ENDS(497, LEFT | RIGHT, sEnds497),
    ENDS(498, LEFT | RIGHT, sEnds2),
    BLACK(500, LEFT | RIGHT),
    ENDS(501, LEFT | RIGHT, sEnds11),
    ENDS(502, LEFT | RIGHT, sEnds11),
    ENDS(503, LEFT | RIGHT, sEnds503),
    ENDS(504, LEFT | RIGHT | TOP | BOTTOM, sEnds12),
    BLACK(508, LEFT),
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

void room_ends_look_up(const struct RoomEnds *ends, const struct EndLayer *layer, s32 x, s32 y, s32 width, s32 height,
                       struct EndSource *source)
{
    bool32 isBeside = x < 0 || x >= width;
    bool32 goesOn = layer->width != 0 && layer->behind == 0;
    const struct EndPatch *patch;
    s32 beyond;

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
