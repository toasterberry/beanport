/* Where the bot looks into the game, besides tests/replay/state.c. Snapshots hold the variables of these two files. */

#include "global.h"
#include "struct/rope_jump.h"

struct BorderJump *gBorderJump;
int gBorderJumpTicks;

void __real_border_jump_step(struct BorderJump *game);

void __wrap_border_jump_step(struct BorderJump *game)
{
    gBorderJump = game;
    gBorderJumpTicks++;
    __real_border_jump_step(game);
}
