#ifndef GUARD_PLATFORM_HIT_TOTAL_H
#define GUARD_PLATFORM_HIT_TOTAL_H

#include "gba/types.h"

/* With gHelpsPlay: after a Bros. Attack that has hit more than once, the damage of all hits together */

void hit_total_start(bool32 isBrosAttack);
void hit_total_add(s32 damage);
void hit_total_end(void);
void hit_total_draw(u16 *picture);

#endif /* GUARD_PLATFORM_HIT_TOTAL_H */
