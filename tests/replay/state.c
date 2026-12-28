/* The game's side of the player: a checksum of its state, a line about it, and the orders in a recording */

#include "global.h"
#include "math/mt19937.h"
#include "platform/view.h"
#include "script/script_vars.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/sys.h"
#include "player.h"

#define FLAG_WORDS (0x960 / 32)
#define SUM(v)     (sum = (sum ^ (u32)(v)) * 16777619u)

extern int sprintf(char *to, const char *format, ...);
extern u32 gLerpRandSeed;

int gReplaysOld;
u32 gReplaySum = 2166136261u;
struct Room *gRoomNow;
int gRoomTicks;
int gDraws;
unsigned int gPictureSum;
unsigned int gSoundSum;
int gHears;

void __real_room_update(struct Room *room);
void __real_video_draw_line(u32 y, u16 *picture);
void __real_video_end_picture(u16 *picture);
u32 __real_sound_render(s16 (*out)[2]);

void __wrap_room_update(struct Room *room)
{
    gRoomNow = room;
    gRoomTicks++;
    __real_room_update(room);
}

void __wrap_video_draw_line(u32 y, u16 *picture)
{
    if (gDraws)
        __real_video_draw_line(y, picture);
}

void __wrap_video_end_picture(u16 *picture)
{
    if (gDraws)
        __real_video_end_picture(picture);
}

u32 __wrap_sound_render(s16 (*out)[2])
{
    u32 count;
    u32 sum = gSoundSum;
    u32 i;

    if (!gHears)
        return 0;
    count = __real_sound_render(out);
    for (i = 0; i < count; i++)
    {
        SUM((u16)out[i][0]);
        SUM((u16)out[i][1]);
    }
    gSoundSum = sum;
    return count;
}

void __wrap_platform_save(const u8 *data, u32 size)
{
}

void state_look(const u16 *picture)
{
    u32 sum = 0;
    u32 i;

    if (picture != NULL)
        for (i = 0; i < gViewWidth * gViewHeight; i++)
            SUM(picture[i] & 0x7FFF);
    gPictureSum = sum;
}

static bool32 is_in_room(void)
{
    return gRoomNow != NULL && gRoomNow->phase >= ROOM_ENTER && gRoomNow->phase <= ROOM_FILL_WATER &&
           gRoomNow->front != NULL;
}

void state_sum(void)
{
    u32 sum = gReplaySum;
    int i;

    SUM(gSys.updateCount);
    SUM(gLerpRandSeed);
    if (gSys.mt != NULL)
    {
        SUM(gSys.mt->state[0]);
        SUM(gSys.mt->left);
    }
    if (gGameVars != NULL)
        for (i = 0; i < FLAG_WORDS; i++)
            SUM(gGameVars->flags[i]);
    if (gParty != NULL)
    {
        SUM(gParty->coins);
        for (i = 0; i < 2; i++)
        {
            SUM(gParty->bros[i].hp);
            SUM(gParty->bros[i].bp);
        }
    }
    if (is_in_room())
    {
        SUM(gRoomNow->room);
        for (i = 0; i < 2; i++)
        {
            struct FieldObj *bro = gRoomNow->entries[i];

            SUM(bro->posX);
            SUM(bro->posY);
            SUM(bro->posZ);
            SUM(bro->zOffset);
        }
    }
    gReplaySum = sum;
}

void state_describe(char *to)
{
    to += sprintf(to, "updates=%u seed=%08x", (unsigned)gSys.updateCount, (unsigned)gLerpRandSeed);
    if (gSys.mt != NULL)
        to += sprintf(to, " random=%08x/%d", (unsigned)gSys.mt->state[0], (int)gSys.mt->left);
    if (gGameVars != NULL)
    {
        u32 sum = 0;
        int i;

        for (i = 0; i < FLAG_WORDS; i++)
            SUM(gGameVars->flags[i]);
        to += sprintf(to, " flags=%08x", (unsigned)sum);
    }
    if (gParty != NULL)
        to += sprintf(to, " hp=%d,%d bp=%d,%d coins=%d", gParty->bros[0].hp, gParty->bros[1].hp, gParty->bros[0].bp,
                      gParty->bros[1].bp, (int)gParty->coins);
    if (gRoomNow != NULL)
        to += sprintf(to, " phase=%d", (int)gRoomNow->phase);
    if (is_in_room())
        sprintf(to, " room=%03x mario=%d,%d,%d luigi=%d,%d,%d", (int)gRoomNow->room, (int)gRoomNow->entries[0]->posX,
                (int)gRoomNow->entries[0]->posY, (int)(gRoomNow->entries[0]->posZ + gRoomNow->entries[0]->zOffset),
                (int)gRoomNow->entries[1]->posX, (int)gRoomNow->entries[1]->posY,
                (int)(gRoomNow->entries[1]->posZ + gRoomNow->entries[1]->zOffset));
}

static void strengthen(int hp, int power)
{
    int i;

    for (i = 0; i < 2; i++)
    {
        struct BroStats *bro = &gParty->bros[i];

        if (bro->maxHpBase < hp)
        {
            bro->maxHp += hp - bro->maxHpBase;
            bro->maxHpBase = hp;
        }
        if (bro->powBase < power)
        {
            bro->pow += power - bro->powBase;
            bro->powBase = power;
        }
        if (bro->defBase < power)
        {
            bro->def += power - bro->defBase;
            bro->defBase = power;
        }
        bro->hp = bro->maxHp;
        bro->bp = bro->maxBp;
    }
}

/* The Magikoopas' script had other forms while the story was recorded (rom_data_fix_scripts): any of six slots, the
 * original, and the one the port has now. */
static void choose_spell_script(int form)
{
    u8 *script = (u8 *)SPELL_SCRIPT;
    u32 to = form == 2 ? 0x8CE0000 : SPELL_SCRIPT;
    int i;

    script[6] = (form == 0 ? 6 : 5) << 2;
    script[18] = form == 0 ? 0 : 1 << 4;
    for (i = 0; i < 4; i++)
        script[35 + i] = to >> 8 * i;
}

void state_order(int order, int a, int b, int c)
{
    switch (order)
    {
    case ORDER_STRONG:
        strengthen(a, b);
        break;
    case ORDER_SPELL:
        choose_spell_script(a);
        break;
    case ORDER_LOOK:
        view_set_size(b, c);
        break;
    case ORDER_OLD:
        gReplaysOld = a;
        break;
    }
}
