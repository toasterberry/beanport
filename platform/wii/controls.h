#ifndef GUARD_WII_CONTROLS_H
#define GUARD_WII_CONTROLS_H

#include <gctypes.h>
#include <stdbool.h>

void controls_open(void);

/* The keys held, as in REG_KEYINPUT but 1 for those pressed, KEY_SKIP and KEY_HOME. Exits with the console's buttons. */
u32 controls_read(void);

void controls_rumble(bool isOn);

#endif /* GUARD_WII_CONTROLS_H */
