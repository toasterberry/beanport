#ifndef GUARD_PLATFORM_SETTINGS_H
#define GUARD_PLATFORM_SETTINGS_H

#include <stdbool.h>
#include <stdio.h>
#include "gba/types.h"

/* The settings of the ports: a text file with a line "name = value" for each */

enum Setting
{
    SETTING_SOUND_MIXING,        /* enum SoundMixing */
    SETTING_SOUND_INTERPOLATION, /* enum SoundInterpolation */
    SETTING_SOUND_RATE,          /* index, see settings_number */
    SETTING_MUSIC_VOLUME,        /* index, see settings_number */
    SETTING_EFFECTS_VOLUME,
    SETTING_VIEW,                /* index, see settings_size, or VIEW_AUTO */
    SETTING_TV,                  /* of the Wii: enum TvMode */
    SETTING_SCALING,             /* enum Scaling */
    SETTING_COLOURS,             /* enum Colours */
    SETTING_WINDOW,              /* enum WindowKind */
    SETTING_FAST_ACTIONS,
    SETTING_AUTOSAVE,            /* bool */
    SETTING_BUG_FIXES,
    SETTING_SAFE_AREA,           /* index, see settings_number */
    SETTING_MOTION,              /* 0: 60 pictures a second, 1: as many as the screen can show */
    SETTING_INPUT_LAG,           /* 0: as the original, 1: a frame less */
    SETTING_BONUS_HINT,          /* bool */
    SETTING_QUALITY_OF_LIFE,     /* bool */
    SETTING_TIMER,               /* bool, only in the file */
    SETTING_COUNT
};

#define VIEW_AUTO 7 /* follows the shape of the window */

enum TvMode
{
    TV_AUTO, /* by the console's own settings */
    TV_240P,
    TV_480I,
    TV_480P,
    TV_MODES
};

enum Scaling
{
    SCALING_INTEGER, /* only whole multiples of the picture's size */
    SCALING_SHARP,   /* fills the window; the edges of the pixels are blended where they don't fit */
    SCALING_SMOOTH
};

enum Colours
{
    COLOURS_TV,       /* those the game has for the Game Boy Player */
    COLOURS_HANDHELD, /* those for the GBA: brighter, as its screen was dark */
    COLOURS_LCD       /* the same as they looked on that screen */
};

enum WindowKind
{
    WINDOW_NORMAL,
    WINDOW_FULLSCREEN
};

/* The number of the value among those a setting can have */
u32 settings_get(enum Setting setting);

/* The value itself, for settings that are numbers */
u32 settings_number(enum Setting setting);

/* The same for a size like 320x240; "auto" is 427x240 until there is a window. */
void settings_size(enum Setting setting, u32 *width, u32 *height);

/* The value as it is in the file */
const char *settings_name(enum Setting setting);

/* To the next value or, with -1, the one before; round at the ends */
void settings_step(enum Setting setting, int step);

/* text: "name=value"; false if there is no such setting or value */
bool settings_set(const char *text);

/* Values that aren't in the file keep their defaults. The functions take the lines with settings of the platform's own. */
void settings_load(const char *path, void (*setOther)(const char *text));
bool settings_save(const char *path, void (*writeOthers)(FILE *file));

/* As the original, for tests */
void settings_use_original(void);

#endif /* GUARD_PLATFORM_SETTINGS_H */
