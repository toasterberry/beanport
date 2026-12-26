#ifndef GUARD_PLATFORM_CONTROLS_H
#define GUARD_PLATFORM_CONTROLS_H

#include <SDL3/SDL.h>
#include <stdio.h>
#include "gba/types.h"

/* The keyboard and the gamepad. Which key is which is in the settings file, with the names that SDL gives them. */

/* text: "key_a = X or Keypad 5" or "pad_a = east or lefttrigger" */
void controls_set(const char *text);
void controls_write(FILE *file);

void controls_handle_event(const SDL_Event *event);

/* The keys of the GBA that are held, as in REG_KEYINPUT but 1 for pressed, and KEY_SKIP */
u32 controls_read(void);

/* In every frame */
void controls_rumble(bool on);

#endif /* GUARD_PLATFORM_CONTROLS_H */
