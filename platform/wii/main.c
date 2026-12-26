/* The Wii version. Everything lies in sd:/apps/mlss: the ROM (any .gba file) and the save file.
 *
 * With a file play.txt there, it takes the keys from it, saves pictures to the folder out, and exits. */

#include <dirent.h>
#include <fat.h>
#include <gccore.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tuxedo/ppc/exception.h>
#include <tuxedo/thread.h>
#include <unistd.h>
#include <wiiuse/wpad.h>

#include "platform/autosave.h"
#include "platform/cutscene.h"
#include "platform/hardware.h"
#include "platform/rom_data.h"
#include "platform/sound.h"
#include "platform/system.h"
#include "../host/host.h"
#include "../host/save_file.h"
#include "sound_output.h"

#define FOLDER    "sd:/apps/mlss"
#define ROM_AREA  0x91000000 /* 16 MB of MEM2, which the game sees at ROM_ADDRESS */
#define WAKE_KEYS 0x304      /* L, R and Select */

static u32 *sFramebuffers[2];
static u32 sShown;
static GXRModeObj *sMode;
static bool sPlays;
static bool sSaveChanged;
static PPCExcptPanicFn sPanic;

static void fail(const char *text)
{
    SYS_Report("%s\n", text);
    console_init(sFramebuffers[0], 20, 20, sMode->fbWidth - 40, sMode->xfbHeight - 40, sMode->fbWidth * VI_DISPLAY_PIX_SZ);
    printf("\n\n  %s\n", text);
    if (!sPlays)
        sleep(10);
    exit(1);
}

/* Where the program was, for a debugger's log */
static void report_crash(unsigned exception, PPCContext *context)
{
    const u32 *frame = (const u32 *)context->gpr[1];
    u32 i;

    SYS_Report("crash %u at %08x %08x", exception, (u32)context->pc, (u32)context->lr);
    for (i = 0; i < 16 && (u32)frame >= 0x80000000 && (u32)frame < 0x94000000; i++, frame = (const u32 *)*frame)
        SYS_Report(" %08x", (u32)frame[1]);
    SYS_Report("\n");
    sPanic(exception, context);
}

/* When a frame takes seconds while it plays from a file, it hangs. */
static void watch(syswd_t alarm, void *unused)
{
    static u32 last;

    if (last == gFrame)
        report_crash(0, &KThreadGetSelf()->ctx);
    last = gFrame;
}

/* ==========================================================================
 * Files
 * ========================================================================== */

/* The upper block address translation register 6 of the data, which libogc leaves free: 16 MB, writable
 * because some data is converted when it is used */
static void map_rom(void)
{
    u32 upper = ROM_ADDRESS | 0x7F << 2 | 3;
    u32 lower = (ROM_AREA & 0x3FFFFFFF) | 2;

    asm volatile("sync; isync; mtspr 572,%2; mtspr 573,%1; mtspr 572,%0; sync; isync" : : "r"(upper), "r"(lower), "r"(0));
}

static bool read_rom(u8 *to)
{
    DIR *folder = opendir(FOLDER);
    struct dirent *entry;
    bool found = false;

    while (folder != NULL && !found && (entry = readdir(folder)) != NULL)
    {
        const char *dot = strrchr(entry->d_name, '.');
        char path[512];
        FILE *file;

        if (dot == NULL || strcasecmp(dot, ".gba") != 0)
            continue;
        snprintf(path, sizeof(path), "%s/%s", FOLDER, entry->d_name);
        file = fopen(path, "rb");
        if (file == NULL)
            continue;
        found = fread(to, 1, ROM_SIZE, file) == ROM_SIZE && checksum(to, ROM_SIZE) == ROM_CHECKSUM;
        fclose(file);
    }
    if (folder != NULL)
        closedir(folder);

    return found;
}

static void load_rom(void)
{
    struct RomLoadStats stats = {0};
    u8 *work = SYS_GetArena2Lo();
    u8 *original = (u8 *)ROM_AREA + ROM_SIZE;

    SYS_SetArena2Lo(original);
    if (!read_rom(original))
        fail("No ROM of Mario & Luigi - Superstar Saga (Europe) in " FOLDER);

    memcpy((void *)ROM_AREA, original, ROM_SIZE);
    map_rom();
    if (!rom_data_convert((u8 *)ROM_ADDRESS, original, ROM_SIZE, work, (u8 *)ROM_AREA - work, &stats))
        fail("There is not enough memory.");
    SYS_Report("%u tables of %u bytes\n", stats.copies, stats.copiedBytes);
}

/* The bytes of each block of the EEPROM are the other way round (src/agb/eeprom.c). */
static void reverse_blocks(u8 *data)
{
    u32 i;

    for (i = 0; i < EEPROM_SIZE; i++)
        if (i % 8 < 4)
        {
            u8 other = data[i ^ 7];

            data[i ^ 7] = data[i];
            data[i] = other;
        }
}

static void load_save(void)
{
    u8 saved[EEPROM_SIZE];

    if (!save_file_read(FOLDER "/mlss.sav", saved))
        save_file_read(FOLDER "/mlss.srm", saved);
    reverse_blocks(saved);
    save_convert(gHwEeprom, saved, false);
    reverse_blocks(gHwEeprom);
}

void platform_save(const u8 *data, u32 size)
{
    sSaveChanged = true;
}

static void write_save(void)
{
    static bool isBackedUp;
    FILE *file = fopen(FOLDER "/mlss.new", "wb");
    static u8 game[EEPROM_SIZE];
    static u8 saved[EEPROM_SIZE];
    bool written;

    sSaveChanged = false;
    if (file == NULL)
        return;

    memcpy(game, gHwEeprom, EEPROM_SIZE);
    reverse_blocks(game);
    save_convert(saved, game, true);
    reverse_blocks(saved);
    written = fwrite(saved, 1, EEPROM_SIZE, file) == EEPROM_SIZE;
    if (fclose(file) == 0 && written)
    {
        if (gAutosaves && !isBackedUp)
        {
            remove(FOLDER "/mlss.bak");
            rename(FOLDER "/mlss.sav", FOLDER "/mlss.bak");
            isBackedUp = true;
        }
        remove(FOLDER "/mlss.sav");
        rename(FOLDER "/mlss.new", FOLDER "/mlss.sav");
    }
}

/* ==========================================================================
 * Picture and keys
 * ========================================================================== */

static void open_screen(void)
{
    VIDEO_Init();
    PAD_Init();
    WPAD_Init();
    sMode = VIDEO_GetPreferredMode(NULL);
    sFramebuffers[0] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(sMode));
    sFramebuffers[1] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(sMode));
    VIDEO_ClearFrameBuffer(sMode, sFramebuffers[0], COLOR_BLACK);
    VIDEO_ClearFrameBuffer(sMode, sFramebuffers[1], COLOR_BLACK);
    VIDEO_Configure(sMode);
    VIDEO_SetNextFramebuffer(sFramebuffers[0]);
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
}

/* Two equal pixels in the format of the video output */
static u32 yuv(u32 colour)
{
    s32 r = (colour & 31) * 255 / 31;
    s32 g = (colour >> 5 & 31) * 255 / 31;
    s32 b = (colour >> 10 & 31) * 255 / 31;
    u32 y = (299 * r + 587 * g + 114 * b) / 1000;
    u32 cb = (-16874 * r - 33126 * g + 50000 * b + 12800000) / 100000;
    u32 cr = (50000 * r - 41869 * g - 8131 * b + 12800000) / 100000;

    return y << 24 | cb << 16 | y << 8 | cr;
}

static void show(const u16 *pixels)
{
    static u32 colours[0x8000];
    u32 stride = sMode->fbWidth / 2;
    u32 left = (stride - WIDTH) / 2;
    u32 top = (sMode->xfbHeight - HEIGHT * 2) / 2;
    u32 *buffer;
    u32 x;
    u32 y;

    if (colours[0] == 0)
        for (x = 0; x < 0x8000; x++)
            colours[x] = yuv(x);

    sShown ^= 1;
    buffer = sFramebuffers[sShown] + top * stride + left;
    for (y = 0; y < HEIGHT; y++, buffer += stride * 2)
        for (x = 0; x < WIDTH; x++)
            buffer[x] = buffer[x + stride] = colours[pixels[y * WIDTH + x] & 0x7FFF];

    VIDEO_SetNextFramebuffer(sFramebuffers[sShown]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
}

static u32 read_keys(void)
{
    static const u16 gamecube[KEY_COUNT] = {PAD_BUTTON_A,    PAD_BUTTON_B,  PAD_TRIGGER_Z,   PAD_BUTTON_START, PAD_BUTTON_RIGHT,
                                            PAD_BUTTON_LEFT, PAD_BUTTON_UP, PAD_BUTTON_DOWN, PAD_TRIGGER_R,    PAD_TRIGGER_L,
                                            PAD_BUTTON_X};
    /* held sideways; it has no button left for skipping */
    static const u32 remote[KEY_COUNT] = {WPAD_BUTTON_2,  WPAD_BUTTON_1,     WPAD_BUTTON_MINUS, WPAD_BUTTON_PLUS, WPAD_BUTTON_DOWN,
                                          WPAD_BUTTON_UP, WPAD_BUTTON_RIGHT, WPAD_BUTTON_LEFT,  WPAD_BUTTON_A,    WPAD_BUTTON_B};
    static const u32 classic[KEY_COUNT] = {
        WPAD_CLASSIC_BUTTON_A,    WPAD_CLASSIC_BUTTON_B,    WPAD_CLASSIC_BUTTON_MINUS, WPAD_CLASSIC_BUTTON_PLUS,
        WPAD_CLASSIC_BUTTON_RIGHT, WPAD_CLASSIC_BUTTON_LEFT, WPAD_CLASSIC_BUTTON_UP,    WPAD_CLASSIC_BUTTON_DOWN,
        WPAD_CLASSIC_BUTTON_FULL_R, WPAD_CLASSIC_BUTTON_FULL_L, WPAD_CLASSIC_BUTTON_X};
    u32 keys = 0;
    u32 held;
    int i;

    PAD_ScanPads();
    WPAD_ScanPads();
    held = WPAD_ButtonsHeld(0);
    if (held & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME))
        exit(0);

    for (i = 0; i < KEY_COUNT; i++)
        if (PAD_ButtonsHeld(0) & gamecube[i] || held & remote[i] || held & classic[i])
            keys |= 1 << i;

    return keys;
}

static u32 show_frame(const u16 *pixels)
{
    gFrame++;
    if (sPlays)
        return play_frame(pixels);

    if (pixels != NULL)
        show(pixels);
    return read_keys();
}

bool host_has_setting(enum Setting setting)
{
    return setting == SETTING_TEXT_SPEED || setting == SETTING_AUTOSAVE;
}

void host_use_setting(enum Setting setting)
{
    gTextSpeed = settings_get(SETTING_TEXT_SPEED);
    gAutosaves = settings_get(SETTING_AUTOSAVE);
    gShowsAtOnce = settings_get(SETTING_INPUT_LAG);
}

void host_save_settings(void)
{
    if (!sPlays)
        settings_save(FOLDER "/mlss.ini", NULL);
}

void platform_frame(const u16 *pixels)
{
    static s16 samples[SOUND_OUTPUT_SAMPLES][2];
    u32 keys;

    if (sSaveChanged)
        write_save();
    sound_render(samples);
    if (!sPlays && pixels != NULL)
        sound_play(samples);
    keys = show_frame(pixels);
    gSkipHeld = (keys & KEY_SKIP) != 0;
    *(u16 *)(gHwIo + 0x130) = ~keys & KEYS_GAME;
}

void platform_stop(void)
{
    static const u16 black[WIDTH * HEIGHT];

    while ((show_frame(black) & WAKE_KEYS) != WAKE_KEYS)
        ;
}

int main(void)
{
    sPanic = PPCExcptCurPanicFn;
    PPCExcptCurPanicFn = report_crash;
    open_screen();
    if (!fatInitDefault())
        fail("The SD card can't be read.");

    sPlays = play_load(FOLDER "/play.txt", FOLDER "/out");
    if (sPlays)
        settings_use_original();
    else
        settings_load(FOLDER "/mlss.ini", NULL);
    host_use_setting(SETTING_TEXT_SPEED);
    load_rom();
    load_save();
    if (sPlays)
    {
        const struct timespec period = {4, 0};
        syswd_t alarm;

        SYS_CreateAlarm(&alarm);
        SYS_SetPeriodicAlarm(alarm, &period, &period, watch, NULL);
    }
    else
    {
        sound_open(sMode->viTVMode >> 2 == VI_PAL ? 50000 : 59940);
        atexit(sound_close);
    }
    system_run();
    return 0;
}
