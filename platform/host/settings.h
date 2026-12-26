#ifndef GUARD_PLATFORM_SETTINGS_H
#define GUARD_PLATFORM_SETTINGS_H

#include <stdbool.h>
#include "gba/types.h"

/* The settings of the ports: a text file with a line "name = value" for each */

enum Setting
{
    SETTING_SOUND_MIXING,        /* enum SoundMixing */
    SETTING_SOUND_INTERPOLATION, /* enum SoundInterpolation */
    SETTING_SOUND_RATE,          /* index, see settings_number */
    SETTING_VIEW,                /* index, see settings_size */
    SETTING_COUNT
};

/* The number of the value among those a setting can have */
u32 settings_get(enum Setting setting);

/* The value itself, for settings that are numbers */
u32 settings_number(enum Setting setting);

/* The same for a size like 320x240 */
void settings_size(enum Setting setting, u32 *width, u32 *height);

/* text: "name=value"; false if there is no such setting or value */
bool settings_set(const char *text);

/* Values that aren't in the file keep their defaults. */
void settings_load(const char *path);
bool settings_save(const char *path);

/* As the original, for tests */
void settings_use_original(void);

#endif /* GUARD_PLATFORM_SETTINGS_H */
