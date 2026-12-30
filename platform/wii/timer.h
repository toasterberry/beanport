#ifndef GUARD_WII_TIMER_H
#define GUARD_WII_TIMER_H

#include <stdbool.h>

/* How long the frames take, without the wait for the TV. With "timer = on" in mlss.ini. */

/* When the work on the next frame starts */
void timer_start(void);

/* When the picture is drawn, but not yet with the graphics chip */
void timer_drawn(void);

/* When the picture is ready; or without one, isLate if there was no time for it */
void timer_stop(bool hasPicture, bool isLate);

/* "average worst dropped": milliseconds in the last second, and pictures left out since the start */
const char *timer_text(void);

/* All seconds so far */
void timer_write(const char *path);

#endif /* GUARD_WII_TIMER_H */
