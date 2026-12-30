#include "global.h"
#include "platform/cutscene.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/text_obj.h"

#define SPEED       16
#define PAUSE_MAX   40 /* frames without the field's scripts, while the room changes */
#define ACTING_KEYS (A_BUTTON | B_BUTTON | DPAD_ANY)
#define HOLD_FRAMES 20 /* until A counts as held */
#define PAGE_FRAMES 6

u8 gTextSpeed;
bool8 gSkipHeld;

static bool8 sSkips;
static u8 sSaveFrames; /* until the save menu counts as done writing */
static bool8 sAsksKeys;
static u8 sFramesLeft; /* until the cutscene counts as over */
static u8 sFrame;
static u8 sHeldFrames;
static u8 sPageFrames;
static u8 sPageWaits; /* the page waited in this frame or the one before */

bool32 text_is_hurried(void)
{
    return gTextSpeed != TEXT_SPEED_ORIGINAL && sHeldFrames >= HOLD_FRAMES;
}

bool32 text_page_is_over(void)
{
    if (sPageWaits == 0)
        sPageFrames = 0;
    sPageWaits = 2;
    if (!text_is_hurried() || ++sPageFrames < PAGE_FRAMES)
        return FALSE;
    sPageFrames = 0;
    return TRUE;
}

static void count_held_frames(void)
{
    if (!(gSys.keys[0].held & A_BUTTON))
        sHeldFrames = 0;
    else if (sHeldFrames < HOLD_FRAMES)
        sHeldFrames++;
    if (sPageWaits > 0)
        sPageWaits--;
}

bool32 cutscene_is_skipped(void)
{
    return sSkips;
}

bool32 cutscene_next_frame(void)
{
    count_held_frames();
    if (sFramesLeft > 0)
        sFramesLeft--;
    sSkips = (gSkipHeld && sFramesLeft > 0) || (sSaveFrames > 0 && gTextSpeed != TEXT_SPEED_ORIGINAL);
    if (sSaveFrames > 0)
        sSaveFrames--;
    sFrame = sSkips ? (sFrame + 1) % SPEED : 0;
    return sFrame == 0;
}

void cutscene_saves(void)
{
    sSaveFrames = 2; /* writing a part takes two */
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
