#ifndef GUARD_PLATFORM_HOME_MENU_H
#define GUARD_PLATFORM_HOME_MENU_H

#include "gba/types.h"

#define KEY_HOME 0x800 /* beyond those of REG_KEYINPUT and the key for skipping */

enum HomeChoice
{
    HOME_CONTINUE,
    HOME_TITLE,
    HOME_EXIT,
    HOME_CHOICES,
    HOME_NOTHING = HOME_CHOICES
};

/* pixels: the picture of the game that stays behind the menu */
void home_menu_open(const u16 *pixels);

/* pressed: as in REG_KEYINPUT and KEY_HOME, 1 for keys that weren't held before. Returns what was chosen. */
enum HomeChoice home_menu_update(u32 pressed);

const u16 *home_menu_picture(void);

#endif /* GUARD_PLATFORM_HOME_MENU_H */
