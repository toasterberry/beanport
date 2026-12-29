#ifndef GUARD_PLATFORM_WINDOW_H
#define GUARD_PLATFORM_WINDOW_H

#include <SDL3/SDL.h>
#include "gba/types.h"

/* The window and how the picture is scaled into it */

/* A size of 0 is for the user's own window; any other is for tests, and nothing appears on the desktop. */
bool window_open(int width, int height);

void window_show(const u16 *pixels);
/* The next pictures are lighter, as a sign that something was done */
void window_flash(void);

void window_handle_event(const SDL_Event *event);

/* With "view = auto" the view takes the shape of the window. */
void window_choose_view(void);

/* After a change of the settings */
void window_use_settings(void);

/* How long the screen shows a picture, in nanoseconds; 0 if that isn't known */
Uint64 window_period(void);

/* What the window shows, as a bitmap */
void window_save(const char *path);

#endif /* GUARD_PLATFORM_WINDOW_H */
