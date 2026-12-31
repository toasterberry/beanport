#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "settings.h"

#define VALUES_MAX 11

struct SettingInfo
{
    const char *name;
    const char *values[VALUES_MAX];
    u8 standard;
    u8 original;
};

static const struct SettingInfo sInfos[SETTING_COUNT] = {
    [SETTING_SOUND_MIXING] = {"sound_mixing", {"original", "clean"}, 1, 0},
    [SETTING_SOUND_INTERPOLATION] = {"sound_interpolation", {"none", "linear", "sinc"}, 0, 0},
    [SETTING_SOUND_RATE] = {"sound_rate", {"auto", "32000", "44100", "48000", "96000"}, 0, 3},
    [SETTING_MUSIC_VOLUME] = {"music_volume", {"0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%"}, 10, 10},
    [SETTING_EFFECTS_VOLUME] = {"effects_volume", {"0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%"}, 10, 10},
    [SETTING_VIEW] = {"view", {"240x160", "284x160", "320x240", "384x240", "427x240", "480x270", "560x240", "auto"}, 0, 0},
    [SETTING_TV] = {"tv", {"auto", "240p", "480i", "480p"}, 0, 0},
    [SETTING_SCALING] = {"scaling", {"integer", "sharp", "smooth"}, 1, 0},
    [SETTING_COLOURS] = {"colors", {"tv", "handheld", "lcd"}, 1, 1},
    [SETTING_WINDOW] = {"window", {"normal", "fullscreen"}, 0, 0},
    [SETTING_FAST_ACTIONS] = {"fast_actions", {"off", "on"}, 0, 0},
    [SETTING_AUTOSAVE] = {"autosave", {"off", "on"}, 0, 0},
    [SETTING_BUG_FIXES] = {"bug_fixes", {"off", "on"}, 0, 0},
    [SETTING_SAFE_AREA] = {"safe_area", {"0%", "2%", "4%", "6%", "8%", "10%"}, 0, 0},
    [SETTING_MOTION] = {"motion", {"original", "smooth"}, 0, 0},
    [SETTING_INPUT_LAG] = {"input_lag", {"original", "short"}, 1, 0},
    [SETTING_BONUS_HINT] = {"bonus_hint", {"off", "on"}, 0, 0},
    [SETTING_QUALITY_OF_LIFE] = {"quality_of_life", {"off", "on"}, 0, 0},
    [SETTING_TIMER] = {"timer", {"off", "on"}, 0, 0},
};

static u8 sValues[SETTING_COUNT];
static bool sReady;

static void set_standard(void)
{
    int i;

    if (sReady)
        return;

    sReady = true;
    for (i = 0; i < SETTING_COUNT; i++)
        sValues[i] = sInfos[i].standard;
}

u32 settings_get(enum Setting setting)
{
    set_standard();
    return sValues[setting];
}

u32 settings_number(enum Setting setting)
{
    return strtoul(sInfos[setting].values[settings_get(setting)], NULL, 10);
}

void settings_size(enum Setting setting, u32 *width, u32 *height)
{
    const char *value = sInfos[setting].values[settings_get(setting)];
    char *end;

    *width = strtoul(strcmp(value, "auto") == 0 ? "427x240" : value, &end, 10);
    *height = strtoul(end + 1, NULL, 10);
}

const char *settings_name(enum Setting setting)
{
    return sInfos[setting].values[settings_get(setting)];
}

void settings_step(enum Setting setting, int step)
{
    int count = 0;

    while (count < VALUES_MAX && sInfos[setting].values[count] != NULL)
        count++;
    do
        sValues[setting] = (settings_get(setting) + count + step) % count;
    while (!host_has_value(setting, sValues[setting]));
}

bool settings_set(const char *text)
{
    char name[32];
    char value[32];
    int i;
    int k;

    set_standard();
    if (sscanf(text, " %31[^= \t] = %31s", name, value) != 2)
        return false;

    for (i = 0; i < SETTING_COUNT; i++)
        for (k = 0; k < VALUES_MAX && sInfos[i].values[k] != NULL; k++)
            if (strcmp(name, sInfos[i].name) == 0 && strcmp(value, sInfos[i].values[k]) == 0)
            {
                sValues[i] = k;
                return true;
            }

    return false;
}

void settings_load(const char *path, void (*setOther)(const char *text))
{
    FILE *file = fopen(path, "r");
    char line[256];

    set_standard();
    if (file == NULL)
        return;

    while (fgets(line, sizeof(line), file) != NULL)
    {
        line[strcspn(line, "#")] = 0;
        if (!settings_set(line) && setOther != NULL)
            setOther(line);
    }
    fclose(file);
}

bool settings_save(const char *path, void (*writeOthers)(FILE *file))
{
    FILE *file = fopen(path, "w");
    int i;
    int k;

    if (file == NULL)
        return false;

    set_standard();
    for (i = 0; i < SETTING_COUNT; i++)
    {
        if (!host_has_setting(i))
            continue;
        fprintf(file, "%s = %s  #", sInfos[i].name, sInfos[i].values[sValues[i]]);
        for (k = 0; k < VALUES_MAX && sInfos[i].values[k] != NULL; k++)
            if (host_has_value(i, k))
                fprintf(file, " %s", sInfos[i].values[k]);
        fprintf(file, "\n");
    }
    if (writeOthers != NULL)
        writeOthers(file);
    return fclose(file) == 0;
}

void settings_use_original(void)
{
    int i;

    sReady = true;
    for (i = 0; i < SETTING_COUNT; i++)
        sValues[i] = sInfos[i].original;
}
