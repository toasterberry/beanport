#ifndef GUARD_PLATFORM_BONUS_HINT_H
#define GUARD_PLATFORM_BONUS_HINT_H

#include "gba/types.h"

/* At a level up: stars beside the stats whose roulette has the highest numbers on average */

extern bool8 gHintsBonus;

void bonus_hint_show(u32 hero);
void bonus_hint_hide(void);

#endif /* GUARD_PLATFORM_BONUS_HINT_H */
