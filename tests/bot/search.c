/* What the bot does by itself. A group is a room with one set of switches; within it the bot tries moves from every
 * cell it can reach. It always goes on in the group that is furthest. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "bot.h"
#include "tests/replay/player.h"

#define CALM_FRAMES  3
#define STRONG_HP    600
#define STRONG_POWER 250

enum
{
    BUTTON_JUMP, BUTTON_HAMMER, BUTTON_HAND, BUTTON_SPIN_JUMP, BUTTON_HIGH_JUMP
};

enum
{
    END_CALM, END_STUCK, END_CRASH
};

static int sVerbose;

static int choose_action(int which, int action);

/* Plays a minigame while it needs the player: goes on without a key until something goes wrong, then goes back
 * and tries other keys at other times until it doesn't. */
#define TRAIL 400
static int sTrail[TRAIL];
static int sTrailLen;

static void trail_add(int id)
{
    if (sTrailLen == TRAIL)
    {
        snap_drop(sTrail[0]);
        memmove(sTrail, sTrail + 1, (TRAIL - 1) * sizeof(*sTrail));
        sTrailLen--;
    }
    sTrail[sTrailLen++] = id;
}

static void trail_cut(int n)
{
    while (sTrailLen > n)
        snap_drop(sTrail[--sTrailLen]);
}

static int bad(int *active, int *keys)
{
    if (gGameRan)
        return game_minigame_bad(active, keys);
    *active = 0;
    return 0;
}

static int pick_key(int keys)
{
    int k;

    do
        k = 1 << rnd(10);
    while (!(k & keys));
    return k;
}

static int play_minigame(void)
{
    int active, keys, was = bad(&active, &keys), now, quiet = 0;

    if (!active)
        return 0;
    trail_cut(0);
    trail_add(snap_take());
    for (;;)
    {
        frame(0);
        if (gCrashed)
            return 1;
        if (!gGameRan)
        {
            if (++quiet > 120)
                break;
            continue;
        }
        quiet = 0;
        now = bad(&active, &keys);
        if (now > was)
        {
            static int fresh[2000];
            int at = gBotFrame, try, ok = 0;

            for (try = 0; try < 4000 && !ok; try++)
            {
                int back = 1 + rnd(20 + try / 8), presses = 1 + rnd(2 + try / 1000), k = 0, hold = 0, wait = 0, n = 0;

                if (back > sTrailLen)
                    back = sTrailLen;
                snap_go(sTrail[sTrailLen - back]);
                while (gBotFrame < at + 40)
                {
                    if (hold == 0 && wait == 0 && presses > 0)
                    {
                        k = pick_key(keys);
                        if (rnd(3) == 0)
                            k |= pick_key(keys);
                        hold = 2 + rnd(4);
                        wait = 2 + rnd(30);
                        presses--;
                    }
                    if (hold > 0)
                    {
                        frame(k);
                        hold--;
                    }
                    else
                    {
                        frame(0);
                        if (wait > 0)
                            wait--;
                    }
                    if (gCrashed || bad(&active, &keys) > was)
                        break;
                    fresh[n++] = snap_take();
                }
                ok = gBotFrame >= at + 40 && !gCrashed && bad(&active, &keys) <= was;
                if (!ok)
                {
                    if (try < 3999)
                        while (n > 0)
                            snap_forget(fresh[--n]);
                    continue;
                } /* the last try is played on from, so its moves stay */
                trail_cut(sTrailLen - back + 1);
                for (int i = 0; i < n; i++)
                    trail_add(fresh[i]);
            }
            if (!ok)
                return 1;
            if (!active)
                break;
            continue;
        }
        was = now;
        if (!active)
            break;
        trail_add(snap_take());
    }
    return 1;
}

static const int sDir4[4] = {KEY_right, KEY_down, KEY_left, KEY_up};
static int sArenaHits;

/* One spin jump to the next pillar, the direction held for `hold` frames of the flight after `wait` frames
 * without; 1: safe, 2: and it hit the ball, 0: failed */
static int arena_jump(int d, int wait, int hold)
{
    int on, hit, stand, i, scored = 0, key = choose_action(1, BUTTON_SPIN_JUMP), fly = -1;

    if (key == 0)
        return 0;
    for (i = 0; i < 260; i++)
    {
        int keys = i < 3 ? key : 0;

        if (fly < 0 && game_press_now())
        {
            frame(sDir4[d]);
            frame(sDir4[d] | key);
            keys = sDir4[d] | key;
            fly = 0;
        }
        else if (fly >= 0)
        {
            if (fly >= wait && fly < wait + hold)
                keys = sDir4[d];
            fly++;
        }
        frame(keys);
        game_arena(&on, &hit, &stand);
        scored |= hit > sArenaHits;
        if (gCrashed)
            return 0;
        if (!on)
            return scored && sArenaHits == 9 ? 2 : 0;
        if (fly < 0 && i > 60)
            return 0;
        if (fly > 20 && stand && !game_technique())
        {
            frame(0);
            return 1 + scored;
        }
    }
    return 0;
}

/* The fewest frames to the next hit within `depth` jumps; leaves its end in *best */
static void arena_look(int from, int depth, int *best, int *bestFrame)
{
    static const int walks[] = {0, 5}, gaps[] = {40, 45, 50, 56, 70};
    int d, w, g;

    for (d = 0; d < 4; d++)
    {
        int safe = -1;

        for (w = 0; w < 2; w++)
            for (g = 0; g < 5; g++)
            {
                int r;

                snap_go(from);
                if (gBotFrame + 20 >= *bestFrame)
                    return;
                r = arena_jump(d, walks[w], gaps[g]);
                if (r == 2 && gBotFrame < *bestFrame)
                {
                    if (*best >= 0)
                        snap_drop(*best);
                    *best = snap_take();
                    *bestFrame = gBotFrame;
                }
                if (r == 1 && depth > 1 && (safe < 0 || rnd(3) == 0))
                {
                    if (safe >= 0)
                        snap_drop(safe);
                    safe = snap_take();
                }
            }
        if (safe >= 0)
        {
            arena_look(safe, depth - 1, best, bestFrame);
            snap_drop(safe);
        }
    }
}

static int play_arena(void)
{
    int on, hit, stand, id, best, bestFrame, depth;

    game_arena(&on, &hit, &stand);
    if (!on)
        return 0;
    for (sArenaHits = 0; on;)
    {
        if (gState.leader == 0 && stand && (gState.keyMask & KEY_start))
        {
            frame(KEY_start);
            frame(KEY_start);
            for (int i = 0; i < 30; i++)
                frame(0);
            game_arena(&on, &hit, &stand);
        }
        for (int i = 0; i < 120 && (!stand || (gState.keyMask & 3) != 3) && on; i++)
        {
            frame(0);
            game_arena(&on, &hit, &stand);
        }
        if (!on)
            break;
        id = snap_take();
        best = -1;
        for (depth = 1; depth <= 3 && best < 0; depth++)
        {
            bestFrame = 1 << 30;
            arena_look(id, depth, &best, &bestFrame);
        }
        snap_go(id);
        snap_drop(id);
        if (best < 0)
            return 1;
        snap_go(best);
        snap_drop(best);
        game_arena(&on, &hit, &stand);
        sArenaHits = hit;
    }
    return 1;
}

/* A lesson in a hammer or hand move: another one leads, the icon is chosen, the button pressed */
static void lesson(void)
{
    int key, i, action = rnd(3) ? BUTTON_HAMMER : BUTTON_HAND;

    if ((gState.keyMask & KEY_start) && rnd(2))
    {
        frame(KEY_start);
        frame(KEY_start);
        for (i = 0; i < 60; i++)
            frame(0);
    }
    if ((key = choose_action(rnd(4) != 0, action)) == 0)
        return;
    for (i = 0; i < (action == BUTTON_HAND ? 60 : 3); i++)
        frame(key);
    for (i = 0; i < 160 && !gCrashed && gState.inRoom; i++)
        frame(0);
}

/* Taps through texts, scenes and battles until the player has the bros again. policy: which button, and which answer */
static int settle(int policy, int limit)
{
    int freeFor = 0;
    static unsigned seen[4096]; /* places of the scripts */
    int calm = 0, f = 0, k = 0, hold = 0, quiet = 0, fight = 0, menu = 0, longer = 0;

    memset(seen, 0, sizeof(seen));

    for (f = 0; f < limit; f++)
    {
        if (gGameRan && !gCrashed)
        {
            if (play_minigame())
            {
                quiet = 0;
                hold = 0;
            }
        }
        if (play_arena())
            quiet = 0;

        if (gCrashed)
            return END_CRASH;
        if (gState.calm)
        {
            if (++calm > CALM_FRAMES)
            {
                if (game_has_party())
                    order(ORDER_STRONG, STRONG_HP, STRONG_POWER, 0);
                return END_CALM;
            }
            frame(0);
            continue;
        }
        calm = 0;
        freeFor = gFreeButScript ? freeFor + 1 : 0;
        if (game_is_in_menu() || !gState.inRoom)
            freeFor = 0;
        if (freeFor > 200)
        {
            int at = snap_take();

            for (int i = 0; i < 240 && gFreeButScript | gState.calm; i++)
            {
                frame(0);
                if (gFreeButScript)
                    game_learn_background();
            }
            if (!gCrashed && gState.inRoom)
            {
                snap_drop(at);
                freeFor = 0;
                continue;
            }
            snap_go(at);
            snap_drop(at);
        }
        if (freeFor > 20)
        {
            frame(0);
            continue;
        }
        fight = game_is_in_battle() ? fight + 1 : 0;
        menu = !game_is_in_battle() && (game_is_in_menu() || !gState.inRoom) ? menu + 1 : 0;
        if (game_is_in_battle() || !gState.inRoom)
            quiet = 0;
        else
        {
            unsigned h = game_script_hash() | 1, i = h >> 20;

            while (seen[i] && seen[i] != h)
                i = (i + 1) % 4096;
            if (!seen[i])
            {
                seen[i] = h;
                quiet = 0;
            }
            else if (++quiet > 5000)
                return END_STUCK;
        }
        if (hold > 0)
        {
            frame(k);
            hold--;
            if (hold == 0)
                k = 0, hold = -(4 + rnd(6));
            continue;
        }
        if (hold < 0)
        {
            frame(0);
            hold++;
            continue;
        }
        if (game_lift() >= 0)
        {
            int way = policy < 2 && f < 3000 ? policy : (f / 400 + policy) & 1;
            static int lastX, still, swap;

            if (f == 0)
                swap = still = 0;
            if (abs(gState.x - lastX) > 0x800)
            {
                lastX = gState.x;
                still = 0;
            }
            else if (++still > 14)
            {
                swap ^= 1;
                still = 0;
            }
            k = ((game_lift() ^ swap) ? KEY_b : KEY_a) | (way ? KEY_left : KEY_right);
        }
        else if ((fight > 1200 || (menu > 900 && !game_is_in_menu())) && rnd(4) == 0) /* a hammer is raised first */
        {
            k = rnd(2) ? KEY_a : KEY_b;
            longer = 20 + rnd(130);
        }
        else if (game_is_in_battle())
        {
            if ((fight / 1500 & 1) && rnd(4) == 0)
                k = KEY_down;
            else if (rnd(fight > 2500 ? 7 : 20) == 0)
                k = KEY_right;
            else
                k = rnd(5) < 3 ? KEY_a : KEY_b;
        }
        else if (menu > 900 && !game_is_in_menu() && rnd(7) == 0)
            k = KEY_right; /* No */
        else if (menu > 400 && menu / 200 & 1)
        {
            /* a list whose last entry goes on */
            static const int go[] = { KEY_b, 0, 0, KEY_down, KEY_down, KEY_a, 0, 0, 0, 0 };
            static int at;

            k = go[at++ % 10];
        }
        else if (game_is_in_menu() || !gState.inRoom)
            k = f > 1500 && rnd(3) == 0 ? KEY_select : rnd(3) ? KEY_b : KEY_a;
        else if (quiet > 100 && gState.steers && !(gState.keyMask & 0xF0) && (gState.keyMask & 3) &&
                 (gState.keyMask & 0x300) && rnd(3) == 0)
        {
            lesson();
            quiet += 200;
            continue;
        }
        else if (quiet > 300 && rnd(4) == 0) /* a lesson that wants a button held */
        {
            k = rnd(2) ? KEY_a : KEY_b;
            longer = 30 + rnd(120);
        }
        else if (f > 1500 && rnd(f > 6000 ? 1 : 3) == 0)
            k = 1 << rnd(10);
        else if (policy == 0)
            k = KEY_a;
        else if (policy == 1)
            k = KEY_b;
        else
            k = rnd(3) == 0 ? (policy == 2 ? KEY_down : KEY_right) : KEY_a;
        hold = longer ? longer : 2 + rnd(3);
        longer = 0;
    }
    return END_STUCK;
}

/* Places in the same room with the same switches */
#define CELLS 8192
#define WAY 128
struct Family
{
    unsigned key;
    int expanded, tech, hots;
};
static int sAim = -1;
static short sDist[512]; /* how many rooms away from the one to aim for */

static void aim_at(int room)
{
    static int to[512][32];
    static int n[512];
    int r, k, more = 1;

    sAim = room;
    for (r = 0; r < 512; r++)
    {
        n[r] = game_room_exits(r, to[r], 32);
        sDist[r] = r == room ? 0 : 12;
    }
    while (more)
        for (more = r = 0; r < 512; r++)
            for (k = 0; k < n[r]; k++)
            {
                int t = to[r][k] & 511;

                if (sDist[t] + 1 < sDist[r])
                {
                    sDist[r] = sDist[t] + 1;
                    more = 1;
                }
                if (sDist[r] + 1 < sDist[t])
                {
                    sDist[t] = sDist[r] + 1;
                    more = 1;
                } /* a script may lead the other way */
            }
}

static struct Family sFamilies[65536];

static struct Family *family_of(unsigned flags, int room)
{
    unsigned k = ((flags ^ room) * 2654435761u) | 1, i = k >> 16;

    while (sFamilies[i].key && sFamilies[i].key != k)
        i = (i + 1) & 0xFFFF;
    sFamilies[i].key = k;
    return &sFamilies[i];
}

struct Group
{
    struct Family *family;
    unsigned sig, flags;
    int *hot, hotHead, hotTail, hotCap, hots; /* places where a technique probably leads on */
    int statue; /* wants water */
    int rocks;
    short *way; /* sWays' distances, a copy */
    int goalX, goalY, goalZ; /* the way out towards the room to aim for */
    int techs, head2; /* techniques have been tried up to here */
    int room, progress, depth, head, tail, cap, expanded, id, from;
    int *queue;
    unsigned cells[CELLS];
    int cellCount;
    unsigned char talked[64];
};
#define GROUPS 20000
static struct Group *sGroups[GROUPS];
static int sGroupCount, sBest = -1;

/* Mostly the switches, then how near the room to aim for is */
static int score(struct Group *g)
{
    return g->progress * 20 + (sAim >= 0 ? 12 - sDist[g->room] : 0);
}

static char sDir[256] = ".";
static FILE *sLog;

static unsigned signature(void)
{
    unsigned h = gState.flagsHash;

    h = (h ^ game_vars_hash()) * 16777619u;
    h = (h ^ gState.room) * 16777619u;
    h = (h ^ gState.roomFlags) * 16777619u;
    h = (h ^ game_objs_hash()) * 16777619u;
    h = (h ^ (gState.keyMask & 3)) * 16777619u;
    return h;
}

static int top_at(int cx, int cy);
struct Way
{
    int room, goal;
    unsigned heights;
    short d[2][WAY][WAY]; /* on the floor, on the blocks above */
};
static struct Way *way_to(int room, int gx, int gy, int up);
static int block_at(int cx, int cy, int *bottom);
/* What a search is for: a room, a place in it, a switch */
static int sUntilRoom = -1, sUntilX = -1, sUntilY, sUntilZ = -1, sUntilPair = -1, sWant = -1;
static int sFence = -1; /* the only room to be in */
static int sFound = -1; /* the snapshot there */

static void find_goal(struct Group *g)
{
    if (sFence == g->room && sUntilX >= 0) /* goto: that place */
    {
        g->goalX = sUntilX;
        g->goalY = sUntilY;
        g->goalZ = sUntilZ < 0 ? 0 : sUntilZ / 2;
        g->statue = -1;
        if (!g->way)
            g->way = malloc(2 * WAY * WAY * sizeof(short));
        memcpy(g->way, way_to(g->room, g->goalX, g->goalY, 0)->d, 2 * WAY * WAY * sizeof(short));
        return;
    }
    int to[32], n = game_room_exits(g->room, to, 32), i, best = -1;

    g->goalX = -1;
    if (sAim < 0)
        return;
    for (i = 0; i < n; i++)
    {
        int d = sDist[to[i] & 511];

        if (d < sDist[g->room] && (best < 0 || d < sDist[to[best] & 511] || (d == sDist[to[best] & 511] && rnd(2))))
            best = i;
    }
    if (best < 0)
        return;
    int up = to[best] >> 15 & 1, bottom, top;

    g->goalX = to[best] >> 16 & 255;
    g->goalY = to[best] >> 24 & 255;
    top = block_at(g->goalX, g->goalY, &bottom);
    if (top == 0)
        up = 0;
    g->goalZ = (up ? top : top_at(g->goalX, g->goalY)) / 16;
    g->way = malloc(2 * WAY * WAY * sizeof(short));
    memcpy(g->way, way_to(g->room, g->goalX, g->goalY, up)->d, 2 * WAY * WAY * sizeof(short));
}

/* How far it is from each cell to the goal for the bros: steps, jumps, high jumps up a ledge, spin jumps over a gap */
static struct Way *sWays[64];
static int sWayCount;

/* The block above the floor of a cell (a bridge): its upper end, 0 if there is none */
static int block_at(int cx, int cy, int *bottom)
{
    int k, h = game_heights(cx, cy, &k);

    if (h == -1 || (h >> 16 & 255) == 0 || (k >> 14 & 1))
        return 0;
    *bottom = ((h & 255) + (h >> 8 & 255)) * 8;
    return *bottom + (h >> 16 & 255) * 8;
}

static struct Way *way_to(int room, int gx, int gy, int up)
{
    static short h[WAY][WAY], lo[WAY][WAY], hi[WAY][WAY];
    static const signed char dx[8] = {1, 1, 0, -1, -1, -1, 0, 1}, dy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    unsigned hash = 1;
    int x, y, i, k, l, more = 1, sweeps = 0, key = gx | gy << 8 | up << 16;
    struct Way *w;

    for (y = 0; y < WAY; y++)
        for (x = 0; x < WAY; x++)
        {
            int b = 0;

            h[y][x] = top_at(x, y);
            hi[y][x] = block_at(x, y, &b);
            lo[y][x] = b;
            hash = ((hash ^ h[y][x]) * 16777619u ^ hi[y][x]) * 16777619u;
        }
    for (i = 0; i < 64 && sWays[i]; i++)
        if (sWays[i]->room == room && sWays[i]->goal == key && sWays[i]->heights == hash)
            return sWays[i];
    i = sWayCount++ & 63;
    if (!sWays[i])
        sWays[i] = malloc(sizeof(struct Way));
    w = sWays[i];
    w->room = room;
    w->goal = key;
    w->heights = hash;
    for (l = 0; l < 2; l++)
        for (y = 0; y < WAY; y++)
            for (x = 0; x < WAY; x++)
                w->d[l][y][x] = 5000;
    if (gx < WAY && gy < WAY)
        w->d[up][gy][gx] = 0;
    while (more && sweeps++ < 200)
        for (more = l = 0; l < 2; l++)
            for (y = 0; y < WAY; y++)
                for (x = 0; x < WAY; x++)
                {
                    int z = l ? hi[y][x] : h[y][x], best = w->d[l][y][x];

                    if (z >= 1000 || (l && !z))
                        continue;
                    for (i = 0; i < 8; i++)
                        for (k = 1; k <= 20; k++)
                        {
                            int cx = x + dx[i] * k, cy = y + dy[i] * k, t, c, m = 0;

                            if (cx < 0 || cy < 0 || cx >= WAY || cy >= WAY || (t = h[cy][cx]) >= 1000)
                                break;
                            if (hi[cy][cx] && (z + 24 >= hi[cy][cx] || lo[cy][cx] < z + 24))
                            {
                                t = hi[cy][cx];
                                m = 1;
                            }
                            if (k == 1)
                                c = t <= z + 24 ? 1 : t <= z + 56 ? 12 : 9999;
                            else if (t > z + 24 || t < z - 24)
                                c = 9999;
                            else
                                c = k <= 3 ? k + 2 : k <= 8 ? k + 10 : k + 25;
                            if (c < 9999 && w->d[m][cy][cx] + c < best)
                                best = w->d[m][cy][cx] + c;
                            if (t > z + 24)
                                break;
                        }
                    if (best < w->d[l][y][x])
                    {
                        w->d[l][y][x] = best;
                        more = 1;
                    }
                }
    return w;
}

static int far_from_goal(struct Group *g, int id)
{
    struct BotState *s = snap_state(id);

    if (g->way && !(s->pairMove == 1 && g->statue >= 0))
    {
        int x = s->x >> 12, y = s->y >> 12;
        int b, top = block_at(x, y, &b), l = top && (s->z >> 8) >= top - 8;

        if (x >= 0 && y >= 0 && x < WAY && y < WAY && g->way[(l * WAY + y) * WAY + x] < 5000)
            return g->way[(l * WAY + y) * WAY + x];
        return 5000 + abs(x - g->goalX) + abs(y - g->goalY);
    }
    if (s->pairMove == 1 && g->statue >= 0)
        return abs((s->x >> 12) - (g->statue & 255)) + abs((s->y >> 12) - (g->statue >> 8)) - 100;
    return abs((s->x >> 12) - g->goalX) + abs((s->y >> 12) - g->goalY) + 3 * abs(((s->z + s->h) >> 12) - g->goalZ);
}

/* Brings the place nearest to the goal to the front of the list */
static void nearest_first(struct Group *g)
{
    int i, b, d, bd = 1 << 30, t;

    if ((g->goalX < 0 && g->statue < 0) || rnd(2))
        return;
    for (b = i = g->head; i < g->tail; i++)
        if ((d = far_from_goal(g, g->queue[i])) < bd)
        {
            bd = d;
            b = i;
        }
    t = g->queue[b];
    g->queue[b] = g->queue[g->head];
    g->queue[g->head] = t;
}

/* The same for the places where a technique may lead on */
static void nearest_hot_first(struct Group *g)
{
    int i, b, d, bd = 1 << 30, t;

    if ((g->goalX < 0 && g->statue < 0) || rnd(3) == 0)
        return;
    for (b = i = g->hotHead; i < g->hotTail; i++)
        if (g->hot[i] >= g->head2 && (d = far_from_goal(g, g->queue[g->hot[i]])) < bd)
        {
            bd = d;
            b = i;
        }
    t = g->hot[b];
    g->hot[b] = g->hot[g->hotHead];
    g->hot[g->hotHead] = t;
}

static struct Group *group_of(int depth, int from)
{
    unsigned s = signature();
    struct Group *g;
    int i;

    for (i = sGroupCount - 1; i >= 0; i--)
        if (sGroups[i] && sGroups[i]->sig == s)
        {
            if (depth < sGroups[i]->depth)
                sGroups[i]->depth = depth;
            return sGroups[i];
        }
    if (sGroupCount == GROUPS)
        return NULL;
    g = calloc(1, sizeof(*g));
    g->family = family_of(gState.flagsHash, gState.room);
    g->sig = s;
    g->flags = gState.flagsHash;
    g->room = gState.room;
    g->progress = game_progress();
    g->depth = depth;
    g->id = sGroupCount;
    g->from = from;
    find_goal(g);
    g->statue = game_statue();
    g->rocks = game_rocks();
    sGroups[sGroupCount++] = g;
    if (sVerbose)
        printf("  group %d room %03x progress %d depth %d from %d\n", g->id, g->room, g->progress, depth, from);
    return g;
}

static int cell_new(struct Group *g)
{
    unsigned c = 1 + ((gState.x >> 12 & 0xFF) | (gState.y >> 12 & 0xFF) << 8 |
                      ((gState.z + gState.h) >> 11 & 0x3F) << 16 | gState.together << 22 | gState.leader << 23 |
                          gState.pairMove << 24);
    unsigned i = c * 2654435761u >> 19;

    if (g->cellCount > CELLS * 3 / 4)
        return 0;
    while (g->cells[i] != 0)
    {
        if (g->cells[i] == c)
            return 0;
        i = (i + 1) % CELLS;
    }
    g->cells[i] = c;
    g->cellCount++;
    return 1;
}

static int is_goal(struct BotState *s)
{
    return s->x >> 12 == sUntilX && s->y >> 12 == sUntilY && (sUntilPair < 0 || s->pairMove == sUntilPair) &&
        (sUntilZ < 0 || (s->z + s->h) >> 11 == sUntilZ);
}

/* Notes the present place, if it is new in the group */
static void put(struct Group *g)
{
    if (!cell_new(g))
        return;
    if (g->tail == g->cap)
        g->queue = realloc(g->queue, (g->cap = g->cap * 2 + 64) * sizeof(int));
    g->queue[g->tail++] = snap_take();
    if (sWant < 0 && sFound < 0 && gState.room == sUntilRoom && sUntilX >= 0 && is_goal(&gState))
        sFound = snap_take();
}

static void checkpoint(struct Group *g)
{
    char path[300];
    int id = snap_current();

    snprintf(path, sizeof(path), "%s/p%04d.bin", sDir, score(g));
    state_save(path);
    if (sLog)
    {
        fprintf(sLog, "%d room %03x frame %d group %d at %d,%d total %lld\n", g->progress, g->room, gBotFrame, g->id,
                gState.x >> 8, gState.y >> 8, gTotalFrames);
        fflush(sLog);
    }
    snap_go(id);
}

static int sStuck, sCrashes;

/* After a move: what became of it */
static void judge(struct Group *g)
{
    int policy, r, before;

    if (!gCrashed && gState.calm && gState.room == g->room && signature() == g->sig)
    {
        put(g);
        return;
    }
    before = snap_take();
    for (policy = 0; policy < 3; policy++)
    {
        struct Group *n;

        if (policy)
            snap_go(before);
        r = settle(policy, 30000);
        if (r != END_CALM)
        {
            char path[300];
            static char seen[50][80];
            static int seenCount;
            int i, isNew = 1;

            if (r == END_CRASH)
            {
                const char *key = strstr(gCrashText, "freeze") ? strchr(gCrashText, ':') : gCrashText;
                /* a freeze is caught anywhere in its loop */

                for (i = 0; i < seenCount; i++)
                    if (!strncmp(seen[i], key, 60))
                        isNew = 0;
                if (isNew && seenCount < 50)
                    snprintf(seen[seenCount++], 80, "%.79s", key);
            }
            if (r == END_CRASH ? sCrashes++, isNew : sStuck++ < 4)
            {
                snprintf(path, sizeof(path), "%s/%s%d.bin", sDir, r == END_CRASH ? "crash" : "stuck",
                         r == END_CRASH ? sCrashes : sStuck);
                if (r == END_CRASH)
                {
                    if (sLog)
                    {
                        fprintf(sLog, "%s frame %d group %d\n", gCrashText, gBotFrame, g->id);
                        fflush(sLog);
                    }
                    snap_go(before);
                }
                state_save(path);
            }
            continue;
        }
        if (sWant >= 0 && sFound < 0 && game_flag(sWant))
        {
            sFound = snap_take();
            break;
        }
        if (sFence >= 0 && gState.room != sFence)
            break;
        n = group_of(g->depth + 1, g->id);
        if (n == NULL)
            break;
        if (score(n) > sBest)
        {
            int id = snap_take();

            sBest = score(n);
            snap_go(id);
            checkpoint(n);
            if (sVerbose)
                printf("best %d room %03x frame %d\n", sBest, n->room, gBotFrame);
        }
        put(n);
        if (gState.room == sUntilRoom && sUntilX < 0 && sFound < 0)
            sFound = snap_take();
        if (policy == 0 && gBotFrame - snap_frame(before) < 40)
            break; /* no text was there */
    }
    snap_drop(before);
}

static const int sPad[8] = {KEY_right, KEY_right | KEY_down, KEY_down, KEY_down | KEY_left, KEY_left,
                            KEY_left | KEY_up, KEY_up, KEY_up | KEY_right};

static int same_group(struct Group *g)
{
    return !gCrashed && gState.calm && gState.room == g->room && gState.flagsHash == g->flags;
}

/* Makes the bro's button do `action`; 0 if he hasn't got it */
static int choose_action(int which, int action)
{
    int key, sw, i, n;

    for (n = 0; n < 7; n++)
    {
        int a = game_button(which, &key, &sw);

        if (a == action || a == -1 - action)
            return a == action ? key : 0;
        frame(sw);
        frame(sw);
        for (i = 0; i < 6; i++)
            frame(0);
        if (gCrashed || !gState.inRoom || !(gState.keyMask & sw))
            return 0;
    }
    return 0;
}

/* Performs a technique towards a direction (pad, 0: none); hold: frames the button is held */
static int technique(int which, int action, int pad, int hold)
{
    int key = choose_action(which, action), i, room = gState.room, began = 0, held = 0, sw;

    if (key == 0 && which == 1 && pad && (action == BUTTON_HAMMER || action == BUTTON_HAND))
        /* the one behind has to stand right behind */
        for (i = 0; i < 40 && ((gState.calm && game_button(1, &key, &sw) == -1 - action) || (key = 0)); i++)
        {
            frame(pad);
            if (game_button(1, &key, &sw) == action)
            {
                pad = 0;
                break;
            }
            key = 0;
        }
    if (key == 0)
        return 0;
    if (pad && action != BUTTON_HIGH_JUMP && action != BUTTON_SPIN_JUMP)
    {
        frame(pad);
        frame(0);
        if (which == 1) /* after the turn the one behind has to come round first */
        {
            int k2;

            for (i = 0; i < 40 && gState.calm && game_button(1, &k2, &sw) != action; i++)
                frame(pad);
            if (game_button(1, &k2, &sw) != action)
                return 0;
        }
    }
    for (i = 0; i < hold; i++)
        frame(key);
    for (i = 0; i < 500 && !gCrashed && gState.inRoom && gState.room == room; i++)
    {
        if (game_technique())
            began = 1;
        if (gState.pairMove == 6 && gState.calm)
            break; /* walking in step goes on until they end it */
        if (action == BUTTON_SPIN_JUMP && began && i > 20)
        {
            held = game_riding() ? held + 1 : 0;
            if (held > 24)
                return 2;
        }
        if (game_press_now())
        {
            frame(pad);
            frame(pad | key);
            frame(pad | key);
        }
        else
            frame(began && (action == BUTTON_HIGH_JUMP || action == BUTTON_SPIN_JUMP) ? pad : 0);
        if (began && !game_technique() && !gState.jumps)
            break;
        if (!began && i > 20)
            break;
    }
    frame(0);
    return 1;
}

/* All moves from one place */
static void note_hot(struct Group *g, int at);

static void expand(struct Group *g, int id)
{
    int d, i;

    snap_go(id);
    note_hot(g, g->head - 1);
    for (d = 0; d < 8; d++) /* walk to the next cell */
    {
        int x, y;

        snap_go(id);
        x = gState.x >> 12;
        y = gState.y >> 12;
        for (i = 0; i < 20 && same_group(g); i++)
        {
            frame(sPad[d]);
            if (gState.x >> 12 != x || gState.y >> 12 != y)
            {
                frame(sPad[d]);
                frame(sPad[d]);
                break;
            }
            if (i == 6 && gState.x == snap_state(id)->x && gState.y == snap_state(id)->y)
                break;
        }
        frame(0);
        judge(g);
    }
    snap_go(id);
    if (gState.pairMove == 7) /* surfing: a board against rocks only turns, step by step */
    {
        for (d = 0; d < 72 && same_group(g); d++)
        {
            int x, y;

            snap_go(id);
            x = gState.x >> 12;
            y = gState.y >> 12;
            for (i = 0; i < 90 && same_group(g); i++)
            {
                frame(i < 10 ? sPad[d & 7] : d >= 8 && i >= 12 && i < 22 ? sPad[(d - 8) >> 3] : 0);
                if (i > 22 && (gState.x >> 12 != x || gState.y >> 12 != y))
                    break;
            }
            judge(g);
            if (d == 7)
            {
                snap_go(id);
                for (i = 0; i < 12; i++)
                    frame(0);
                if (gState.x != snap_state(id)->x || gState.y != snap_state(id)->y)
                    break;
            }
        }
    }
    snap_go(id);
    if ((gState.keyMask & 3) == 3 || (gState.keyMask & 3) == 1)
    {
        int both = (gState.keyMask & 3) == 3;

        for (d = 0; d < 8; d++) /* jump that way, both or the one who is there */
        {
            snap_go(id);
            if (!choose_action(0, BUTTON_JUMP))
                break;
            if (both)
                choose_action(1, BUTTON_JUMP);
            for (i = 0; i < 90; i++)
            {
                frame(sPad[d] | (i < 3 ? KEY_a : 0) | (both && i >= 6 && i < 9 ? KEY_b : 0));
                if (!gState.calm && i > 12 && !gState.jumps)
                    break;
                if (i > 14 && !gState.jumps)
                    break;
                if (gState.room != g->room)
                    break;
            }
            frame(0);
            judge(g);
        }
    }
    snap_go(id);
    if (gState.contact >= 0 && gState.contact < 64 && gState.contactTrigger >= 2 && !g->talked[gState.contact])
    /* talk */
    {
        g->talked[gState.contact] = 1;
        frame(KEY_a);
        frame(KEY_a);
        frame(0);
        frame(0);
        frame(0);
        judge(g);
    }
    snap_go(id);
    if ((gState.keyMask & 3) != 0 && game_block_above())
    {
        for (i = 0; i < 60; i++)
            frame(i < 3 ? KEY_a : i >= 6 && i < 9 ? KEY_b : 0);
        judge(g);
    }
    snap_go(id);
    if (gState.keyMask & KEY_start) /* the other one leads */
    {
        int was = gState.leader;

        frame(KEY_start);
        frame(KEY_start);
        for (i = 0; i < 40 && (gState.leader == was || i < 20); i++)
            frame(0);
        judge(g);
    }
    g->expanded++;
    g->family->expanded++;
}

static int sSure;

static int top_at(int cx, int cy)
{
    int k, h = game_heights(cx, cy, &k);

    return h == -1 ? 1000 : (h & 255) * 8;
}

static const signed char sDx[8] = {1, 1, 0, -1, -1, -1, 0, 1}, sDy[8] = {0, 1, 1, 1, 0, -1, -1, -1};

/* Can the technique lead anywhere a plain jump can't? */
static int worth(int action, int d)
{
    int cx = gState.x >> 12, cy = gState.y >> 12, z = (gState.z + gState.h) >> 8, i, h;

    if (!sSure && rnd(16) == 0)
        return 1;
    if (action == BUTTON_HIGH_JUMP)
    {
        if (d < 0)
            return game_block_above();
        for (i = 1; i <= 2; i++)
        {
            h = top_at(cx + sDx[d] * i, cy + sDy[d] * i);
            if (h > z + 14 && h < z + 60)
                return 1;
        }
        return 0;
    }
    if (action == BUTTON_SPIN_JUMP)
    {
        int gap = 0;

        if (d < 0)
            return 0;
        for (i = 1; i <= 18; i++)
        {
            h = top_at(cx + sDx[d] * i, cy + sDy[d] * i);
            if (i <= 2 && h < z - 7)
                gap = 1;
            if (!gap && i > 1)
                return 0;
            if (h > z + 20)
                return 0;
            if (gap && i > 2 && h >= z - 24)
                return 1;
        }
        return 0;
    }
    return 1;
}

static unsigned sTechDone[1 << 18];

static int tech_done(struct Group *g)
{
    unsigned k = ((g->family->key ^ (gState.x >> 12) * 7919u ^ (gState.y >> 12) * 104729u ^
                   (unsigned)((gState.z + gState.h) >> 11) * 1299709u ^ gState.leader * 15485863u) * 2654435761u) | 1,
                       i = k >> 14, n = 0;

    while (sTechDone[i] && n++ < 64)
    {
        if (sTechDone[i] == k)
            return rnd(10) != 0;
        i = (i + 1) & 0x3FFFF;
    }
    sTechDone[i] = k;
    return 0;
}

/* A wall that a small or a buried bro gets through */
static int passage_near(void)
{
    int x, y, k, h, n = 0;

    for (y = -2; y <= 2; y++)
        for (x = -2; x <= 2; x++)
            if ((h = game_heights((gState.x >> 12) + x, (gState.y >> 12) + y, &k)) != -1 && (h >> 16 & 255) &&
                !(h >> 8 & 255) && ((k & 15) == 3 || (k & 15) == 5 || (k & 15) == 7))
                n++;
    return n;
}

/* Notes a place where a technique probably leads on; the game is at it */
static int whirl_near(void);

static void note_hot(struct Group *g, int at)
{
    int d, n = 0;

    if ((gState.keyMask & 0x300) == 0)
        return;
    if (gState.pairMove == 1)
    {
        if (g->statue >= 0 && abs((gState.x >> 12) - (g->statue & 255)) < 5 &&
            abs((gState.y >> 12) - (g->statue >> 8)) < 8)
            n = 1;
    }
    else
    {
        sSure = 1;
        for (d = 0; d < 8; d++)
            n += worth(gState.leader ? BUTTON_SPIN_JUMP : BUTTON_HIGH_JUMP, d);
        sSure = 0;
        if (gState.leader)
            n += whirl_near();
        n += game_hammer_near();
        n += passage_near();
    }
    if (n == 0)
        return;
    if (g->hotTail == g->hotCap)
        g->hot = realloc(g->hot, (g->hotCap = g->hotCap * 2 + 64) * sizeof(int));
    g->hot[g->hotTail++] = at;
}

/* Held by a whirlwind: leaves it each way, for a short and a long flight; from one whirlwind to the next */
static void leave_ride(struct Group *g, int depth);

static void leave_to(struct Group *g, int depth, int d, int shortly)
{
    int held = 0, room = gState.room, i;

    frame(sPad[d]);
    for (i = 0; i < 3; i++)
        frame(sPad[d] | KEY_a | KEY_b);
    for (i = 0; i < 300 && !gCrashed && gState.inRoom && gState.room == room; i++)
    {
        frame(!shortly || i < (shortly == 1 ? 24 : 0) ? sPad[d] : 0);
        if (i > 30)
        {
            held = game_riding() ? held + 1 : 0;
            if (held > 24)
                break;
        }
        if (i > 10 && !game_technique() && !gState.jumps)
            break;
    }
    if (held > 24)
    {
        if (depth < 3)
            leave_ride(g, depth + 1);
        return;
    }
    frame(0);
    judge(g);
}

static unsigned sRideDone[1 << 16];

static int ride_done(struct Group *g, int what)
{
    unsigned k = ((g->family->key ^ (gState.x >> 12) * 7919u ^ (gState.y >> 12) * 104729u ^
                   what * 1299709u) * 2654435761u) | 1, i = k >> 16, n = 0;

    while (sRideDone[i] && n++ < 64)
    {
        if (sRideDone[i] == k)
            return 1;
        i = (i + 1) & 0xFFFF;
    }
    sRideDone[i] = k;
    return 0;
}

static void leave_ride(struct Group *g, int depth)
{
    if (ride_done(g, 0))
        return;
    int ride = snap_take(), d, t, last[8], at;

    for (d = 0; d < 24; d++)
    {
        snap_go(ride);
        leave_to(g, depth, d & 7, d >> 3);
    }
    snap_go(ride);
    for (d = 0; d < 8; d++)
        last[d] = -100;
    for (t = 0; t < 700 && game_riding(); t += 4) /* wait here for another one to come near */
    {
        at = -1;
        for (d = 0; d < 8; d++)
        {
            int w = game_whirlwind(sDx[d], sDy[d]);

            if (w && abs(w - last[d]) >= 24 && !ride_done(g, 1 + d + 8 * (w / 24)))
            {
                last[d] = w;
                if (at < 0)
                    at = snap_take();
                snap_go(at);
                leave_to(g, depth, d, 0);
                snap_go(at);
                leave_to(g, depth, d, 2);
            }
        }
        if (at >= 0)
        {
            snap_go(at);
            snap_drop(at);
        }
        for (d = 0; d < 4; d++)
            frame(0);
    }
    snap_drop(ride);
}

/* Spins into a whirlwind that comes by, from several of its places: it stands still while it holds them */
static void whirlwinds(struct Group *g, int id)
{
    int d, t, last;

    for (d = 0; d < 8; d++)
    {
        snap_go(id);
        last = -100;
        for (t = 0; t < 500 && same_group(g) && gState.calm; t++)
        {
            int w = game_whirlwind(sDx[d], sDy[d]);

            if (w && abs(w - last) >= 24 && !ride_done(g, 200 + d + 8 * (w / 24)))
            {
                int wait = snap_take();

                last = w;
                if (choose_action(1, BUTTON_SPIN_JUMP))
                {
                    if (technique(1, BUTTON_SPIN_JUMP, sPad[d], 3) == 2)
                        leave_ride(g, 0);
                    else
                        judge(g);
                }
                snap_go(wait);
                snap_drop(wait);
            }
            frame(0);
        }
    }
}

static int whirl_near(void)
{
    int d, n = 0;

    for (d = 0; d < 8; d++)
        n += game_whirlwind(sDx[d], sDy[d]) != 0;
    return n;
}

static void techniques(struct Group *g, int id)
{
    int d;

    snap_go(id);
    if (gState.pairMove == 1) /* full of water: spray it each way */
    {
        for (d = 0; d < 8; d += 2)
        {
            int key;

            snap_go(id);
            frame(sPad[d]);
            frame(sPad[d]);
            frame(0);
            if ((key = choose_action(1, BUTTON_HIGH_JUMP)) == 0)
                break;
            technique(1, BUTTON_HIGH_JUMP, 0, 3);
            judge(g);
        }
        g->family->tech++;
        g->techs++;
        return;
    }
    if (gState.pairMove >= 2) /* small, buried, in a barrel ...: whatever the buttons do now */
    {
        int k, n, i, key, sw;

        for (k = 0; k < 2; k++)
            for (n = 0; n < 4; n++)
                for (d = -1; d < 1; d++)
                {
                    unsigned pad = d < 0 ? 0 : sPad[rnd(4) * 2];

                    snap_go(id);
                    game_button(k, &key, &sw);
                    if (n && !(gState.keyMask & sw))
                        break;
                    for (i = 0; i < n; i++)
                    {
                        int wait;

                        frame(sw);
                        frame(sw);
                        for (wait = 0; wait < 6; wait++)
                            frame(0);
                    }
                    if (pad)
                    {
                        for (i = 0; i < 24 && same_group(g); i++)
                            frame(pad);
                        frame(0);
                    }
                    if (!same_group(g) || game_button(k, &key, &sw) < 0)
                        continue;
                    for (i = 0; i < 3; i++)
                        frame(key);
                    for (i = 0; i < 300 && !gCrashed && gState.inRoom &&
                         (i < 10 || game_technique() || gState.jumps || gState.busy); i++)
                        frame(0);
                    judge(g);
                }
        g->family->tech++;
        g->techs++;
        return;
    }
    if (tech_done(g))
    {
        g->family->tech++;
        g->techs++;
        return;
    }
    snap_go(id);
    if ((gState.keyMask & 0x300) != 0)
    {
        static const int acts[] = {BUTTON_HIGH_JUMP, BUTTON_SPIN_JUMP, BUTTON_HAMMER, BUTTON_HAND};
        int w, a, h;

        for (w = 0; w < 2; w++)
            for (a = 0; a < 4; a++)
            {
                int moves = a < 2;

                for (h = 0; h < (acts[a] == BUTTON_HAND ? 2 : 1); h++)
                    for (d = moves ? -1 : 0; d < 8; d += moves ? 1 : 2)
                    {
                        if (moves && w == 0)
                            break;
                        snap_go(id);
                        if (moves && !worth(acts[a], d))
                            continue;
                        {
                            int r = technique(w, acts[a], d < 0 ? 0 : sPad[d], h ? 50 : 3);

                            if (!r)
                                break;
                            if (r == 2)
                            {
                                leave_ride(g, 0);
                                continue;
                            }
                        }
                        judge(g);
                    }
            }
        snap_go(id);
        if (gState.leader == 1 && choose_action(1, BUTTON_SPIN_JUMP))
        {
            snap_go(id);
            whirlwinds(g, id);
        }
        snap_go(id);
        if (choose_action(0, BUTTON_JUMP) && choose_action(1, BUTTON_JUMP))
            judge(g);
    }
    g->family->tech++;
    g->techs++;
}

static int sTechnique;

static struct Group *choose(void)
{
    struct Group *b = NULL;
    int i, bp = 0, bc = 0, top = 0, behind = rnd(8) == 0 ? 3 : 1;

    for (i = 0; i < sGroupCount; i++)
        if (sGroups[i]->head2 != sGroups[i]->tail && sGroups[i]->progress > top)
            top = sGroups[i]->progress;
    for (i = 0; i < sGroupCount; i++)
    {
        struct Group *g = sGroups[i];

        while (g->hotHead < g->hotTail && g->hot[g->hotHead] < g->head2)
            g->hotHead++;
        for (int t = 0; t < 3; t++)
        {
            if (t == 2 ? g->hotHead == g->hotTail : t ? g->head2 == g->head : g->head == g->tail)
                continue;
            int p = g->progress > top - behind, c = g->depth * 5 + (sAim >= 0 ? sDist[g->room] * 400 : 0) +
                g->rocks * 100;

            if (t == 2)
                c += g->family->hots + g->hots * 2;
            else if (t)
                c += 100 + g->family->tech * 3 + g->techs * 3;
            else
                c += g->family->expanded + g->expanded;
            if (b == NULL || p > bp || (p == bp && c < bc))
            {
                b = g;
                bp = p;
                bc = c;
                sTechnique = t;
            }
        }
    }
    return b;
}

/* forgets the groups that are furthest behind when the memory gets short */
static void purge(void)
{
    while (snap_bytes() > 400ll << 20)
    {
        int i, low = -1;

        for (i = 0; i < sGroupCount; i++)
            if (sGroups[i]->head2 != sGroups[i]->tail && (low < 0 || sGroups[i]->progress < sGroups[low]->progress))
                low = i;
        if (low < 0)
            return;
        for (i = sGroups[low]->head2; i < sGroups[low]->tail; i++)
            if (i > 0)
                snap_drop(sGroups[low]->queue[i]);
        sGroups[low]->head2 = sGroups[low]->head = sGroups[low]->tail;
    }
}

static void run(int seconds)
{
    LARGE_INTEGER f, t0, t;
    struct Group *g;
    int start = sBest, n = 0;

    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    if (sLog == NULL)
    {
        char p[300];

        snprintf(p, sizeof(p), "%s/log.txt", sDir);
        sLog = fopen(p, "a");
    }
    if (sGroupCount == 0)
    {
        if (settle(0, 30000) != END_CALM)
        {
            printf("no start\n");
            return;
        }
        g = group_of(0, -1);
        sBest = score(g);
        put(g);
    }
    while ((g = choose()) != NULL)
    {
        int id;

        if (sTechnique == 2)
        {
            nearest_hot_first(g);
            id = g->queue[g->hot[g->hotHead++]];
            techniques(g, id);
            g->family->hots++;
            g->hots++;
            g->family->tech--;
            g->techs--;
        }
        else if (sTechnique)
        {
            id = g->queue[g->head2++];
            techniques(g, id);
            if (g->head2 > 1)
                snap_drop(id);
        }
        else
        {
            nearest_first(g);
            id = g->queue[g->head++];
            expand(g, id);
        }
        n++;
        if (n % 64 == 0)
            purge();
        QueryPerformanceCounter(&t);
        if ((t.QuadPart - t0.QuadPart) / f.QuadPart >= seconds || (sUntilRoom >= 0 && sFound >= 0))
            break;
    }
    printf("%s: best %d from %d, %d places tried, %d groups, frames %lld, stuck %d, crashes %d\n",
           g ? "time" : "nothing left", sBest, start, n, sGroupCount, gTotalFrames, sStuck, sCrashes);
}

/* to a place: inside its room when the game is there */
static void goto_run(int seconds)
{
    int i, k, at = -1;

    sFence = gState.room == sUntilRoom && gState.inRoom ? sUntilRoom : -1;
    for (i = 0; i < sGroupCount; i++)
        if (sGroups[i]->room == sUntilRoom)
        {
            struct Group *g = sGroups[i];

            if (sFence >= 0)
                find_goal(g);
            for (k = 0; k < g->tail && at < 0; k++)
            {
                struct BotState *s = snap_state(g->queue[k]);

                if (s != NULL && is_goal(s))
                    at = g->queue[k];
            }
        }
    if (at >= 0)
    {
        snap_go(at);
        printf("been there\n");
        return;
    }
    run(seconds);
}

/* Goes to what was found */
static void search_end(void)
{
    if (sFound >= 0)
        snap_go(sFound);
    sUntilRoom = sUntilX = sUntilZ = sUntilPair = sFence = sWant = sFound = -1;
}

static void go_near(int room, int x, int y)
{
    int best = -1, dist = 1 << 30, i, k;

    for (i = 0; i < sGroupCount; i++)
        if (sGroups[i]->room == room)
            for (k = 0; k < sGroups[i]->tail; k++)
            {
                struct BotState *s = snap_state(sGroups[i]->queue[k]);
                int dx, dy;

                if (s == NULL)
                    continue;
                dx = (s->x >> 8) - x * 16 - 8;
                dy = (s->y >> 8) - y * 16 - 8;
                if (dx * dx + dy * dy < dist)
                {
                    dist = dx * dx + dy * dy;
                    best = sGroups[i]->queue[k];
                }
            }
    if (best >= 0)
        snap_go(best);
    printf("%d at distance squared %d\n", best, dist);
}

int search_command(const char *name, const char *line)
{
    int a = 0, b = 0;

    if (strcmp(name, "settle") == 0) /* POLICY [FRAMES] -> END_* */
    {
        sscanf(line, "%*s %d %d", &a, &b);
        printf("%d\n", settle(a, b ? b : 30000));
    }
    else if (strcmp(name, "aim") == 0) /* ROOM (hex): prefers what leads there */
    {
        sscanf(line, "%*s %x", &a);
        aim_at(a);
        printf("ok\n");
    }
    else if (strcmp(name, "run") == 0) /* SECONDS: further in the story */
    {
        sscanf(line, "%*s %d", &a);
        run(a);
    }
    else if (strcmp(name, "until") == 0) /* ROOM SECONDS: to a room */
    {
        sscanf(line, "%*s %d %d", &sUntilRoom, &b);
        run(b);
        search_end();
    }
    else if (strcmp(name, "goto") == 0) /* ROOM X Y SECONDS [Z PAIRMOVE]: to a cell */
    {
        sscanf(line, "%*s %d %d %d %d %d %d", &sUntilRoom, &sUntilX, &sUntilY, &b, &sUntilZ, &sUntilPair);
        goto_run(b);
        search_end();
    }
    else if (strcmp(name, "getflag") == 0)
    /* ROOM X Y SECONDS SWITCH: tries everything near a cell until the switch is on */
    {
        sscanf(line, "%*s %d %d %d %d %d", &sUntilRoom, &sUntilX, &sUntilY, &b, &sWant);
        sFence = gState.room == sUntilRoom && gState.inRoom ? sUntilRoom : -1;
        for (a = 0; a < sGroupCount; a++)
            if (sGroups[a]->room == sUntilRoom)
                find_goal(sGroups[a]);
        run(b);
        search_end();
    }
    else if (strcmp(name, "near") == 0) /* ROOM X Y: to the snapshot nearest to a cell */
    {
        int x, y;

        sscanf(line, "%*s %d %d %d", &a, &x, &y);
        go_near(a, x, y);
    }
    else if (strcmp(name, "dir") == 0) /* where the states of progress and crashes go */
    {
        sscanf(line, "%*s %255s", sDir);
        printf("ok\n");
    }
    else if (strcmp(name, "verbose") == 0)
    {
        sVerbose = 1;
        printf("ok\n");
    }
    else
        return 0;
    return 1;
}
