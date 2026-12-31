#ifndef GUARD_PLATFORM_OPTIONS_H
#define GUARD_PLATFORM_OPTIONS_H

#include "gba/types.h"

/* The settings of the port, as further pages of the game's options menu */

enum PortOption
{
    PORT_OPTION_VIEW,
    PORT_OPTION_WINDOW,
    PORT_OPTION_SCALING,
    PORT_OPTION_TV,
    PORT_OPTION_COLOURS,
    PORT_OPTION_MOTION,
    PORT_OPTION_FAST_ACTIONS,
    PORT_OPTION_AUTOSAVE,
    PORT_OPTION_BUG_FIXES,
    PORT_OPTION_SAFE_AREA,
    PORT_OPTION_BONUS_HINT,
    PORT_OPTION_QUALITY_OF_LIFE,
    PORT_OPTION_MUSIC_VOLUME,
    PORT_OPTION_EFFECTS_VOLUME,
    PORT_OPTION_SOUND_MIXING,
    PORT_OPTION_SOUND_INTERPOLATION,
    PORT_OPTION_SETTINGS, /* number of those above, which are settings */

    PORT_OPTION_MUSIC = PORT_OPTION_SETTINGS, /* a sound test: A plays */
    PORT_OPTION_SOUND,
    PORT_OPTION_OLD_CART,
    PORT_OPTION_DEBUG,
    PORT_OPTION_COUNT
};

struct OptionsMenu;

/* All but the first page, which is the game's own */
bool32 option_pages_are_open(void);

/* Called when the menu opens */
void option_pages_reset(void);

/* What was chosen in the menu, enum Extra; it opens once the menu has closed. */
u32 option_pages_extra(void);

/* The song chosen in the music test, which goes on in the menu and on the title screen, or else `song` */
u32 option_pages_song(u32 song);
bool32 option_pages_play_song(void);
void option_pages_end_song(void);

/* L and R turn the pages. Returns whether there is nothing left to do for the menu in this frame. */
bool32 option_pages_update(struct OptionsMenu *menu);

/* Draws the texts of a page, or only the page number on the menu's own page */
void option_pages_draw(struct OptionsMenu *menu);

/* Each platform has its own of these. */
bool32 platform_has_option(u32 option);
u32 platform_option_value(u32 option);
const char *platform_option_name(u32 option); /* of its value, as in the settings file */
void platform_option_step(u32 option, s32 step);
void platform_options_save(void);

#endif /* GUARD_PLATFORM_OPTIONS_H */
