#ifndef GUARD_WII_SCREEN_H
#define GUARD_WII_SCREEN_H

#include <gccore.h>
#include <stdbool.h>

#include "../host/settings.h"

void screen_open(void);

/* After a change of the view or of the TV mode */
void screen_use_settings(void);

/* pixels: gViewWidth x gViewHeight; waits for the TV */
void screen_show(const u16 *pixels);

/* Pictures per second: 50 or 60 */
u32 screen_rate(void);

bool screen_can_show(enum TvMode mode);

/* For messages */
GXRModeObj *screen_mode(void);
u32 *screen_framebuffer(void);

#endif /* GUARD_WII_SCREEN_H */
