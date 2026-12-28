/* The part of the bot that knows the game's structures */

#include "global.h"
#include "script/script_vars.h"
#include "struct/battle_params.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/map_tile.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/rope_jump.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "bot.h"
#include "tests/replay/player.h"

#define KIND(obj)      ((obj)->spriteKind & 0xFFFF)
#define KIND_WHIRLWIND 0x8020
#define KIND_STATUE    0x8023
#define KIND_ROCK      0x803F /* some are statues */
#define FLAG_WORDS     (0x960 / 32)
#define HASH(v)        (hash = (hash ^ (u32)(v)) * 16777619u)

extern struct Room *gRoomNow;
extern int gRoomTicks;
extern struct BorderJump *gBorderJump;
extern int gBorderJumpTicks;

extern void *fopen(const char *path, const char *mode);
extern int fclose(void *file);
extern int fscanf(void *file, const char *format, ...);
extern int sprintf(char *to, const char *format, ...);

/* ==========================================================================
 * What scripts.py has found in the ROM
 * ========================================================================== */

static struct Door
{
    int room, to, x, y;
} sDoors[2048]; /* places whose scripts lead to another room */
static int sDoorCount;
static u32 sTempFlags[FLAG_WORDS]; /* switches that some script turns off again: no progress */

void game_read_lists(const char *dir)
{
    char path[1024];
    void *file;
    int flag;

    sprintf(path, "%s/doors.txt", dir);
    file = fopen(path, "r");
    while (file != NULL && sDoorCount < 2048 &&
           fscanf(file, "%x %x %d %d", &sDoors[sDoorCount].room, &sDoors[sDoorCount].to, &sDoors[sDoorCount].x,
                  &sDoors[sDoorCount].y) == 4)
        sDoorCount++;
    if (file != NULL)
        fclose(file);

    sprintf(path, "%s/temp.txt", dir);
    file = fopen(path, "r");
    while (file != NULL && fscanf(file, "%x", &flag) == 1)
        if (flag < 0x700)
            sTempFlags[flag / 32] |= 1u << flag % 32;
    if (file != NULL)
        fclose(file);
}

/* All ways out of a room: room | direction << 12 | upper floor << 15 | cells << 16; returns their number */
int game_room_exits(int room, int *to, int max)
{
    struct RoomExit *exit = room_get_exits(room);
    int n = 0;
    int i;

    for (i = 0; i < sDoorCount; i++)
        if (sDoors[i].room == room && n < max)
            to[n++] = sDoors[i].to | sDoors[i].x << 16 | sDoors[i].y << 24;
    if (exit == NULL)
        return n;
    for (;; exit++)
    {
        if (n < max)
            to[n++] = exit->room | exit->dir << 12 | (exit->upperFloor != 0) << 15 | exit->left << 16 | exit->top << 24;
        if (exit->last || n == max)
            return n;
    }
}

/* ==========================================================================
 * The state after a frame
 * ========================================================================== */

/* Scripts that go on while the player walks about */
int gFreeButScript;
static u32 sBackground[256];
static int sBackgroundCount;

static bool32 is_background(uptr script)
{
    int i;

    for (i = 0; i < sBackgroundCount; i++)
        if (sBackground[i] == (u32)script)
            return TRUE;
    return FALSE;
}

void game_learn_background(void)
{
    int i;

    for (i = 1; i < 3; i++)
    {
        struct ScriptThread *thread = &gFieldScript->threads[i];

        if ((thread->flags & SCRIPT_RUNNING) && !is_background(thread->cmdStart) && sBackgroundCount < 256)
            sBackground[sBackgroundCount++] = thread->cmdStart;
    }
}

static void state_of_bros(struct BotState *s)
{
    struct FieldObj *front = gRoomNow->front;
    struct FieldObj *back = gRoomNow->back;

    s->x = front->posX;
    s->y = front->posY;
    s->z = front->posZ;
    s->h = front->zOffset;
    s->bx = back->posX;
    s->by = back->posY;
    s->bz = back->posZ;
    s->bh = back->zOffset;
    s->busy = front->u.bro.busy;
    s->jumps = front->jumpFrame != -1 || back->jumpFrame != -1;
    s->contact = front->u.bro.contactIndex;
    s->contactTrigger = front->u.bro.contactTrigger;
}

void game_state(struct BotState *s, int lastTicks)
{
    int i;

    memset(s, 0, sizeof(*s));
    s->ticks = gRoomTicks;
    s->inRoom = gRoomTicks != lastTicks && gRoomNow != NULL;
    if (gGameVars != NULL)
    {
        u32 hash = 2166136261u;

        for (i = 0; i < FLAG_WORDS; i++)
            HASH(gGameVars->flags[i]);
        s->flagsHash = hash;
    }
    if (!s->inRoom)
        return;

    s->room = gRoomNow->room;
    s->phase = gRoomNow->phase;
    s->steers = gRoomNow->playerSteers;
    s->leader = gRoomNow->leader;
    s->together = gRoomNow->together;
    s->pairMove = gRoomNow->pairMove;
    s->entries = gRoomNow->entryCount;
    s->mapW = gRoomNow->mapWidth;
    s->mapH = gRoomNow->mapHeight;
    if (gRoomNow->front != NULL && gRoomNow->phase >= ROOM_ENTER && gRoomNow->phase <= ROOM_FILL_WATER)
        state_of_bros(s);
    if (gFieldScript != NULL)
        for (i = 0; i < 4; i++)
            s->threads |= (gFieldScript->threads[i].flags & SCRIPT_RUNNING) << i;
    s->keyMask = gSys.keyMask;
    s->roomFlags = gGameVars != NULL ? gGameVars->roomFlags[0] : 0;
    s->calm = gRoomNow->phase == ROOM_PLAY && gRoomNow->playerSteers && !s->busy && !gRoomNow->inTransition &&
              !gRoomNow->changingPlaces && (s->keyMask & 0xF0) == 0xF0;

    gFreeButScript = 0;
    if (s->calm)
        for (i = 1; i < 3; i++)
            if ((s->threads >> i & 1) && !is_background(gFieldScript->threads[i].cmdStart))
                gFreeButScript = 1;
    if (gFreeButScript)
        s->calm = 0;
}

int game_is_in_battle(void)
{
    return gRoomNow != NULL && gRoomNow->phase == ROOM_BATTLE;
}

int game_is_in_menu(void)
{
    return gRoomNow != NULL && (gRoomNow->phase == ROOM_MENU || gRoomNow->phase == ROOM_SAVE_MENU ||
                                gRoomNow->phase == ROOM_MAP);
}

int game_has_party(void)
{
    return gParty != NULL && gRoomNow != NULL && gRoomNow->phase == ROOM_PLAY;
}

/* ==========================================================================
 * Switches and variables
 * ========================================================================== */

int game_flag(int n)
{
    return gGameVars == NULL ? 0 : test_flag(gGameVars->roomFlags, NULL, n);
}

void game_copy_flags(unsigned *to, unsigned char *vars)
{
    int i;

    for (i = 0; i < 0x1B60 / 32; i++)
        to[i] = gGameVars->flags[i];
    for (i = 0; i < 0x128; i++)
        vars[i] = gGameVars->vars8[i];
    for (i = 0; i < 0x80; i++)
        vars[0x128 + i] = ((u8 *)gGameVars->vars16)[i];
}

/* How many of the story's switches are on */
int game_progress(void)
{
    int n = 0;
    int i;

    for (i = 0; i < 0x700 / 32; i++)
    {
        u32 left = gGameVars->flags[i] & ~sTempFlags[i];

        for (; left != 0; left &= left - 1)
            n++;
    }
    return n;
}

unsigned game_vars_hash(void)
{
    u32 hash = 2166136261u;
    int i;

    for (i = 0; i < 0x128; i++)
        HASH(gGameVars->vars8[i]);
    return hash;
}

/* Which objects are there */
unsigned game_objs_hash(void)
{
    u32 there = 0;
    int i;

    for (i = 0; gRoomNow != NULL && i < gRoomNow->entryCount && i < 32; i++)
    {
        struct FieldObj *obj = gRoomNow->entries[i];

        if (obj->active && obj->type != FIELD_OBJ_ENEMY && obj->type != FIELD_OBJ_BLOCK)
            there |= 1u << i;
    }
    return there;
}

/* Where the scripts are */
unsigned game_script_hash(void)
{
    u32 hash = 2166136261u;
    int i;

    if (gFieldScript == NULL || gRoomNow == NULL)
        return 0;
    for (i = 0; i < 3; i++)
        HASH(gFieldScript->threads[i].pc);
    for (i = 0; i < gRoomNow->entryCount && i < 32; i++)
        if (gRoomNow->entries[i] != NULL)
            HASH(gRoomNow->entries[i]->ai.thread.pc);
    return hash;
}

/* ==========================================================================
 * The room
 * ========================================================================== */

int game_exits(struct BotBox *out)
{
    struct RoomExit *exit = gRoomNow->exits;
    int n = 0;

    if (exit == NULL)
        return 0;
    for (;; exit++)
    {
        out->left = exit->left;
        out->top = exit->top;
        out->right = exit->right;
        out->bottom = exit->bottom;
        out->kind = exit->dir;
        out->id = exit->room;
        out->upper = exit->upperFloor;
        out->x = exit->cellX;
        out->y = exit->cellY;
        out++;
        n++;
        if (exit->last || n == 32)
            return n;
    }
}

int game_zones(struct BotBox *out)
{
    struct RoomZoneTable *table = gRoomNow->zoneTable;
    struct RoomZone *zone;
    int n;

    if (table == NULL)
        return 0;
    zone = FIRST_ZONE(table);
    for (n = 0; n < table->count && n < 64; n++, zone++, out++)
    {
        out->left = zone->cellX;
        out->top = zone->cellY;
        out->right = zone->cellX + zone->width;
        out->bottom = zone->cellY + zone->depth;
        out->kind = zone->trigger & 3;
        out->x = zone->z;
        out->y = zone->height;
        out->id = zone->script[0] | zone->script[1] << 8 | zone->script[2] << 16 | zone->script[3] << 24;
    }
    return n;
}

int game_objs(struct BotObj *out)
{
    int i;

    for (i = 0; i < gRoomNow->entryCount && i < 32; i++, out++)
    {
        struct FieldObj *obj = gRoomNow->entries[i];

        out->type = obj->type;
        out->x = obj->posX;
        out->y = obj->posY;
        out->z = obj->posZ;
        out->h = obj->zOffset;
        out->active = obj->active;
        out->visible = obj->visible;
        out->solid = obj->solidToBros;
        out->trigger = obj->trigger;
        out->touchable = obj->touchable;
        out->interacts = obj->interacts;
        out->width = obj->boxWidth;
        out->depth = obj->boxDepth;
        out->height = obj->boxHeight;
        out->kind = obj->spriteKind;
        out->script = obj->defWord1.word;
    }
    return i;
}

/* A cell's floor | height << 8 | upper end of its block << 16, or -1 */
int game_heights(int cx, int cy, int *kind)
{
    struct FieldMap *map = gRoomNow->map;
    struct MapTile *tile;

    if (map == NULL || map->grid == NULL || cx < 0 || cy < 0 || cx >= map->gridCols || cy >= map->gridRows)
        return -1;
    tile = &map->gridTiles[map->grid[cy * map->gridCols + cx]];
    *kind = tile->kind | tile->blockShape << 4 | tile->floorSlope << 8 | tile->layers << 12 | tile->openTop << 14;
    return tile->floor << tile->doubled | (tile->height << tile->doubled) << 8 | (tile->top << tile->doubled) << 16;
}

/* ==========================================================================
 * What the bros can do
 * ========================================================================== */

/* The action button of the bro in front (0) or behind (1) */
int game_button(int which, int *key, int *switchKey)
{
    struct BroButtonState *button = (which ? gRoomNow->back : gRoomNow->front)->u.bro.button;

    *key = button->key;
    *switchKey = button->switchKey;
    return button->blocked ? -1 - button->action : button->action;
}

/* A technique is at the point where the button counts. */
int game_press_now(void)
{
    int action = gRoomNow->back->action;

    if (action == BRO_HIGH_JUMP_SPRING)
        return gRoomNow->curveStep >= 8 && gRoomNow->curveStep <= 14;
    return action == BRO_SPIN_READY;
}

int game_technique(void)
{
    return gRoomNow->back->action > BRO_SWIM || gRoomNow->front->action > BRO_SWIM;
}

static bool32 is_near(s32 a, s32 b, s32 distance)
{
    return a - b > -distance && a - b < distance;
}

/* A block to hit above the bro in front */
int game_block_above(void)
{
    struct FieldObj *front = gRoomNow->front;
    int i;

    for (i = gRoomNow->blockStart; i < gRoomNow->blockStart + gRoomNow->blockCount; i++)
    {
        struct FieldObj *obj = gRoomNow->entries[i];

        if (obj->active && obj->u.block.hittable && is_near(obj->posX, front->posX, 0xA00) &&
            is_near(obj->posY, front->posY, 0xA00))
            return 1;
    }
    return 0;
}

static bool32 is_rock(struct FieldObj *obj)
{
    return obj->active && obj->solidToBros && (KIND(obj) == 0x803C || KIND(obj) == 0x801E || KIND(obj) == KIND_ROCK);
}

int game_rocks(void)
{
    int n = 0;
    int i;

    for (i = 2; i < gRoomNow->entryCount && i < 32; i++)
        n += gRoomNow->entries[i] != NULL && is_rock(gRoomNow->entries[i]);
    return n;
}

/* Something for the hammer near the front bro: rocks and what has a script for blows */
int game_hammer_near(void)
{
    struct FieldObj *front = gRoomNow->front;
    int i;

    for (i = 2; i < gRoomNow->entryCount && i < 32; i++)
    {
        struct FieldObj *obj = gRoomNow->entries[i];

        if (obj == NULL || !obj->active || KIND(obj) == KIND_ROCK)
            continue;
        if ((is_rock(obj) || (obj->trigger == 4 && obj->touchable)) && is_near(obj->posX, front->posX, 0x2800) &&
            is_near(obj->posY, front->posY, 0x2800))
            return 1;
    }
    return 0;
}

/* The cell of the nearest statue that wants water, x | y << 8, or -1 */
int game_statue(void)
{
    int best = -1;
    s32 bestDistance = 0x7FFFFFFF;
    int i;

    for (i = 2; i < gRoomNow->entryCount; i++)
    {
        struct FieldObj *obj = gRoomNow->entries[i];
        s32 dx;
        s32 dy;

        if (obj == NULL || !obj->active || !(KIND(obj) == KIND_STATUE || (KIND(obj) == KIND_ROCK && obj->solidToBros)))
            continue;
        dx = (obj->posX - gRoomNow->front->posX) >> 12;
        dy = (obj->posY - gRoomNow->front->posY) >> 12;
        if (dx * dx + dy * dy < bestDistance)
        {
            bestDistance = dx * dx + dy * dy;
            best = (obj->posX >> 12 & 255) | (obj->posY >> 12 & 255) << 8;
        }
    }
    return best;
}

/* The lift of two blocks: whose turn it is, 0: A, 1: B; -1: not on it */
int game_lift(void)
{
    int i;

    for (i = 0; gFieldScript != NULL && i < 3; i++)
    {
        struct ScriptThread *thread = &gFieldScript->threads[i];

        if ((thread->flags & SCRIPT_RUNNING) && thread->pc >= 0x827F0C0 && thread->pc < 0x827F900)
            return !game_flag(0x369);
    }
    return -1;
}

/* Whether a whirlwind holds the front bro, waiting for A and a direction */
int game_riding(void)
{
    int i;

    if (gRoomNow == NULL || gRoomNow->phase != ROOM_PLAY || gRoomNow->front->zOffset < 0x3000)
        return 0;
    for (i = 2; i < gRoomNow->entryCount; i++)
    {
        struct FieldObj *obj = gRoomNow->entries[i];

        if (obj != NULL && obj->active && KIND(obj) == KIND_WHIRLWIND &&
            is_near(obj->posX, gRoomNow->front->posX, 0x400) &&
            is_near(obj->posY, gRoomNow->front->posY, 0x400))
            return 1;
    }
    return 0;
}

/* The distance in pixels of the whirlwind that the front bro would meet spinning towards dx, dy (-1 to 1); 0: none */
int game_whirlwind(int dx, int dy)
{
    struct FieldObj *front = gRoomNow->front;
    int best = 0;
    int i;

    for (i = 2; i < gRoomNow->entryCount; i++)
    {
        struct FieldObj *obj = gRoomNow->entries[i];
        s32 x;
        s32 y;
        s32 along;
        s32 off;

        if (obj == NULL || !obj->active || KIND(obj) != KIND_WHIRLWIND)
            continue;
        if (obj->posZ + obj->zOffset < front->posZ || obj->posZ + obj->zOffset > front->posZ + 0xA000)
            continue;
        x = (obj->posX - front->posX) >> 8;
        y = (obj->posY - front->posY) >> 8;
        along = x * dx + y * dy;
        off = x * dy - y * dx;
        if (dx != 0 && dy != 0)
        {
            along /= 2;
            off /= 2;
        }
        if (along > 16 && along < 210 && off > -14 && off < 14 && (best == 0 || along < best))
            best = along;
    }
    return best;
}

/* The guardian's challenge in room 047: it runs, the hits so far, both stand on a pillar */
void game_arena(int *on, int *hit, int *stand)
{
    struct FieldObj *front;
    struct FieldObj *back;

    *on = *hit = *stand = 0;
    if (gRoomNow == NULL || gRoomNow->room != 0x47 || gRoomNow->phase != ROOM_PLAY)
        return;
    front = gRoomNow->front;
    back = gRoomNow->back;
    *on = game_flag(0x17);
    *hit = gFieldScript->vars[10];
    *stand = front->posZ == 0x2000 && back->posZ == 0x2000 && front->zOffset == 0 && back->zOffset == 0 &&
             front->jumpFrame == -1 && back->jumpFrame == -1;
}

/* Border Jump is the only minigame that needs more than taps on buttons. */
int game_minigame_ticks(void)
{
    return gBorderJumpTicks;
}

/* The mistakes so far; active: the player has to do something, with some of the keys */
int game_minigame_bad(int *active, int *keys)
{
    *active = (gBorderJump->flags & BORDER_JUMP_JUMP_INPUT) != 0;
    *keys = KEY_a | KEY_b;
    return gBorderJump->bros[0]->misses + gBorderJump->bros[1]->misses;
}

/* ==========================================================================
 * Cheats
 * ========================================================================== */

static void make_ordinary(int hp, int power, int bp)
{
    int i;

    for (i = 0; i < 2; i++)
    {
        struct BroStats *bro = &gParty->bros[i];

        bro->maxHp += hp - bro->maxHpBase;
        bro->pow += power - bro->powBase;
        bro->def += power - bro->defBase;
        bro->maxHpBase = hp;
        bro->powBase = bro->defBase = power;
        bro->hp = bro->maxHp;
        bro->bp = bro->maxBp = bro->maxBpBase = bp;
    }
}

static void teach_attacks(void)
{
    int i;

    gParty->bros[0].brosJump |= 3;
    gParty->bros[0].brosHammer |= 1;
    gParty->bros[0].brosHand |= 1;
    gParty->bros[1].brosJump |= 1;
    gParty->bros[1].brosHammer |= 3;
    gParty->bros[1].brosHand |= 1;
    for (i = 0; i < 2; i++)
    {
        gParty->bros[i].hintJump |= 3;
        gParty->bros[i].hintHammer |= 3;
        gParty->bros[i].hintHand |= 3;
    }
}

void game_order(int number, int a, int b, int c)
{
    switch (number)
    {
    case ORDER_ORDINARY:
        make_ordinary(a, b, c);
        break;
    case ORDER_ATTACKS:
        teach_attacks();
        break;
    default:
        state_order(number, a, b, c);
        break;
    }
}
