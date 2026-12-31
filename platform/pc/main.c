/* The PC version: a window, the keyboard or a gamepad, sound, and the save file next to the ROM.
 *
 *   mlss [ROM] [--save FILE] [--export FILE] [--set NAME=VALUE]... [--play INPUTS OUT [--window WIDTHxHEIGHT]]
 *
 * Without ROM it looks for one next to the program.
 *
 * Save files are .sav or .srm, as emulators have them. Without --save it is the .sav next to the ROM; if there is
 * none, the game starts with the .srm there, which stays as it is. --export only copies the save into another file.
 *
 * --play runs without a window or a save file of its own: it takes the keys from a file for tools/emu/capture.py and
 * saves pictures at the chosen frames, the save file and the sound with them. The settings are then the original's,
 * but for those from --set; otherwise they come from mlss.ini next to the program. With --window there are also
 * pictures of what a window of that size would show. */

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "platform/autosave.h"
#include "platform/bonus_hint.h"
#include "platform/cutscene.h"
#include "platform/hardware.h"
#include "platform/rom_data.h"
#include "platform/sound.h"
#include "platform/system.h"
#include "platform/view.h"
#include "../host/host.h"
#include "../host/save_file.h"
#include "../host/settings.h"
#include "controls.h"
#include "divide.h"
#include "report.h"
#include "window.h"

#define WAKE_KEYS    0x304 /* L, R and Select */
#define FRAME_NS     16742706 /* 280896 cycles of 16.78 MHz */

static SDL_AudioStream *sAudio;
static Uint64 sNextFrame;
static Uint64 sFrameTime = FRAME_NS;
static char sSavePath[1024];

static const char *sOutDir;
static FILE *sSound; /* with --play: all sound, 16 bits in stereo */
static u32 sSoundRate;
static int sTestWidth; /* of the window with --play */
static int sTestHeight;

static void fail(const char *text)
{
    fprintf(stderr, "%s\n", text);
    if (sOutDir == NULL)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Beanport", text, NULL);
    exit(1);
}

/* ==========================================================================
 * Files
 * ========================================================================== */

static bool read_rom(const char *path, u8 *rom)
{
    FILE *file = fopen(path, "rb");
    bool isRight = file != NULL && fread(rom, 1, ROM_SIZE, file) == ROM_SIZE && checksum(rom, ROM_SIZE) == ROM_CHECKSUM;

    if (file != NULL)
        fclose(file);
    return isRight;
}

/* path: empty, or the place of the ROM; then it is that of the one that was found */
static const u8 *load_rom(char *path, size_t size)
{
    const char *folder = SDL_GetBasePath();
    u8 *rom = VirtualAlloc((void *)(uintptr_t)ROM_ADDRESS, ROM_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    DWORD before;

    if (rom == NULL)
        fail("The memory for the ROM is not free. Please start the game again.");
    if (path[0] != 0)
    {
        if (!read_rom(path, rom))
            fail("This is not the ROM this game needs: Mario & Luigi - Superstar Saga (Europe).");
    }
    else
    {
        WIN32_FIND_DATAA found;
        bool isRight = false;
        HANDLE search;

        snprintf(path, size, "%s*.gba", folder);
        search = FindFirstFileA(path, &found);
        if (search != INVALID_HANDLE_VALUE)
        {
            do
            {
                snprintf(path, size, "%s%s", folder, found.cFileName);
                isRight = read_rom(path, rom);
            } while (!isRight && FindNextFileA(search, &found));
            FindClose(search);
        }
        if (!isRight)
            fail("Please put your ROM of Mario & Luigi - Superstar Saga (Europe), a .gba file, next to this program.");
    }
    rom_data_fix_scripts(rom);
    VirtualProtect(rom, ROM_SIZE, PAGE_READONLY, &before);
    return rom;
}

static bool sSaveIsForeign; /* the file there isn't one of this game: it is kept under another name */

static void load_save(const char *otherPath)
{
    if (save_file_read(sSavePath, gHwEeprom))
        return;
    sSaveIsForeign = GetFileAttributesA(sSavePath) != INVALID_FILE_ATTRIBUTES;
    if (otherPath != NULL)
        save_file_read(otherPath, gHwEeprom);
}

static void export_save(const char *path)
{
    FILE *file = fopen(path, "wbx");

    if (file == NULL)
        fail("The new file can't be made, or is there already.");
    if (!save_file_write(file, path, gHwEeprom) || fclose(file) != 0)
        fail("The new file can't be written.");
}

static bool sIsBackedUp; /* the save from before the first autosave, in case those are of no use */

void platform_save(const u8 *data, u32 size)
{
    save_file_changed();
}

/* Written to a new file first, so that the old one stays whole if anything goes wrong */
static bool replace_save(const u8 *data)
{
    char path[sizeof(sSavePath) + 4];
    FILE *file;
    bool written;

    snprintf(path, sizeof(path), "%s.new", sSavePath);
    file = fopen(path, "wb");
    if (file == NULL)
        return false;
    written = save_file_write(file, sSavePath, data) && fflush(file) == 0 && _commit(_fileno(file)) == 0;
    if (fclose(file) != 0 || !written)
        return false;

    if (sSaveIsForeign)
    {
        char other[sizeof(sSavePath) + 16];
        int number = 1;

        snprintf(other, sizeof(other), "%s.old", sSavePath);
        while (!MoveFileExA(sSavePath, other, MOVEFILE_WRITE_THROUGH))
        {
            if (GetLastError() != ERROR_ALREADY_EXISTS || ++number > 99)
                return false;
            snprintf(other, sizeof(other), "%s.old%d", sSavePath, number);
        }
        sSaveIsForeign = false;
    }
    if (gAutosaves && !sIsBackedUp)
    {
        char backup[sizeof(sSavePath) + 4];

        snprintf(backup, sizeof(backup), "%s.bak", sSavePath);
        CopyFileA(sSavePath, backup, FALSE);
        sIsBackedUp = true;
    }
    return MoveFileExA(path, sSavePath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

/* The disk can take longer than a frame, so another thread waits for it. */
static SDL_Thread *sSaver;
static SDL_AtomicInt sSaverIsDone;

static int SDLCALL save_thread(void *data)
{
    bool isWritten = replace_save(data);

    SDL_SetAtomicInt(&sSaverIsDone, 1);
    return isWritten;
}

static void finish_save(void)
{
    static bool isTold;
    int isWritten;

    if (sSaver == NULL)
        return;
    SDL_WaitThread(sSaver, &isWritten);
    sSaver = NULL;
    if (isWritten || isTold)
        return;

    isTold = true;
    fprintf(stderr, "The save file can't be written: %s\n", sSavePath);
    if (sOutDir == NULL)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Beanport",
                                 "Your progress can't be saved: the save file next to the ROM can't be written.", NULL);
}

static void write_save(void)
{
    static u8 data[EEPROM_SIZE];

    if (sSavePath[0] == 0)
        return;
    finish_save();
    memcpy(data, gHwEeprom, sizeof(data));
    SDL_SetAtomicInt(&sSaverIsDone, 0);
    sSaver = SDL_CreateThread(save_thread, "save", data);
    if (sSaver == NULL)
        replace_save(data);
    if (sOutDir != NULL)
        finish_save();
}

/* ==========================================================================
 * The window
 * ========================================================================== */

static void open_test_window(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    if (!SDL_Init(SDL_INIT_VIDEO) || !window_open(sTestWidth, sTestHeight))
        fail(SDL_GetError());
}

#define DEVICE_NAME SDL_GetAudioDeviceName(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK)

#define QUEUE_FRAMES 3 /* how late a frame may be before the sound stops, besides what the device takes at once */
#define STRETCH_MOST 4

static char sDevice[256];
static u32 sDeviceRate = 48000;
static int sDeviceSamples = 1024; /* what it takes at once */

static void use_sound_settings(void)
{
    u32 rate = settings_number(SETTING_SOUND_RATE); /* 0: auto */

    sSoundRate = sound_set_mixing(settings_get(SETTING_SOUND_MIXING), settings_get(SETTING_SOUND_INTERPOLATION),
                                  rate != 0 ? rate : SDL_clamp(sDeviceRate, 32000, SOUND_RATE_MAX));
}

static void open_sound(void)
{
    const char *name;
    SDL_AudioSpec spec;

    SDL_DestroyAudioStream(sAudio); /* an open device tells the rate it was opened with, not its own */
    name = DEVICE_NAME;
    snprintf(sDevice, sizeof(sDevice), "%s", name != NULL ? name : "");
    if (SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &sDeviceSamples))
        sDeviceRate = spec.freq;
    use_sound_settings();

    spec = (SDL_AudioSpec){SDL_AUDIO_S16LE, 2, sSoundRate};
    sAudio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (sAudio != NULL)
        SDL_ResumeAudioStreamDevice(sAudio);
}

static void change_sound(void)
{
    SDL_AudioSpec spec;

    use_sound_settings();
    spec = (SDL_AudioSpec){SDL_AUDIO_S16LE, 2, sSoundRate};
    if (sAudio != NULL)
        SDL_SetAudioStreamFormat(sAudio, &spec, NULL);
}

/* SDL moves the sound to a new device without a word if it can open that at the old rate. */
static void follow_device(void)
{
    const char *name;

    if (gFrame % 60 != 0)
        return;
    name = DEVICE_NAME;
    if (name != NULL && strncmp(name, sDevice, sizeof(sDevice) - 1) != 0)
        open_sound();
}

static void open_window(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) || !window_open(0, 0))
        fail(SDL_GetError());

    controls_start();

    open_sound();
    sNextFrame = SDL_GetTicksNS();
}

static void handle_events(void)
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
            if (save_file_is_behind())
                write_save();
            finish_save();
            report_end();
            controls_end();
            SDL_Quit();
            exit(0);
        }
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode == SDL_SCANCODE_F9)
        {
            report_mark();
            window_flash();
        }
        window_handle_event(&event);
    }
}

static void queue_silence(int size)
{
    static const u8 silence[4096];

    for (; size > 0; size -= sizeof(silence))
        SDL_PutAudioStreamData(sAudio, silence, SDL_min(size, (int)sizeof(silence)));
}

static void play_sound(bool isHeard)
{
    static s16 samples[SOUND_SAMPLES_MAX][2];
    int size = sound_render(samples) * sizeof(samples[0]);
    int queued;
    int goal;
    int missing;

    if (!isHeard)
        return;
    if (sSound != NULL)
        fwrite(samples, 1, size, sSound);
    if (sAudio == NULL)
        return;

    queued = SDL_GetAudioStreamQueued(sAudio);
    goal = size * QUEUE_FRAMES + (Sint64)sDeviceSamples * sSoundRate / sDeviceRate * sizeof(samples[0]);
    missing = goal - queued;
    if (queued == 0)
    {
        report_silence();
        queue_silence(goal);
        missing = 0;
    }
    if (missing > -size * 4)
        SDL_PutAudioStreamData(sAudio, samples, size);
    /* The clock of the sound device is never quite the computer's. */
    sound_stretch(abs(missing) < size ? 0 : SDL_clamp(missing * 2 / size, -STRETCH_MOST, STRETCH_MOST));
}

/* On a screen with more than 60 pictures a second: those from the last frame to this one, until the next is due */
static bool show_motion(const u16 *pixels)
{
    static u16 between[VIEW_WIDTH_MAX * VIEW_HEIGHT_MAX];
    Uint64 end = sNextFrame + sFrameTime;
    Uint64 period = window_shows_motion() ? window_period() : 0;
    Uint64 now = SDL_GetTicksNS();
    bool shows = false;

    if (period == 0 || now > end)
        return false;

    while (now + period / 2 < end)
    {
        Uint64 step = now + period > sNextFrame ? (now + period - sNextFrame) * VIEW_STEPS / sFrameTime : 0;

        if (step >= VIEW_STEPS)
            window_show(pixels);
        else if (system_draw_between(step, between))
            window_show(between);
        else if (!shows)
            window_show(pixels);
        shows = true;
        now += period * 3 / 4; /* in case the window doesn't wait for the screen */
        if (now > SDL_GetTicksNS())
            SDL_DelayPrecise(now - SDL_GetTicksNS());
        now = SDL_GetTicksNS();
    }
    return shows;
}

/* On a screen with 60 pictures a second, or a multiple, a frame takes as long as one or a few of them: 59.73 would
 * leave one picture on the screen twice every four seconds. It is shown halfway between two, so that a delay does no
 * harm. */
static void follow_screen(void)
{
    Uint64 next;
    Uint64 period = 0;
    bool isExact = window_next_picture(&next, &period);
    bool fits;
    Uint64 time;

    if (!isExact)
        period = window_period();
    time = period != 0 ? (FRAME_NS + period / 2) / period * period : 0;
    fits = time > FRAME_NS - FRAME_NS / 100 && time < FRAME_NS + FRAME_NS / 100;
    sFrameTime = fits ? time : FRAME_NS;
    sound_set_frame_time(sFrameTime);

    if (fits && isExact)
    {
        Sint64 early = (Sint64)(next - sNextFrame - period / 2) % (Sint64)period;

        if (early > (Sint64)period / 2)
            early -= period;
        else if (early < -(Sint64)period / 2)
            early += period;
        sNextFrame += early / 16;
    }
}

#define PAUSE_LEAST 5 /* frames */

static bool sHasWaited; /* for the picture before to leave */

static void show_picture(const u16 *pixels)
{
    Uint64 start = SDL_GetTicksNS();

    window_show(pixels);
    sHasWaited = SDL_GetTicksNS() - start > sFrameTime / 4;
}

/* Where pictures wait for the screen, one that is behind would keep all after it behind. If leaving one out doesn't
 * help, the computer is just slow, and it is tried less and less. */
static bool leaves_out_picture(void)
{
    static u32 last;
    static u32 pause = PAUSE_LEAST;
    bool leavesOut = SDL_GetTicksNS() > sNextFrame + sFrameTime;

    if (sHasWaited && gFrame - last > pause)
    {
        pause = gFrame - last < pause * 2 ? pause * 2 : PAUSE_LEAST;
        last = gFrame;
        leavesOut = true;
    }
    sHasWaited = false;
    return leavesOut;
}

static u32 show_frame(const u16 *pixels)
{
    Uint64 now;

    report_pause();
    gFrame++;
    if (sOutDir != NULL)
    {
        if (sTestWidth != 0 && pixels != NULL && play_captures())
        {
            char path[1100];

            snprintf(path, sizeof(path), "%s/w%06u.bmp", sOutDir, gFrame);
            window_show(pixels);
            window_save(path);
        }
        return play_frame(pixels);
    }
    if (pixels == NULL)
        return report_keys(controls_read(), false);

    if (!leaves_out_picture() && !show_motion(pixels))
        show_picture(pixels);
    report_time(TIME_PICTURE);

    now = SDL_GetTicksNS();
    sNextFrame += sFrameTime;
    follow_screen();
    if (sNextFrame > now)
        SDL_DelayPrecise(sNextFrame - now);
    else if (now - sNextFrame > sFrameTime * 4)
        sNextFrame = now;
    report_time(TIME_WAIT);
    handle_events();
    report_time(TIME_EVENTS);
    follow_device();
    window_choose_view();
    controls_rumble(rumble_is_on());
    report_time(TIME_REST);
    return report_keys(controls_read(), true);
}

void platform_frame(const u16 *pixels)
{
    u32 keys;

    report_pause();
    report_time(TIME_GAME);
    if (save_file_is_due())
        write_save();
    else if (SDL_GetAtomicInt(&sSaverIsDone))
        finish_save();
    report_time(TIME_SAVE);
    play_sound(pixels != NULL);
    report_time(TIME_SOUND);
    keys = show_frame(pixels);
    gSkipHeld = (keys & KEY_SKIP) != 0;
    *(u16 *)(gHwIo + 0x130) = ~keys & KEYS_GAME;
}

/* The console sleeps until L, R and Select are held. */
void platform_stop(void)
{
    static const u16 black[VIEW_WIDTH_MAX * VIEW_HEIGHT_MAX];

    while ((show_frame(black) & WAKE_KEYS) != WAKE_KEYS)
        ;
}

/* ==========================================================================
 * Start
 * ========================================================================== */

static void use_settings(void)
{
    u32 width;
    u32 height;

    settings_size(SETTING_VIEW, &width, &height);
    view_set_size(width, height);
    gViewSafeArea = settings_number(SETTING_SAFE_AREA);
    gFastActions = settings_get(SETTING_FAST_ACTIONS);
    gAutosaves = settings_get(SETTING_AUTOSAVE);
    sound_set_volumes(settings_number(SETTING_MUSIC_VOLUME), settings_number(SETTING_EFFECTS_VOLUME));
    gHintsBonus = settings_get(SETTING_BONUS_HINT);
    gHelpsPlay = settings_get(SETTING_QUALITY_OF_LIFE);
    gFixesBugs = settings_get(SETTING_BUG_FIXES);
    gShowsAtOnce = settings_get(SETTING_INPUT_LAG);
    gMotionIsSmooth = settings_get(SETTING_MOTION);
    gUsesTvColours = settings_get(SETTING_COLOURS) == COLOURS_TV;
    use_sound_settings();
}

static char sSettingsPath[1100]; /* empty for tests */

static void load_settings(void)
{
    snprintf(sSettingsPath, sizeof(sSettingsPath), "%smlss.ini", SDL_GetBasePath());
    settings_load(sSettingsPath, controls_set);
    host_save_settings();
}

void host_save_settings(void)
{
    if (sSettingsPath[0] != 0)
        settings_save(sSettingsPath, controls_write);
}

bool host_has_setting(enum Setting setting)
{
    return setting != SETTING_TV && setting != SETTING_TIMER;
}

bool host_has_value(enum Setting setting, u32 value)
{
    return true;
}

void host_use_setting(enum Setting setting)
{
    use_settings();
    window_use_settings();
    change_sound();
}

/* Frames must be on time also while the computer is busy with other programs. */
static void ask_for_time(void)
{
    PROCESS_POWER_THROTTLING_STATE state = {
        .Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        .ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED,
    };

    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
}

int main(int argc, char **argv)
{
    struct RomLoadStats stats = {0};
    ULONG crashStack = 0x10000; /* for report_crash when the stack is full */
    static char romPath[1024];
    const char *savePath = NULL;
    const char *exportPath = NULL;
    char otherPath[sizeof(sSavePath)] = "";
    const u8 *rom;
    int i;

    SetThreadStackGuarantee(&crashStack);
    SetUnhandledExceptionFilter(report_crash);
    AddVectoredExceptionHandler(1, divide_fault);
    for (i = 1; i < argc && strcmp(argv[i], "--play") != 0; i++)
        ;
    if (i < argc)
        settings_use_original();
    else
        load_settings();

    for (i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--save") == 0 && i + 1 < argc)
        {
            savePath = argv[++i];
        }
        else if (strcmp(argv[i], "--export") == 0 && i + 1 < argc)
        {
            exportPath = argv[++i];
        }
        else if (strcmp(argv[i], "--set") == 0 && i + 1 < argc)
        {
            if (!settings_set(argv[++i]))
                fail("There is no such setting.");
        }
        else if (strcmp(argv[i], "--play") == 0 && i + 2 < argc)
        {
            const char *inputs = argv[++i];

            sOutDir = argv[++i];
            if (!play_load(inputs, sOutDir))
                fail("The file with the inputs can't be opened.");
        }
        else if (strcmp(argv[i], "--window") == 0 && i + 1 < argc)
        {
            sscanf(argv[++i], "%dx%d", &sTestWidth, &sTestHeight);
        }
        else
        {
            snprintf(romPath, sizeof(romPath), "%s", argv[i]);
        }
    }

    use_settings();
    rom = load_rom(romPath, sizeof(romPath));
    if (savePath != NULL)
    {
        snprintf(sSavePath, sizeof(sSavePath), "%s", savePath);
    }
    else if (sOutDir == NULL)
    {
        const char *dot = strrchr(romPath, '.');
        int length = dot != NULL ? dot - romPath : (int)strlen(romPath);

        snprintf(sSavePath, sizeof(sSavePath), "%.*s.sav", length, romPath);
        snprintf(otherPath, sizeof(otherPath), "%.*s.srm", length, romPath);
    }
    load_save(otherPath);
    if (exportPath != NULL)
    {
        export_save(exportPath);
        return 0;
    }
    if (sOutDir != NULL)
    {
        char path[1100];

        snprintf(sSavePath, sizeof(sSavePath), "%s/play.sav", sOutDir);
        snprintf(path, sizeof(path), "%s/play.pcm", sOutDir);
        sSound = fopen(path, "wb");
    }
    else
    {
        report_start();
    }

    if (!rom_data_load(rom, ROM_SIZE, &stats))
        fail("There is not enough memory.");
    if (sOutDir != NULL)
        printf("%u tables of %u bytes, %u unknown functions, %u odd pointers\n", stats.copies, stats.copiedBytes,
               stats.missingFunctions, stats.oddPointers);
    else
        open_window();
    if (sOutDir == NULL)
        ask_for_time();
    if (sTestWidth > 0 && sTestHeight > 0)
        open_test_window();

    system_run();
    return 0;
}
