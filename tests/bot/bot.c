/* The bot runs the PC version on a stack of its own, so that it can stop it after each frame, keep snapshots of it and
 * go back to them. It takes commands from standard input, a line each, and answers each with a line (serve).
 *
 * What it does is always kept as a recording: a list of struct Move from the last loaded state or from power-on. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "bot.h"
#include "platform/pc/divide.h"
#include "tests/replay/player.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

extern int gDraws;
extern u32 gViewWidth;
extern u32 gViewHeight;

void __real_system_run(void);

struct BotState gState;
int gCrashed;
char gCrashText[256];
int gBotFrame;
long long gTotalFrames;
int gGameRan;

/* ==========================================================================
 * The game's stack and the bot's
 * ========================================================================== */

#define STACK_AT   0x60000000ull
#define STACK_SIZE 0x100000

static void *sGameStack;
static void *sBotStack;
static u32 sKeys;
static const u16 *sPicture;

/* Keeps the registers on the present stack and goes on where the other one was left. */
void swap_stacks(void **save, void *load);
__asm__(".globl swap_stacks\nswap_stacks:\n"
        "push %rbx\npush %rbp\npush %rdi\npush %rsi\npush %r12\npush %r13\npush %r14\npush %r15\n"
        "sub $168, %rsp\n"
        "movups %xmm6, (%rsp)\nmovups %xmm7, 16(%rsp)\nmovups %xmm8, 32(%rsp)\nmovups %xmm9, 48(%rsp)\n"
        "movups %xmm10, 64(%rsp)\nmovups %xmm11, 80(%rsp)\nmovups %xmm12, 96(%rsp)\nmovups %xmm13, 112(%rsp)\n"
        "movups %xmm14, 128(%rsp)\nmovups %xmm15, 144(%rsp)\n"
        "mov %rsp, (%rcx)\nmov %rdx, %rsp\n"
        "movups (%rsp), %xmm6\nmovups 16(%rsp), %xmm7\nmovups 32(%rsp), %xmm8\nmovups 48(%rsp), %xmm9\n"
        "movups 64(%rsp), %xmm10\nmovups 80(%rsp), %xmm11\nmovups 96(%rsp), %xmm12\nmovups 112(%rsp), %xmm13\n"
        "movups 128(%rsp), %xmm14\nmovups 144(%rsp), %xmm15\n"
        "add $168, %rsp\n"
        "pop %r15\npop %r14\npop %r13\npop %r12\npop %rsi\npop %rdi\npop %rbp\npop %rbx\nret\n");
#define SWAP_FRAME (168 + 8 * 8)

int __wrap_play_load(const char *inputs, const char *outDir)
{
    return 1;
}

u32 __wrap_play_frame(const u16 *pixels)
{
    sPicture = pixels;
    swap_stacks(&sGameStack, sBotStack);
    return sKeys;
}

static void game_start(void)
{
    __real_system_run();
    gCrashed = 2;
    swap_stacks(&sGameStack, sBotStack);
}

/* ==========================================================================
 * Crashes, and freezes: a frame that takes seconds of computing is ended as a crash
 * ========================================================================== */

static u64 sCodeFrom; /* the game's program */
static u64 sCodeTo;
static HANDLE sThread;
static int sFreezes;
static volatile long long sTurn;
static volatile int sInGame;

static int is_code(u64 address)
{
    return address > sCodeFrom && address < sCodeTo;
}

static void crash_leave(void)
{
    static void *unused;

    swap_stacks(&unused, sBotStack);
}

static void crash_go(CONTEXT *context)
{
    gCrashed = 1;
    context->Rip = (u64)crash_leave;
    context->Rsp = STACK_AT + 0x8000;
}

static void crash_describe(const char *what, u64 at, u64 data, const u64 *stack, int size)
{
    int n = snprintf(gCrashText, sizeof(gCrashText), "crash %s at %llx data %llx:", what, at, data);
    int found = 0;
    int i;

    for (i = 0; i < size && found < 10; i++)
        if (is_code(stack[i]))
        {
            n += snprintf(gCrashText + n, sizeof(gCrashText) - n, " %llx", stack[i]);
            found++;
        }
}

static int stack_left(u64 rsp)
{
    u64 size = (STACK_AT + STACK_SIZE - rsp) / 8;

    return size > 400 ? 400 : size;
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS *info)
{
    DWORD code = info->ExceptionRecord->ExceptionCode;
    u64 rsp = info->ContextRecord->Rsp;
    char text[16];

    if (divide_fault(info) == EXCEPTION_CONTINUE_EXECUTION)
        return EXCEPTION_CONTINUE_EXECUTION;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_INT_DIVIDE_BY_ZERO &&
        code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_STACK_OVERFLOW)
        return EXCEPTION_CONTINUE_SEARCH;
    if (rsp < STACK_AT || rsp >= STACK_AT + STACK_SIZE)
        return EXCEPTION_CONTINUE_SEARCH; /* the bot's own */

    snprintf(text, sizeof(text), "%lx", code);
    crash_describe(text, info->ContextRecord->Rip, info->ExceptionRecord->ExceptionInformation[1], (u64 *)rsp,
                   stack_left(rsp));
    crash_go(info->ContextRecord);
    return EXCEPTION_CONTINUE_EXECUTION;
}

/* Of many samples of a frozen frame the one with the fewest calls on the stack is taken: that is the function with the
 * endless loop. */
static int freeze_catch(long long turn)
{
    static u64 stack[400];
    static CONTEXT now;
    static CONTEXT best;
    int size = 0;
    int i;

    best.Rsp = 0;
    for (i = 0; i < 1000; i++)
    {
        int isInGame;

        SuspendThread(sThread);
        now.ContextFlags = CONTEXT_FULL;
        GetThreadContext(sThread, &now);
        if (!sInGame || sTurn != turn)
        {
            ResumeThread(sThread);
            return 0;
        }
        isInGame = is_code(now.Rip) && now.Rsp >= STACK_AT && now.Rsp < STACK_AT + STACK_SIZE;
        if (isInGame && now.Rsp > best.Rsp)
        {
            best = now;
            size = stack_left(now.Rsp);
            memcpy(stack, (void *)now.Rsp, size * 8);
        }
        if (i >= 150 && best.Rsp && isInGame)
        {
            crash_describe("freeze", best.Rip, 0, stack, size);
            crash_go(&now);
            SetThreadContext(sThread, &now);
            ResumeThread(sThread);
            sFreezes++;
            return 1;
        }
        ResumeThread(sThread);
        Sleep(1);
    }
    return 0;
}

static DWORD WINAPI freeze_watch(void *unused)
{
    long long turn = -1;
    u64 since = 0;

    for (;;)
    {
        FILETIME created, exited, kernel, user;
        u64 used;

        Sleep(500);
        if (!sInGame)
        {
            turn = -1;
            continue;
        }
        GetThreadTimes(sThread, &created, &exited, &kernel, &user);
        used = (u64)user.dwHighDateTime << 32 | user.dwLowDateTime;
        if (turn != sTurn)
        {
            turn = sTurn;
            since = used;
        }
        else if (used - since >= (sFreezes ? 1 : 3) * 10000000ull && freeze_catch(turn))
        {
            turn = -1;
        }
    }
    return 0;
}

/* ==========================================================================
 * The recording
 * ========================================================================== */

struct Move /* the keys of a frame, or an order before it */
{
    u16 keys;
    u8 order;
    int a, b, c;
};

static struct Move *sMoves;
static int sMoveCount;
static int sMoveMax;
static int sSpellForm = 1; /* of the Magikoopas' script: 2 is the port's own */

static void record(struct Move move)
{
    if (sMoveCount == sMoveMax)
    {
        sMoveMax = sMoveMax * 2 + 4096;
        sMoves = realloc(sMoves, sMoveMax * sizeof(*sMoves));
    }
    sMoves[sMoveCount++] = move;
}

static void apply_order(int number, int a, int b, int c)
{
    if (number == ORDER_SPELL)
    {
        DWORD before;

        VirtualProtect((void *)SPELL_SCRIPT, SPELL_LENGTH, PAGE_READWRITE, &before);
        sSpellForm = a;
    }
    game_order(number, a, b, c);
}

void order(int number, int a, int b, int c)
{
    record((struct Move){0, number, a, b, c});
    apply_order(number, a, b, c);
}

static void step(u32 keys)
{
    int ticks = game_minigame_ticks();

    if (gCrashed)
        return;
    record((struct Move){keys});
    sKeys = keys;
    gBotFrame++;
    gTotalFrames++;
    sTurn++;
    sInGame = 1;
    swap_stacks(&sBotStack, sGameStack);
    sInGame = 0;
    gGameRan = game_minigame_ticks() != ticks;
    if (!gCrashed)
        game_state(&gState, gState.ticks);
}

void frame(u32 keys)
{
    if (sSpellForm != 2)
        order(ORDER_SPELL, 2, 0, 0);
    step(keys);
}

/* ==========================================================================
 * Snapshots: the pages that differ from the first one. Pages that are the same are shared.
 * ========================================================================== */

#define PAGE       4096
#define PIECE      1024 /* a page of the variables */
#define HEAPS_AT   0x70000000ull /* build.py puts the game's heaps there */
#define HEAPS_SIZE 0x400000
#define SNAP_MAX   1500000

struct Page
{
    int refs;
    int size;
    u8 data[];
};

struct Snap
{
    int isUsed, pageCount, stackSize, frame, crashed, moveCount, parent;
    void *stackAt;
    int *index;
    struct Page **pages; /* NULL when only the moves are left */
    u8 *stack;
    struct Move *moves; /* since the parent */
    struct BotState state;
};

static struct Region
{
    u64 from, to;
} sRegions[4096];
static int sRegionCount;
static u32 sBuild; /* states only fit the program they were made with */

static int sPageCount;
static int sHeapPages; /* these come first */
static u8 **sPageAt;
static short *sPageSize;
static u8 *sFirst;           /* what each page was in the first snapshot */
static struct Page **sPages; /* what it was in the last one; NULL: as in sFirst */
static u8 *sIsWritten;

static struct Snap *sSnaps;
static int sCurrent = -1; /* the present moves follow those of this snapshot */
static int sNextSnap;
static long long sSnapBytes;

static u8 *first_data(int page)
{
    return sFirst + (size_t)page * PAGE;
}

static u8 *page_data(int page, struct Page *data)
{
    return data != NULL ? data->data : first_data(page);
}

static void regions_read(const char *dir)
{
    char path[1024];
    FILE *file;

    snprintf(path, sizeof(path), "%s/regions.txt", dir);
    file = fopen(path, "r");
    if (file == NULL || fscanf(file, "%x %llx %llx", &sBuild, &sCodeFrom, &sCodeTo) != 3)
    {
        fprintf(stderr, "no regions.txt\n");
        exit(1);
    }
    while (fscanf(file, "%llx %llx", &sRegions[sRegionCount].from, &sRegions[sRegionCount].to) == 2)
        sRegionCount++;
    fclose(file);
}

static void snaps_init(void)
{
    int n = HEAPS_SIZE / PAGE;
    int i;
    u64 at;

    for (i = 0; i < sRegionCount; i++)
        n += (sRegions[i].to - sRegions[i].from + PIECE - 1) / PIECE;
    sPageCount = n;
    sPageAt = malloc(n * sizeof(*sPageAt));
    sPageSize = malloc(n * sizeof(*sPageSize));
    sPages = calloc(n, sizeof(*sPages));
    sIsWritten = calloc(n, 1);
    sFirst = VirtualAlloc(NULL, (size_t)n * PAGE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    sSnaps = VirtualAlloc(NULL, SNAP_MAX * sizeof(*sSnaps), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    n = 0;
    for (at = HEAPS_AT; at < HEAPS_AT + HEAPS_SIZE; at += PAGE, n++)
    {
        sPageAt[n] = (u8 *)at;
        sPageSize[n] = PAGE;
    }
    sHeapPages = n;
    for (i = 0; i < sRegionCount; i++)
        for (at = sRegions[i].from; at < sRegions[i].to; at += PIECE, n++)
        {
            sPageAt[n] = (u8 *)at;
            sPageSize[n] = sRegions[i].to - at < PIECE ? sRegions[i].to - at : PIECE;
        }
}

/* Marks the pages of the heaps that were written since the last time. */
static void find_written(void)
{
    static void *at[HEAPS_SIZE / PAGE];
    ULONG_PTR count = HEAPS_SIZE / PAGE;
    DWORD size;

    memset(sIsWritten, 0, sHeapPages);
    GetWriteWatch(WRITE_WATCH_FLAG_RESET, (void *)HEAPS_AT, HEAPS_SIZE, at, &count, &size);
    while (count > 0)
        sIsWritten[((u64)at[--count] - HEAPS_AT) / PAGE] = 1;
}

static void page_drop(struct Page *page)
{
    if (page != NULL && --page->refs == 0)
    {
        sSnapBytes -= page->size;
        free(page);
    }
}

static void first_set(void)
{
    int i;

    for (i = 0; i < sPageCount; i++)
    {
        memcpy(first_data(i), sPageAt[i], sPageSize[i]);
        page_drop(sPages[i]);
        sPages[i] = NULL;
    }
    find_written();
}

static void page_update(int i)
{
    struct Page *page;

    if (i < sHeapPages && !sIsWritten[i])
        return;
    if (memcmp(sPageAt[i], page_data(i, sPages[i]), sPageSize[i]) == 0)
        return;
    page_drop(sPages[i]);
    sPages[i] = NULL;
    if (memcmp(sPageAt[i], first_data(i), sPageSize[i]) == 0)
        return;
    page = malloc(sizeof(*page) + sPageSize[i]);
    page->refs = 1;
    page->size = sPageSize[i];
    memcpy(page->data, sPageAt[i], page->size);
    sSnapBytes += page->size;
    sPages[i] = page;
}

int snap_take(void)
{
    struct Snap *snap;
    int id = sNextSnap;
    int count = 0;
    int i;

    for (i = 0; sSnaps[id].isUsed; i++)
    {
        id = (id + 1) % SNAP_MAX;
        if (i == SNAP_MAX)
        {
            fprintf(stderr, "no snapshots left\n");
            ExitProcess(3);
        }
    }
    sNextSnap = (id + 1) % SNAP_MAX;
    snap = &sSnaps[id];

    find_written();
    for (i = 0; i < sPageCount; i++)
    {
        page_update(i);
        count += sPages[i] != NULL;
    }
    snap->isUsed = 1;
    snap->pageCount = count;
    snap->frame = gBotFrame;
    snap->crashed = gCrashed;
    snap->state = gState;
    snap->index = malloc(count * sizeof(*snap->index) + 1);
    snap->pages = malloc(count * sizeof(*snap->pages) + 1);
    for (count = i = 0; i < sPageCount; i++)
        if (sPages[i] != NULL)
        {
            snap->index[count] = i;
            snap->pages[count++] = sPages[i];
            sPages[i]->refs++;
        }
    snap->stackAt = sGameStack;
    snap->stackSize = STACK_AT + STACK_SIZE - (u64)sGameStack;
    snap->stack = malloc(snap->stackSize);
    memcpy(snap->stack, sGameStack, snap->stackSize);
    snap->parent = sCurrent;
    snap->moveCount = sMoveCount;
    snap->moves = malloc(sMoveCount * sizeof(*sMoves) + 1);
    memcpy(snap->moves, sMoves, sMoveCount * sizeof(*sMoves));
    sSnapBytes += count * 12 + snap->stackSize;
    sMoveCount = 0;
    sCurrent = id;
    return id;
}

void snap_go(int id)
{
    struct Snap *snap = &sSnaps[id];
    int next = 0;
    int i;

    if (snap->pages == NULL)
    {
        fprintf(stderr, "snapshot %d is gone\n", id);
        ExitProcess(4);
    }
    find_written();
    for (i = 0; i < sPageCount; i++)
    {
        struct Page *page = next < snap->pageCount && snap->index[next] == i ? snap->pages[next++] : NULL;

        if (i >= sHeapPages ? memcmp(sPageAt[i], page_data(i, page), sPageSize[i]) != 0
                            : sIsWritten[i] || page != sPages[i])
            memcpy(sPageAt[i], page_data(i, page), sPageSize[i]);
        if (page != sPages[i])
        {
            if (page != NULL)
                page->refs++;
            page_drop(sPages[i]);
            sPages[i] = page;
        }
    }
    find_written();
    sGameStack = snap->stackAt;
    memcpy(sGameStack, snap->stack, snap->stackSize);
    gBotFrame = snap->frame;
    gCrashed = snap->crashed;
    gState = snap->state;
    sMoveCount = 0;
    sCurrent = id;
}

void snap_drop(int id)
{
    struct Snap *snap = &sSnaps[id];
    int i;

    if (snap->pages == NULL)
        return;
    for (i = 0; i < snap->pageCount; i++)
        page_drop(snap->pages[i]);
    sSnapBytes -= snap->pageCount * 12 + snap->stackSize;
    free(snap->index);
    free(snap->pages);
    free(snap->stack);
    snap->index = NULL;
    snap->pages = NULL;
    snap->stack = NULL;
}

void snap_forget(int id)
{
    snap_drop(id);
    free(sSnaps[id].moves);
    memset(&sSnaps[id], 0, sizeof(sSnaps[id]));
}

int snap_current(void)
{
    return sCurrent;
}

int snap_frame(int id)
{
    return sSnaps[id].frame;
}

struct BotState *snap_state(int id)
{
    return sSnaps[id].pages != NULL ? &sSnaps[id].state : NULL;
}

long long snap_bytes(void)
{
    return sSnapBytes;
}

int snap_is_full(void)
{
    return sNextSnap > SNAP_MAX - 100000;
}

/* ==========================================================================
 * Files. A state: the head, struct BotState, all pages, the stack and the moves. A recording: only moves.
 * ========================================================================== */

struct Head
{
    u32 build;
    int stackSize, frame, moveCount;
    void *stackAt;
};

/* All moves up to now */
static struct Move *all_moves(int *count)
{
    struct Move *moves;
    struct Move *to;
    int n = sMoveCount;
    int i;

    for (i = sCurrent; i >= 0; i = sSnaps[i].parent)
        n += sSnaps[i].moveCount;
    moves = malloc(n * sizeof(*moves) + 1);
    to = moves + n - sMoveCount;
    memcpy(to, sMoves, sMoveCount * sizeof(*moves));
    for (i = sCurrent; i >= 0; i = sSnaps[i].parent)
    {
        to -= sSnaps[i].moveCount;
        memcpy(to, sSnaps[i].moves, sSnaps[i].moveCount * sizeof(*moves));
    }
    *count = n;
    return moves;
}

int moves_save(const char *path)
{
    FILE *file = fopen(path, "wb");
    struct Move *moves;
    int count;

    if (file == NULL)
        return -1;
    moves = all_moves(&count);
    fwrite(moves, sizeof(*moves), count, file);
    fclose(file);
    free(moves);
    return count;
}

static int write_state(const char *path, const struct Move *moves, int count)
{
    FILE *file = fopen(path, "wb");
    struct Head head = {sBuild, STACK_AT + STACK_SIZE - (u64)sGameStack, gBotFrame, count, sGameStack};
    int i;

    if (file == NULL)
        return -1;
    fwrite(&head, sizeof(head), 1, file);
    fwrite(&gState, sizeof(gState), 1, file);
    for (i = 0; i < sPageCount; i++)
        fwrite(sPageAt[i], 1, sPageSize[i], file);
    fwrite(sGameStack, 1, head.stackSize, file);
    fwrite(moves, sizeof(*moves), count, file);
    fclose(file);
    return 0;
}

int state_save(const char *path)
{
    int count;
    struct Move *moves = all_moves(&count);
    int result = write_state(path, moves, count);

    free(moves);
    return result;
}

static int state_load(const char *path)
{
    FILE *file = fopen(path, "rb");
    struct Head head;
    int i;

    if (file == NULL || fread(&head, sizeof(head), 1, file) != 1 || head.build != sBuild)
    {
        if (file != NULL)
            fclose(file);
        return -1;
    }
    fread(&gState, sizeof(gState), 1, file);
    for (i = 0; i < sPageCount; i++)
        fread(sPageAt[i], 1, sPageSize[i], file);
    sGameStack = head.stackAt;
    fread(sGameStack, 1, head.stackSize, file);
    if (sMoveMax < head.moveCount)
    {
        sMoveMax = head.moveCount + 4096;
        sMoves = realloc(sMoves, sMoveMax * sizeof(*sMoves));
    }
    fread(sMoves, sizeof(*sMoves), head.moveCount, file);
    fclose(file);
    sMoveCount = head.moveCount;
    gBotFrame = head.frame;
    gCrashed = 0;
    sCurrent = -1;
    apply_order(ORDER_SPELL, 1, 0, 0);
    for (i = 0; i < sMoveCount; i++)
        if (sMoves[i].order == ORDER_SPELL)
            apply_order(ORDER_SPELL, sMoves[i].a, 0, 0);
    return snap_take();
}

/* States without moves to save on the way through a recording */
static struct Base
{
    int frame;
    char path[256];
} sBases[1000];
static int sBaseCount;

static int bases_read(const char *path)
{
    FILE *file = fopen(path, "r");

    sBaseCount = 0;
    while (file != NULL && sBaseCount < 1000 &&
           fscanf(file, "%d %255s", &sBases[sBaseCount].frame, sBases[sBaseCount].path) == 2)
        sBaseCount++;
    if (file != NULL)
        fclose(file);
    return sBaseCount;
}

/* Plays a recording from the present state. Its first `old` moves were made with older battle code. */
static int play(const char *path, int old)
{
    FILE *file = fopen(path, "rb");
    struct Move move;
    int base = 0;
    int i;

    if (file == NULL)
        return -1;
    if (old)
    {
        apply_order(ORDER_OLD, 1, 0, 0);
        apply_order(ORDER_SPELL, 1, 0, 0);
    }
    for (i = 0; !gCrashed && fread(&move, sizeof(move), 1, file) == 1; i++)
    {
        if (old && i == old)
            apply_order(ORDER_OLD, 0, 0, 0);
        for (; base < sBaseCount && gBotFrame >= sBases[base].frame; base++)
            write_state(sBases[base].path, NULL, 0);
        if (move.order)
            order(move.order, move.a, move.b, move.c);
        else
            step(move.keys);
    }
    fclose(file);
    return i;
}

/* A bitmap of 24 bits. It takes two frames, which are undone. */
static void picture(const char *path)
{
    static u8 row[640 * 3 + 4];
    int width = gViewWidth;
    int height = gViewHeight;
    int size = (width * 3 + 3) & ~3;
    int id = snap_take();
    int head[13] = {54 + size * height, 0, 54, 40, width, height, 1 | 24 << 16};
    FILE *file = fopen(path, "wb");
    int x;
    int y;

    gDraws = 1;
    frame(0);
    frame(0);
    if (file != NULL)
    {
        fwrite("BM", 1, 2, file);
        fwrite(head, 1, 52, file);
        for (y = height - 1; y >= 0 && sPicture != NULL; y--)
        {
            for (x = 0; x < width; x++)
            {
                int colour = sPicture[y * width + x];

                row[x * 3] = (colour >> 10 & 31) << 3;
                row[x * 3 + 1] = (colour >> 5 & 31) << 3;
                row[x * 3 + 2] = (colour & 31) << 3;
            }
            fwrite(row, 1, size, file);
        }
        fclose(file);
    }
    snap_go(id);
    snap_drop(id);
    gDraws = 0;
}

/* ==========================================================================
 * Commands
 * ========================================================================== */

static unsigned sRandom = 1;

int rnd(int n)
{
    sRandom = sRandom * 1103515245u + 12345u;
    return (int)(sRandom >> 16 & 0x7FFF) % n;
}

static int parse_keys(char *text)
{
    static const char *const names[] = {"A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L"};
    int keys = 0;
    int i;

    for (text = strtok(text, "+"); text != NULL; text = strtok(NULL, "+"))
        for (i = 0; i < 10; i++)
            if (strcmp(text, names[i]) == 0)
                keys |= 1 << i;
    return keys;
}

void print_state(void)
{
    struct BotState *s = &gState;

    printf("{\"frame\":%d,\"crashed\":%d,\"inRoom\":%d,\"room\":%d,\"phase\":%d,\"steers\":%d,\"leader\":%d,"
           "\"together\":%d,\"pair\":%d,\"x\":%d,\"y\":%d,\"z\":%d,\"h\":%d,\"busy\":%d,\"jumps\":%d,\"threads\":%d,"
           "\"mask\":%d,\"calm\":%d,\"flags\":%u,\"contact\":%d}\n",
           gBotFrame, gCrashed, s->inRoom, s->room, s->phase, s->steers, s->leader, s->together, s->pairMove, s->x >> 8,
           s->y >> 8, s->z >> 8, s->h >> 8, s->busy, s->jumps, s->threads, s->keyMask, s->calm, s->flagsHash,
           s->contact);
}

/* What is in the room, as JSON */
static void print_room(void)
{
    struct BotBox box[64];
    struct BotObj obj[32];
    int count = game_exits(box);
    int i;

    printf("{\"exits\":[");
    for (i = 0; i < count; i++)
        printf("%s[%d,%d,%d,%d,%d,%d,%d,%d,%d]", i ? "," : "", box[i].left, box[i].top, box[i].right, box[i].bottom,
               box[i].kind, box[i].id, box[i].upper, box[i].x, box[i].y);
    printf("],\"zones\":[");
    count = game_zones(box);
    for (i = 0; i < count; i++)
        printf("%s[%d,%d,%d,%d,%d,%d,%d,%d]", i ? "," : "", box[i].left, box[i].top, box[i].right, box[i].bottom,
               box[i].kind, box[i].id, box[i].x, box[i].y);
    printf("],\"objs\":[");
    count = game_objs(obj);
    for (i = 0; i < count; i++)
        printf("%s[%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]", i ? "," : "", obj[i].type, obj[i].x >> 8,
               obj[i].y >> 8, obj[i].z >> 8, obj[i].h >> 8, obj[i].active, obj[i].visible, obj[i].solid, obj[i].trigger,
               obj[i].touchable, obj[i].interacts, obj[i].width, obj[i].depth, obj[i].height, obj[i].kind,
               obj[i].script);
    printf("]}\n");
}

/* The cells of the map: floor, height and upper end of the block / kind */
static void print_grid(void)
{
    int x;
    int y;

    for (y = 0; y < gState.mapH / 16; y++)
    {
        for (x = 0; x < gState.mapW / 16; x++)
        {
            int kind = 0;
            int heights = game_heights(x, y, &kind);

            printf("%06x/%04x ", heights & 0xFFFFFF, kind);
        }
        printf(";");
    }
    printf("\n");
}

static void print_flags(void)
{
    u32 flags[0x1B60 / 32];
    u8 vars[0x1A8];
    int i;

    game_copy_flags(flags, vars);
    for (i = 0; i < 0x1B60 / 32; i++)
        printf("%08x", flags[i]);
    printf(" ");
    for (i = 0; i < 0x1A8; i++)
        printf("%02x", vars[i]);
    printf("\n");
}

static int bot_command(const char *name, const char *line)
{
    char text[512] = "";
    int a = 0;
    int b = 0;
    int c = 0;
    int d = 0;

    if (strcmp(name, "keys") == 0) /* KEYS FRAMES */
    {
        sscanf(line, "%*s %511s %d", text, &a);
        b = parse_keys(text);
        while (a-- > 0 && !gCrashed)
            frame(b);
        print_state();
    }
    else if (strcmp(name, "state") == 0)
    {
        print_state();
    }
    else if (strcmp(name, "snap") == 0) /* -> its number */
    {
        printf("%d\n", snap_take());
    }
    else if (strcmp(name, "go") == 0) /* NUMBER of a snapshot */
    {
        sscanf(line, "%*s %d", &a);
        snap_go(a);
        print_state();
    }
    else if (strcmp(name, "drop") == 0)
    {
        sscanf(line, "%*s %d", &a);
        snap_drop(a);
        printf("ok\n");
    }
    else if (strcmp(name, "save") == 0) /* FILE: a state */
    {
        sscanf(line, "%*s %511s", text);
        printf("%d\n", state_save(text));
    }
    else if (strcmp(name, "load") == 0)
    {
        sscanf(line, "%*s %511s", text);
        printf("%d\n", state_load(text));
    }
    else if (strcmp(name, "moves") == 0) /* FILE: the recording since the last loaded state */
    {
        sscanf(line, "%*s %511s", text);
        printf("%d\n", moves_save(text));
    }
    else if (strcmp(name, "bases") == 0) /* FILE with lines "FRAME FILE": states to save during the next `play` */
    {
        sscanf(line, "%*s %511s", text);
        printf("%d\n", bases_read(text));
    }
    else if (strcmp(name, "play") == 0) /* FILE [OLD]: a recording */
    {
        sscanf(line, "%*s %511s %d", text, &a);
        play(text, a);
        print_state();
    }
    else if (strcmp(name, "pic") == 0) /* FILE.bmp */
    {
        sscanf(line, "%*s %511s", text);
        picture(text);
        printf("ok\n");
    }
    else if (strcmp(name, "order") == 0) /* NUMBER A B C: a cheat, which the recording shows */
    {
        sscanf(line, "%*s %d %d %d %d", &a, &b, &c, &d);
        order(a, b, c, d);
        printf("ok\n");
    }
    else if (strcmp(name, "look") == 0)
    {
        print_room();
    }
    else if (strcmp(name, "grid") == 0)
    {
        print_grid();
    }
    else if (strcmp(name, "flags") == 0) /* all switches, then all variables */
    {
        print_flags();
    }
    else if (strcmp(name, "seed") == 0) /* of the bot's own random numbers */
    {
        sscanf(line, "%*s %u", &sRandom);
        printf("ok\n");
    }
    else if (strcmp(name, "crash") == 0)
    {
        printf("%s\n", gCrashText);
    }
    else
    {
        return 0;
    }
    return 1;
}

static void serve(void)
{
    static char line[1024];

    while (fgets(line, sizeof(line), stdin) != NULL)
    {
        char name[32] = "";

        sscanf(line, "%31s", name);
        if (!bot_command(name, line) && !random_command(name, line) && !search_command(name, line))
            printf("?\n");
        fflush(stdout);
    }
    ExitProcess(0);
}

void __wrap_system_run(void)
{
    const char *dir = getenv("BOT_DIR");
    void **top = (void **)(STACK_AT + STACK_SIZE - 0x100);

    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    if (!VirtualAlloc((void *)HEAPS_AT, HEAPS_SIZE, MEM_COMMIT | MEM_RESERVE | MEM_WRITE_WATCH, PAGE_READWRITE) ||
        !VirtualAlloc((void *)STACK_AT, STACK_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))
    {
        fprintf(stderr, "the memory for the heaps and the stack is not free\n");
        exit(1);
    }
    regions_read(dir);
    game_read_lists(dir);
    AddVectoredExceptionHandler(1, on_crash);
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &sThread, 0, FALSE,
                    DUPLICATE_SAME_ACCESS);
    CreateThread(NULL, 0, freeze_watch, NULL, 0, NULL);
    gDraws = 0;
    snaps_init();

    top[-1] = NULL;
    top[-2] = game_start;
    sGameStack = (u8 *)&top[-2] - SWAP_FRAME;
    swap_stacks(&sBotStack, sGameStack);
    game_state(&gState, 0);
    first_set();
    printf("ready\n");
    fflush(stdout);
    serve();
}
