#include "global.h"
#include "platform/cutscene.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/text_obj.h"

#define SPEED       16
#define PAUSE_MAX   40 /* frames without the field's scripts, while the room changes */
#define ACTING_KEYS (A_BUTTON | B_BUTTON | DPAD_ANY)

u8 gTextSpeed;
bool8 gSkipHeld;

static bool8 sSkips;
static bool8 sAsksKeys;
static u8 sFramesLeft; /* until the cutscene counts as over */
static u8 sFrame;

bool32 cutscene_is_skipped(void)
{
    return sSkips;
}

bool32 cutscene_next_frame(void)
{
    if (sFramesLeft > 0)
        sFramesLeft--;
    sSkips = gSkipHeld && sFramesLeft > 0;
    sFrame = sSkips ? (sFrame + 1) % SPEED : 0;
    return sFrame == 0;
}

void cutscene_asks_keys(void)
{
    sAsksKeys = TRUE;
}

static bool32 text_has_choice(void)
{
    return EXISTS(gFieldText) && gFieldText->state->openBoxes != 0 && gFieldText->state->waitsForKey &&
           gTextCursor->count > 1;
}

void cutscene_field_ran(void)
{
    if ((gSys.keyMask & ACTING_KEYS) || sAsksKeys || text_has_choice())
        sFramesLeft = 0;
    else
        sFramesLeft = PAUSE_MAX;
    sAsksKeys = FALSE;
}
