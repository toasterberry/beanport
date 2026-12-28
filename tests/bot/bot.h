#ifndef GUARD_BOT_H
#define GUARD_BOT_H

enum
{
    KEY_a      = 0x001,
    KEY_b      = 0x002,
    KEY_select = 0x004,
    KEY_start  = 0x008,
    KEY_right  = 0x010,
    KEY_left   = 0x020,
    KEY_up     = 0x040,
    KEY_down   = 0x080,
    KEY_r      = 0x100,
    KEY_l      = 0x200
};

/* What the game shows of itself after each frame. Positions are in 1/256 pixels. */
struct BotState
{
    int ticks, inRoom, room, phase, steers, leader, together, pairMove, entries, mapW, mapH;
    int x, y, z, h, bx, by, bz, bh, busy, jumps, contact, contactTrigger;
    int threads, keyMask, roomFlags, calm;
    unsigned flagsHash;
};

struct BotBox
{
    int left, top, right, bottom, kind, id, upper, x, y;
};

struct BotObj
{
    int type, x, y, z, h, active, visible, solid, trigger, touchable, interacts, width, depth, height, kind, script;
};

/* ==========================================================================
 * bot.c: the game on a stack of its own, snapshots of it, and the recording
 * ========================================================================== */

extern struct BotState gState;
extern int gCrashed;
extern char gCrashText[256];
extern int gBotFrame;
extern long long gTotalFrames;
extern int gGameRan; /* a minigame that needs the player ran in the last frame */

void frame(unsigned keys);
void order(int number, int a, int b, int c);
int rnd(int n);

int snap_take(void);
void snap_go(int id);
void snap_drop(int id);   /* only the state: its moves stay, as others may come from it */
void snap_forget(int id); /* its moves, too */
int snap_current(void);
int snap_frame(int id);
struct BotState *snap_state(int id); /* NULL if it is gone */
long long snap_bytes(void);
int snap_is_full(void);

int state_save(const char *path);
int moves_save(const char *path);
void print_state(void);

/* search.c, random.c: commands; 0 if it isn't one of theirs */
int search_command(const char *name, const char *line);
int random_command(const char *name, const char *line);

/* ==========================================================================
 * game.c: what knows the game's structures
 * ========================================================================== */

void game_state(struct BotState *s, int lastTicks);
int game_flag(int n);
void game_copy_flags(unsigned *to, unsigned char *vars);
int game_exits(struct BotBox *out);
int game_zones(struct BotBox *out);
int game_objs(struct BotObj *out);
int game_heights(int cx, int cy, int *kind);
void game_order(int number, int a, int b, int c);
void game_read_lists(const char *dir);

extern int gFreeButScript;
void game_learn_background(void);
int game_is_in_battle(void);
int game_is_in_menu(void);
int game_has_party(void);
int game_progress(void);
unsigned game_vars_hash(void);
unsigned game_objs_hash(void);
unsigned game_script_hash(void);
int game_room_exits(int room, int *to, int max);

int game_button(int which, int *key, int *switchKey);
int game_press_now(void);
int game_technique(void);
int game_block_above(void);
int game_hammer_near(void);
int game_rocks(void);
int game_statue(void);
int game_lift(void);
int game_riding(void);
int game_whirlwind(int dx, int dy);
void game_arena(int *on, int *hit, int *stand);
int game_minigame_ticks(void);
int game_minigame_bad(int *active, int *keys);

#endif /* GUARD_BOT_H */
