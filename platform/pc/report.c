/* Every session leaves a file with all that is needed to play it again (tests/replay/report.py), and where it crashed or
 * hung. It is written with Windows' own functions, which still work when the program is broken. */

#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "platform/system.h"
#include "platform/view.h"
#include "report.h"

#define REPORTS_MAX  50
#define HANG_SECONDS 10
#define KEYS_EVERY   600 /* frames; also written when they stay the same */
#define STACK_SIZE   2000
#define CALLS_MAX    40
#define SAVE_ROW     32
#define TEXT_SIZE    0x10000
#define SLOW_NS      25000000 /* a frame has 16.7 ms */
#define SLOW_MAX     500 /* of them, in a session */

static HANDLE sFile = INVALID_HANDLE_VALUE;
static HANDLE sGameThread;
static volatile bool sIsRunning;

/* The disk may be slow, so the game leaves the text here for the other thread. */
static char sText[TEXT_SIZE];
static int sLength;
static CRITICAL_SECTION sTextLock;
static CRITICAL_SECTION sFileLock;

static void write_file(void)
{
    static char text[TEXT_SIZE];
    DWORD written;
    int length;

    if (sFile == INVALID_HANDLE_VALUE)
        return;
    EnterCriticalSection(&sFileLock);
    EnterCriticalSection(&sTextLock);
    length = sLength;
    memcpy(text, sText, length);
    sLength = 0;
    LeaveCriticalSection(&sTextLock);
    if (length != 0)
        WriteFile(sFile, text, length, &written, NULL);
    LeaveCriticalSection(&sFileLock);
}

static void write_text(const char *format, ...)
{
    char text[1024];
    va_list args;
    int length;

    if (sFile == INVALID_HANDLE_VALUE)
        return;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    length = strlen(text);
    if (sLength + length > TEXT_SIZE)
        write_file();
    EnterCriticalSection(&sTextLock);
    memcpy(sText + sLength, text, length);
    sLength += length;
    LeaveCriticalSection(&sTextLock);
}

/* ==========================================================================
 * Crashes and hangs
 * ========================================================================== */

static DWORD64 sStack[STACK_SIZE];

static int copy_stack(const CONTEXT *context)
{
    const DWORD64 *stack = (const DWORD64 *)context->Rsp;
    int count = 0;

    while (count < STACK_SIZE && ReadProcessMemory(GetCurrentProcess(), &stack[count], &sStack[count], sizeof(*stack), NULL))
        count++;
    return count;
}

/* The program's own code */
static const u8 *find_code(u32 *size)
{
    const u8 *base = (const u8 *)GetModuleHandleA(NULL);
    const IMAGE_NT_HEADERS *headers = (const IMAGE_NT_HEADERS *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);

    *size = headers->OptionalHeader.SizeOfCode;
    return base + headers->OptionalHeader.BaseOfCode;
}

static void write_place(const char *what, int stackSize)
{
    u32 size;
    DWORD64 code = (DWORD64)find_code(&size);
    char calls[CALLS_MAX * 18 + 1] = "";
    int length = 0;
    int i;

    for (i = 0; i < stackSize && length < CALLS_MAX * 17; i++)
        if (sStack[i] > code && sStack[i] < code + size)
            length += snprintf(calls + length, sizeof(calls) - length, " %llx", sStack[i]);
    fprintf(stderr, "%s\nstack:%s\n", what, calls);
    write_text("# %s\r\n# stack:%s\r\n", what, calls);
    write_file();
}

LONG WINAPI report_crash(EXCEPTION_POINTERS *info)
{
    const EXCEPTION_RECORD *record = info->ExceptionRecord;
    char what[160];
    char text[400];
    int length;

    sIsRunning = false;
    length = snprintf(what, sizeof(what), "crash %08lX at %llx, frame %u", record->ExceptionCode, info->ContextRecord->Rip, gFrame);
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
        snprintf(what + length, sizeof(what) - length, ", %s %llx", record->ExceptionInformation[0] ? "writes" : "reads",
                 record->ExceptionInformation[1]);
    write_place(what, copy_stack(info->ContextRecord));

    if (sGameThread != NULL)
    {
        snprintf(text, sizeof(text), "The game has crashed (%08lX at %llx, frame %u). What you have saved is still there.%s",
                 record->ExceptionCode, info->ContextRecord->Rip, gFrame,
                 sFile != INVALID_HANDLE_VALUE ? "\n\nThe newest file in the folder \"reports\" has the details." : "");
        MessageBoxA(NULL, text, "Beanport", MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

static void report_hang(void)
{
    CONTEXT context = {.ContextFlags = CONTEXT_FULL};
    char what[80];
    int size = 0;

    /* Nothing in between may wait for something that the stopped thread holds */
    if (SuspendThread(sGameThread) == (DWORD)-1)
        return;
    if (GetThreadContext(sGameThread, &context))
        size = copy_stack(&context);
    ResumeThread(sGameThread);

    snprintf(what, sizeof(what), "hang at %llx, frame %u", context.Rip, gFrame);
    write_place(what, size);
    if (MessageBoxA(NULL, "The game doesn't go on. The newest file in the folder \"reports\" has the details.\n\n"
                          "Close it? What you have saved is still there.",
                    "Beanport", MB_YESNO | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST) == IDYES)
        TerminateProcess(GetCurrentProcess(), 1);
}

static DWORD WINAPI watch(void *unused)
{
    u32 last = 0;
    int seconds = 0;

    for (;;)
    {
        Sleep(1000);
        write_file();
        seconds = sIsRunning && gFrame == last ? seconds + 1 : 0;
        last = gFrame;
        if (seconds == HANG_SECONDS)
            report_hang();
    }
    return 0;
}

/* ==========================================================================
 * The session
 * ========================================================================== */

/* Their names are dates, and the folder lists them in order. */
static void delete_oldest(const char *folder)
{
    char path[1200];
    WIN32_FIND_DATAA found;
    HANDLE search;
    int count;
    int pass;

    snprintf(path, sizeof(path), "%s/20*.txt", folder);
    for (pass = 0, count = 0; pass < 2; pass++)
    {
        search = FindFirstFileA(path, &found);
        if (search == INVALID_HANDLE_VALUE)
            return;
        do
        {
            char old[1500];

            if (pass == 0)
            {
                count++;
            }
            else if (count-- >= REPORTS_MAX)
            {
                snprintf(old, sizeof(old), "%s/%s", folder, found.cFileName);
                DeleteFileA(old);
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
}

void report_start(void)
{
    char folder[1100];
    char path[1200];
    SYSTEMTIME now;
    const u8 *code;
    u32 size;
    int i;
    int k;

    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &sGameThread, 0, FALSE, DUPLICATE_SAME_ACCESS);

    snprintf(folder, sizeof(folder), "%sreports", SDL_GetBasePath());
    CreateDirectoryA(folder, NULL);
    delete_oldest(folder);
    GetLocalTime(&now);
    snprintf(path, sizeof(path), "%s/%04u-%02u-%02u %02u-%02u-%02u.txt", folder, now.wYear, now.wMonth, now.wDay, now.wHour,
             now.wMinute, now.wSecond);
    InitializeCriticalSection(&sTextLock);
    InitializeCriticalSection(&sFileLock);
    if (settings_save(path, NULL))
        sFile = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    code = find_code(&size);
    write_text("build = %08x\r\n", checksum(code, size));
    for (i = 0; i < EEPROM_SIZE; i += SAVE_ROW)
    {
        char row[SAVE_ROW * 2 + 1];

        for (k = 0; k < SAVE_ROW; k++)
            snprintf(row + k * 2, 3, "%02x", gHwEeprom[i + k]);
        write_text("save = %s\r\n", row);
    }
    CloseHandle(CreateThread(NULL, 0, watch, NULL, 0, NULL));
}

u32 report_keys(u32 keys, bool isShown)
{
    static u32 lastKeys;
    static u32 width;
    static u32 height;
    char names[80] = "";
    int i;

    if (isShown && (width != gViewWidth || height != gViewHeight))
    {
        width = gViewWidth;
        height = gViewHeight;
        write_text("%u view %ux%u\r\n", gFrame, width, height);
    }
    if (keys != lastKeys || gFrame % KEYS_EVERY == 0)
    {
        for (i = 0; i < KEY_COUNT; i++)
            if (keys >> i & 1)
            {
                strcat(names, names[0] != 0 ? "+" : "");
                strcat(names, gKeyNames[i]);
            }
        write_text("%u keys %s\r\n", gFrame, names[0] != 0 ? names : "-");
        lastKeys = keys;
    }
    sIsRunning = true;
    return keys;
}

void report_pause(void)
{
    sIsRunning = false;
}

static int sSlowCount;

static u32 sMessage; /* the one that took longest in this frame */
static u32 sMessageTime;

void report_time(enum FramePart part)
{
    static Uint64 last;
    static u32 times[TIME_COUNT]; /* microseconds */
    Uint64 now = SDL_GetTicksNS();
    Uint64 all = 0;
    int i;

    times[part] = last != 0 ? (now - last) / 1000 : 0;
    last = now;
    if (part != TIME_REST)
        return;

    for (i = 0; i < TIME_COUNT; i++)
        all += times[i];
    if (all * 1000 > SLOW_NS && sSlowCount++ < SLOW_MAX)
        write_text("%u slow %llu: game %u, save %u, sound %u, picture %u, wait %u, events %u (message %x: %u), rest %u\r\n", gFrame, all, times[TIME_GAME],
                   times[TIME_SAVE], times[TIME_SOUND], times[TIME_PICTURE], times[TIME_WAIT], times[TIME_EVENTS], sMessage, sMessageTime,
                   times[TIME_REST]);
    sMessage = 0;
    sMessageTime = 0;
}

void report_message(u32 message, u64 nanoseconds)
{
    if (nanoseconds / 1000 <= sMessageTime)
        return;
    sMessage = message;
    sMessageTime = nanoseconds / 1000;
}

void report_silence(void)
{
    if (sSlowCount++ < SLOW_MAX)
        write_text("%u silence\r\n", gFrame);
}

void report_mark(void)
{
    write_text("%u mark\r\n", gFrame);
}

void report_end(void)
{
    write_text("# closed, frame %u\r\n", gFrame);
    write_file();
}
