/* The settings for the pages of the options menu */

#include "platform/options.h"
#include "host.h"

static const u8 sSettings[PORT_OPTION_SETTINGS] = {
    [PORT_OPTION_VIEW] = SETTING_VIEW,
    [PORT_OPTION_WINDOW] = SETTING_WINDOW,
    [PORT_OPTION_SCALING] = SETTING_SCALING,
    [PORT_OPTION_TV] = SETTING_TV,
    [PORT_OPTION_COLOURS] = SETTING_COLOURS,
    [PORT_OPTION_MOTION] = SETTING_MOTION,
    [PORT_OPTION_FAST_ACTIONS] = SETTING_FAST_ACTIONS,
    [PORT_OPTION_AUTOSAVE] = SETTING_AUTOSAVE,
    [PORT_OPTION_BUG_FIXES] = SETTING_BUG_FIXES,
    [PORT_OPTION_SAFE_AREA] = SETTING_SAFE_AREA,
    [PORT_OPTION_BONUS_HINT] = SETTING_BONUS_HINT,
    [PORT_OPTION_QUALITY_OF_LIFE] = SETTING_QUALITY_OF_LIFE,
    [PORT_OPTION_MUSIC_VOLUME] = SETTING_MUSIC_VOLUME,
    [PORT_OPTION_EFFECTS_VOLUME] = SETTING_EFFECTS_VOLUME,
    [PORT_OPTION_SOUND_MIXING] = SETTING_SOUND_MIXING,
    [PORT_OPTION_SOUND_INTERPOLATION] = SETTING_SOUND_INTERPOLATION,
};

bool32 platform_has_option(u32 option)
{
    return host_has_setting(sSettings[option]);
}

u32 platform_option_value(u32 option)
{
    return settings_get(sSettings[option]);
}

const char *platform_option_name(u32 option)
{
    return settings_name(sSettings[option]);
}

void platform_option_step(u32 option, s32 step)
{
    settings_step(sSettings[option], step);
    host_use_setting(sSettings[option]);
}

void platform_options_save(void)
{
    host_save_settings();
}
