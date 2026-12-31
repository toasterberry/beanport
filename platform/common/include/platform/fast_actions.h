#ifndef GUARD_PLATFORM_FAST_ACTIONS_H
#define GUARD_PLATFORM_FAST_ACTIONS_H

#include "gba/types.h"

/* What gFastActions (platform/cutscene.h) changes in the game's rules and scripts */

struct BroStats;
struct ScriptThread;

/* Bros. Attacks (0-8) start at level 3: those a bro has in a new game, and the one it is about to learn. */
void bros_level_begin(struct BroStats *bro);
void bros_level_learn(struct BroStats *bro, u32 attack);

/* A level that a script has chosen for a lesson isn't kept. */
void bros_level_teach(bool32 isTaught);
bool32 bros_level_is_taught(void);

/* After buying, the shopkeeper doesn't ask again: the thread's texts are left out, and its choice is to leave. */
void shop_leave(const struct ScriptThread *thread, bool32 buys);
bool32 shop_skips_command(const struct ScriptThread *thread);
void shop_forget(void);

#endif /* GUARD_PLATFORM_FAST_ACTIONS_H */
