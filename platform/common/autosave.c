#include "global.h"
#include "agb/eeprom.h"
#include "field/room_build.h"
#include "menu/file_select.h"
#include "platform/autosave.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "system/save.h"

#define CALM_FRAMES 30
#define NO_ROOM     0xFFFF

bool8 gAutosaves;

static u16 sSavedRoom = NO_ROOM;
static u8 sCalmFrames;

static bool32 bro_stands(const struct FieldObj *bro)
{
    return bro->active && !bro->u.bro.busy && bro->standingOn == -1 && !bro->jumpRuns && !bro->airborne &&
           !(bro->moved & OBJ_MOVED_UP_DOWN);
}

static bool32 room_is_calm(const struct Room *room)
{
    if (room->phase != ROOM_PLAY || room->inTransition || room->entering || !room->playerSteers || !room->together ||
        room->changingPlaces || room->flying || room->inAction || room->leftBro != NO_BRO_LEFT ||
        room->pairMove != PAIR_MOVE_NONE)
        return FALSE;
    if ((gSys.keyMask & DPAD_ANY) != DPAD_ANY || !(gSys.keyMask & A_BUTTON) || gScreenTimer->shown ||
        (EXISTS(gFieldText) && gFieldText->state->openBoxes != 0))
        return FALSE;
    return bro_stands(room->front) && bro_stands(room->back);
}

static void write_blocks(u32 first, u32 count)
{
    u16 *data = (u16 *)gSaveFile + first * (EEPROM_BLOCK_SIZE / 2);
    u32 i;

    for (i = 0; i < count; i++)
        eeprom_write_block_wait(first + i, data + i * (EEPROM_BLOCK_SIZE / 2));
}

void autosave_update(struct Room *room)
{
    if (room->startsBattle)
        sSavedRoom = NO_ROOM;
    else if (room->firstLoad && room->phase == ROOM_ENTER)
        sSavedRoom = room->fromSave ? room->room : NO_ROOM;

    sCalmFrames = gAutosaves && sSavedRoom != room->room && room_is_calm(room) ? sCalmFrames + 1 : 0;
    if (sCalmFrames < CALM_FRAMES)
        return;

    sCalmFrames = 0;
    sSavedRoom = room->room;
    room_write_save(room);
    save_slot_update(SAVE_SLOT_STORE);
    write_blocks(SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT), SAVE_SLOT_BLOCKS);
    write_blocks(0, 1);
}
