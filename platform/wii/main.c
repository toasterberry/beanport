/* The Wii version. Everything lies in sd:/apps/mlss: the ROM (any .gba file) and the save file.
 *
 * With a file play.txt there, it takes the keys from it, saves pictures to the folder out, and exits. The settings are
 * then the original's, but for those in play.ini. */

#include <dirent.h>
#include <fat.h>
#include <gccore.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tuxedo/ppc/exception.h>
#include <tuxedo/thread.h>
#include <unistd.h>

#include "platform/autosave.h"
#include "platform/bonus_hint.h"
#include "platform/cutscene.h"
#include "platform/hardware.h"
#include "platform/home_menu.h"
#include "platform/rom_data.h"
#include "platform/sound.h"
#include "platform/system.h"
#include "platform/view.h"
#include "../host/host.h"
#include "../host/save_file.h"
#include "controls.h"
#include "screen.h"
#include "sound_output.h"
#include "timer.h"

#define FOLDER    "sd:/apps/mlss"
#define ROM_AREA  0x91000000 /* 16 MB of MEM2, which the game sees at ROM_ADDRESS */
#define WAKE_KEYS 0x304      /* L, R and Select */

#define WRITER_STACK    0x8000
#define WRITER_PRIORITY 40 /* below the game's 64 */

static bool sPlays;
static PPCExcptPanicFn sPanic;

static void fail(const char *text)
{
    GXRModeObj *mode = screen_mode();

    SYS_Report("%s\n", text);
    console_init(screen_framebuffer(), 20, 20, mode->fbWidth - 40, mode->xfbHeight - 40, mode->fbWidth * VI_DISPLAY_PIX_SZ);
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

    rom_data_fix_scripts(original);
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

static bool sSaveIsForeign; /* mlss.sav isn't one of this game: it is kept under another name */

static void load_save(void)
{
    u8 saved[EEPROM_SIZE];

    if (!save_file_read(FOLDER "/mlss.sav", saved))
    {
        sSaveIsForeign = access(FOLDER "/mlss.sav", F_OK) == 0;
        /* mlss.new is alone when the power went out in write_save. */
        if (!save_file_read(FOLDER "/mlss.new", saved))
            save_file_read(FOLDER "/mlss.srm", saved);
    }
    reverse_blocks(saved);
    save_convert(gHwEeprom, saved, false);
    reverse_blocks(gHwEeprom);
}

void platform_save(const u8 *data, u32 size)
{
    save_file_changed();
}

static void write_times(void)
{
    timer_write(FOLDER "/timer.txt");
}

static u8 sSaved[EEPROM_SIZE]; /* what goes to the card */
static lwp_t sWriter = LWP_THREAD_NULL;

static void *replace_save(void *unused)
{
    static bool isBackedUp;
    FILE *file = fopen(FOLDER "/mlss.new", "wb");
    bool written;

    if (file == NULL)
        return NULL;

    written = fwrite(sSaved, 1, EEPROM_SIZE, file) == EEPROM_SIZE;
    if (fclose(file) == 0 && written)
    {
        if (sSaveIsForeign)
        {
            rename(FOLDER "/mlss.sav", FOLDER "/mlss.old");
            sSaveIsForeign = false;
        }
        if (gAutosaves && !isBackedUp)
        {
            remove(FOLDER "/mlss.bak");
            rename(FOLDER "/mlss.sav", FOLDER "/mlss.bak");
            isBackedUp = true;
        }
        remove(FOLDER "/mlss.sav");
        rename(FOLDER "/mlss.new", FOLDER "/mlss.sav");
    }
    if (settings_get(SETTING_TIMER))
        write_times();
    return NULL;
}

static void wait_for_writer(void)
{
    if (sWriter != LWP_THREAD_NULL)
        LWP_JoinThread(sWriter, NULL);
    sWriter = LWP_THREAD_NULL;
}

/* In the background, as the card can take longer than a frame */
static void write_save(void)
{
    static u8 game[EEPROM_SIZE];

    wait_for_writer();
    memcpy(game, gHwEeprom, EEPROM_SIZE);
    reverse_blocks(game);
    save_convert(sSaved, game, true);
    reverse_blocks(sSaved);
    if (LWP_CreateThread(&sWriter, replace_save, NULL, NULL, WRITER_STACK, WRITER_PRIORITY) < 0)
    {
        sWriter = LWP_THREAD_NULL;
        replace_save(NULL);
    }
}

static void finish_save(void)
{
    if (save_file_is_behind())
        write_save();
    wait_for_writer();
    if (settings_get(SETTING_TIMER))
        write_times();
}

/* ==========================================================================
 * Picture, sound and keys
 * ========================================================================== */

static bool sIsPaused;

static u32 show_frame(const u16 *pixels)
{
    gFrame++;
    if (sPlays)
        return play_frame(pixels);

    if (pixels != NULL)
        screen_show(pixels);
    else
        timer_start();
    controls_rumble(!sIsPaused && rumble_is_on());
    return controls_read();
}

bool host_has_setting(enum Setting setting)
{
    switch (setting)
    {
    case SETTING_SOUND_MIXING:
    case SETTING_SOUND_INTERPOLATION:
    case SETTING_VIEW:
    case SETTING_TV:
    case SETTING_COLOURS:
    case SETTING_SAFE_AREA:
    case SETTING_FAST_ACTIONS:
    case SETTING_AUTOSAVE:
    case SETTING_BUG_FIXES:
    case SETTING_BONUS_HINT:
    case SETTING_QUALITY_OF_LIFE:
    case SETTING_MUSIC_VOLUME:
    case SETTING_EFFECTS_VOLUME:
    case SETTING_INPUT_LAG:
    case SETTING_TIMER:
        return true;
    default:
        return false;
    }
}

bool host_has_value(enum Setting setting, u32 value)
{
    static const bool views[] = {[0] = true, [2] = true, [3] = true, [4] = true, [VIEW_AUTO] = true}; /* up to 427x240 */

    if (setting == SETTING_VIEW)
        return views[value];
    if (setting == SETTING_TV)
        return screen_can_show(value);
    return setting != SETTING_COLOURS || value != COLOURS_LCD;
}

static void use_settings(void)
{
    screen_use_settings();
    gViewSafeArea = settings_number(SETTING_SAFE_AREA);
    gUsesTvColours = settings_get(SETTING_COLOURS) == COLOURS_TV;
    gFastActions = settings_get(SETTING_FAST_ACTIONS);
    gAutosaves = settings_get(SETTING_AUTOSAVE);
    sound_set_volumes(settings_number(SETTING_MUSIC_VOLUME), settings_number(SETTING_EFFECTS_VOLUME));
    gHintsBonus = settings_get(SETTING_BONUS_HINT);
    gHelpsPlay = settings_get(SETTING_QUALITY_OF_LIFE);
    gFixesBugs = settings_get(SETTING_BUG_FIXES);
    gShowsAtOnce = settings_get(SETTING_INPUT_LAG);
}

static void use_sound_settings(void)
{
    sound_set_source(sound_set_mixing(settings_get(SETTING_SOUND_MIXING), settings_get(SETTING_SOUND_INTERPOLATION), 48000));
}

void host_use_setting(enum Setting setting)
{
    use_settings();
    if (setting == SETTING_SOUND_MIXING || setting == SETTING_SOUND_INTERPOLATION)
        use_sound_settings();
}

void host_save_settings(void)
{
    wait_for_writer();
    if (!sPlays)
        settings_save(FOLDER "/mlss.ini", NULL);
}

/* Returns the keys that were held at the end. */
static u32 run_home_menu(const u16 *pixels, u32 keys)
{
    enum HomeChoice choice;

    sIsPaused = true;
    home_menu_open(pixels);
    do
    {
        u32 held = keys;

        keys = show_frame(home_menu_picture());
        choice = home_menu_update(keys & ~held);
    } while (choice == HOME_NOTHING);
    sIsPaused = false;

    if (choice == HOME_EXIT)
        exit(0);
    if (choice == HOME_TITLE)
        system_go_to_title();
    return keys;
}

void platform_frame(const u16 *pixels)
{
    static u32 ignored; /* held since the menu */
    static s16 samples[SOUND_SAMPLES_MAX][2];
    u32 count;
    u32 keys;

    if (save_file_is_due())
        write_save();
    count = sound_render(samples);
    if (!sPlays && pixels != NULL)
        sound_play(samples, count);
    keys = show_frame(pixels);
    if (keys & KEY_HOME & ~ignored && pixels != NULL && !save_file_is_behind())
    {
        ignored = ~0u;
        keys = run_home_menu(pixels, keys);
    }
    ignored &= keys;
    keys &= ~ignored;
    gSkipHeld = (keys & KEY_SKIP) != 0;
    *(u16 *)(gHwIo + 0x130) = ~keys & KEYS_GAME;
}

void platform_stop(void)
{
    static const u16 black[VIEW_WIDTH_MAX * VIEW_HEIGHT_MAX];

    while ((show_frame(black) & WAKE_KEYS) != WAKE_KEYS)
        ;
}

int main(void)
{
    sPanic = PPCExcptCurPanicFn;
    PPCExcptCurPanicFn = report_crash;
    screen_open();
    controls_open();
    if (!fatInitDefault())
        fail("The SD card can't be read.");

    sPlays = play_load(FOLDER "/play.txt", FOLDER "/out");
    if (sPlays)
        settings_use_original();
    settings_load(sPlays ? FOLDER "/play.ini" : FOLDER "/mlss.ini", NULL);
    use_settings();
    use_sound_settings();
    load_rom();
    load_save();
    atexit(finish_save);
    if (sPlays)
    {
        const struct timespec period = {4, 0};
        syswd_t alarm;

        SYS_CreateAlarm(&alarm);
        SYS_SetPeriodicAlarm(alarm, &period, &period, watch, NULL);
    }
    else
    {
        sound_open(screen_rate() == 50 ? 60000 : 59940);
        atexit(sound_close);
    }
    timer_start();
    system_run();
    return 0;
}
