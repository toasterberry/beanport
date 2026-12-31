#include "global.h"
#include "platform/cutscene.h"
#include "platform/fast_actions.h"
#include "script/script_commands.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/text_obj.h"

#define ATTACKS      9
#define LEVEL_3      2
#define CHOICE_LEAVE 2

static bool8 sLevelIsTaught;
static u8 sShopThread; /* its number + 1 */

static bool32 bro_knows(const struct BroStats *bro, u32 attack)
{
    const u32 known[] = {bro->brosJump, bro->brosHammer, bro->brosHand};

    return known[attack / 3] >> attack % 3 & 1;
}

static void set_highest_level(struct BroStats *bro, u32 attack)
{
    bro->brosLevels = (bro->brosLevels & ~(3 << attack * 2)) | LEVEL_3 << attack * 2;
}

void bros_level_begin(struct BroStats *bro)
{
    u32 i;

    for (i = 0; gFastActions && i < ATTACKS; i++)
        if (bro_knows(bro, i))
            set_highest_level(bro, i);
}

void bros_level_learn(struct BroStats *bro, u32 attack)
{
    if (gFastActions && attack < ATTACKS && !bro_knows(bro, attack))
        set_highest_level(bro, attack);
}

void bros_level_teach(bool32 isTaught)
{
    sLevelIsTaught = isTaught;
}

bool32 bros_level_is_taught(void)
{
    return gFastActions && sLevelIsTaught;
}

static u32 thread_number(const struct ScriptThread *thread)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(gFieldScript->threads); i++)
        if (thread == &gFieldScript->threads[i])
            return i + 1;
    return 0;
}

void shop_leave(const struct ScriptThread *thread, bool32 buys)
{
    sShopThread = gFastActions && buys ? thread_number(thread) : 0;
}

bool32 shop_skips_command(const struct ScriptThread *thread)
{
    if (sShopThread == 0 || thread_number(thread) != sShopThread)
        return FALSE;

    switch (thread->command)
    {
    case CMD_SPEECH_BOX:
    case CMD_WAIT_TEXT:
        return TRUE;
    case CMD_SET_VAR_CHOICE:
        gTextCursor->choice = CHOICE_LEAVE;
        return FALSE;
    case CMD_RETURN:
    case CMD_END:
        sShopThread = 0;
        return FALSE;
    default:
        return FALSE;
    }
}

void shop_forget(void)
{
    sShopThread = 0;
}
