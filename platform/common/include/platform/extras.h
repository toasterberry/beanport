#ifndef GUARD_PLATFORM_EXTRAS_H
#define GUARD_PLATFORM_EXTRAS_H

#include "gba/types.h"

/* What is in the ROM but nothing in the game opens. The options menu does, and the title comes back after it. */
enum Extra
{
    EXTRA_NONE,
    EXTRA_OLD_CART, /* the earlier mine cart game; START leaves it */
    EXTRA_DEBUG     /* the debug menu; B leaves it */
};

void extra_open(u32 extra);

#endif /* GUARD_PLATFORM_EXTRAS_H */
