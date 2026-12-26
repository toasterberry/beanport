/* The PC version: a window, the keyboard or a gamepad, sound, and the save file next to the ROM.
 *
 *   mlss ROM [--save FILE] [--set NAME=VALUE]... [--play INPUTS OUT]
 *
 * --play runs without a window or a save file of its own: it takes the keys from a file for tools/emu/capture.py and
 * saves pictures at the chosen frames, the save file and the sound with them. The settings are then the original's,
 * but for those from --set; otherwise they come from mlss.ini next to the program. */

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "platform/hardware.h"
#include "platform/rom_data.h"
#include "platform/sound.h"
#include "platform/system.h"
#include "platform/view.h"
#include "../host/host.h"
#include "../host/settings.h"

#define WAKE_KEYS    0x304 /* L, R and Select */
#define FRAME_NS     16742706 /* 280896 cycles of 16.78 MHz */

static const SDL_Scancode sKeyboard[KEY_COUNT] = {SDL_SCANCODE_X, SDL_SCANCODE_Z, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_RETURN,
                                                  SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN,
                                                  SDL_SCANCODE_S, SDL_SCANCODE_A};
static const SDL_GamepadButton sButtons[KEY_COUNT] = {
    SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
    SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER};

static SDL_Window *sWindow;
static SDL_Renderer *sRenderer;
static SDL_Texture *sTexture;
static SDL_AudioStream *sAudio;
static SDL_Gamepad *sGamepad;
static Uint64 sNextFrame;
static char sSavePath[1024];

static const char *sOutDir;
static FILE *sSound; /* with --play: all sound, 16 bits in stereo */
static u32 sSoundRate;

#define WINDOW_LINES 720

static void fail(const char *text)
{
    fprintf(stderr, "%s\n", text);
    if (sOutDir == NULL)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Superstar Saga", text, sWindow);
    exit(1);
}

/* ==========================================================================
 * Files
 * ========================================================================== */

static const u8 *load_rom(const char *path)
{
    FILE *file = fopen(path, "rb");
    u8 *rom = VirtualAlloc((void *)(uintptr_t)ROM_ADDRESS, ROM_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    DWORD before;

    if (file == NULL)
        fail("The ROM can't be opened.");
    if (rom == NULL)
        fail("The memory for the ROM is not free. Please start the game again.");
    if (fread(rom, 1, ROM_SIZE, file) != ROM_SIZE || checksum(rom, ROM_SIZE) != ROM_CHECKSUM)
        fail("This is not the ROM this game needs: Mario & Luigi - Superstar Saga (Europe).");
    fclose(file);
    VirtualProtect(rom, ROM_SIZE, PAGE_READONLY, &before);
    return rom;
}

static void load_save(void)
{
    FILE *file = fopen(sSavePath, "rb");

    memset(gHwEeprom, 0xFF, EEPROM_SIZE);
    if (file != NULL)
    {
        fread(gHwEeprom, 1, EEPROM_SIZE, file);
        fclose(file);
    }
}

static bool sSaveChanged;

void platform_save(const u8 *data, u32 size)
{
    sSaveChanged = true;
}

/* Written to a new file first, so that the old one stays whole if anything goes wrong */
static void write_save(void)
{
    char path[sizeof(sSavePath) + 4];
    FILE *file;
    bool written;

    sSaveChanged = false;
    if (sSavePath[0] == 0)
        return;

    snprintf(path, sizeof(path), "%s.new", sSavePath);
    file = fopen(path, "wb");
    if (file == NULL)
        return;
    written = fwrite(gHwEeprom, 1, EEPROM_SIZE, file) == EEPROM_SIZE && fflush(file) == 0 && _commit(_fileno(file)) == 0;
    if (fclose(file) == 0 && written)
        MoveFileExA(path, sSavePath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

/* ==========================================================================
 * The window
 * ========================================================================== */

static void open_window(void)
{
    SDL_AudioSpec spec = {SDL_AUDIO_S16LE, 2, sSoundRate};
    int scale = WINDOW_LINES / gViewHeight;

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD) ||
        !SDL_CreateWindowAndRenderer("Superstar Saga", gViewWidth * scale, gViewHeight * scale, SDL_WINDOW_RESIZABLE, &sWindow, &sRenderer))
        fail(SDL_GetError());

    SDL_SetRenderLogicalPresentation(sRenderer, gViewWidth, gViewHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    sTexture = SDL_CreateTexture(sRenderer, SDL_PIXELFORMAT_XBGR1555, SDL_TEXTUREACCESS_STREAMING,
                                 gViewWidth, gViewHeight);
    SDL_SetTextureScaleMode(sTexture, SDL_SCALEMODE_NEAREST);
    sAudio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (sAudio != NULL)
        SDL_ResumeAudioStreamDevice(sAudio);
    sNextFrame = SDL_GetTicksNS();
}

static u32 read_keys(void)
{
    const bool *keyboard = SDL_GetKeyboardState(NULL);
    u32 keys = 0;
    int i;

    for (i = 0; i < KEY_COUNT; i++)
        if (keyboard[sKeyboard[i]] || (sGamepad != NULL && SDL_GetGamepadButton(sGamepad, sButtons[i])))
            keys |= 1 << i;

    return keys;
}

static void handle_events(void)
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
            if (sSaveChanged)
                write_save();
            SDL_Quit();
            exit(0);
        }
        if (event.type == SDL_EVENT_GAMEPAD_ADDED && sGamepad == NULL)
            sGamepad = SDL_OpenGamepad(event.gdevice.which);
        if (event.type == SDL_EVENT_GAMEPAD_REMOVED && sGamepad != NULL &&
            SDL_GetGamepadID(sGamepad) == event.gdevice.which)
        {
            SDL_CloseGamepad(sGamepad);
            sGamepad = NULL;
        }
    }
}

static void play_sound(void)
{
    static s16 samples[SOUND_SAMPLES_MAX][2];
    int size = sound_render(samples) * sizeof(samples[0]);

    if (sSound != NULL)
        fwrite(samples, 1, size, sSound);
    if (sAudio != NULL && SDL_GetAudioStreamQueued(sAudio) <= size * 6)
        SDL_PutAudioStreamData(sAudio, samples, size);
}

static u32 show_frame(const u16 *pixels)
{
    Uint64 now;

    gFrame++;
    if (sOutDir != NULL)
        return play_frame(pixels);

    SDL_UpdateTexture(sTexture, NULL, pixels, gViewWidth * sizeof(u16));
    SDL_RenderClear(sRenderer);
    SDL_RenderTexture(sRenderer, sTexture, NULL, NULL);
    SDL_RenderPresent(sRenderer);

    now = SDL_GetTicksNS();
    sNextFrame += FRAME_NS;
    if (sNextFrame > now)
        SDL_DelayPrecise(sNextFrame - now);
    else if (now - sNextFrame > FRAME_NS * 4)
        sNextFrame = now;
    handle_events();
    return read_keys();
}

void platform_frame(const u16 *pixels)
{
    if (sSaveChanged)
        write_save();
    play_sound();
    *(u16 *)(gHwIo + 0x130) = ~show_frame(pixels) & 0x3FF;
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

static LONG WINAPI report_crash(EXCEPTION_POINTERS *info)
{
    const EXCEPTION_RECORD *record = info->ExceptionRecord;
    const DWORD64 *stack = (const DWORD64 *)info->ContextRecord->Rsp;
    DWORD64 base = (DWORD64)GetModuleHandleA(NULL);
    int found = 0;
    int i;

    fprintf(stderr, "crash %08lX at %llx, frame %u", record->ExceptionCode, info->ContextRecord->Rip, gFrame);
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
        fprintf(stderr, ", %s %llx", record->ExceptionInformation[0] ? "writes" : "reads", record->ExceptionInformation[1]);
    fprintf(stderr, "\nstack:");
    for (i = 0; i < 2000 && found < 24 && !IsBadReadPtr(&stack[i], 8); i++)
        if (stack[i] > base && stack[i] < base + 0x400000)
        {
            fprintf(stderr, " %llx", stack[i]);
            found++;
        }
    fprintf(stderr, "\n");
    return EXCEPTION_EXECUTE_HANDLER;
}

static void use_settings(void)
{
    u32 width;
    u32 height;

    settings_size(SETTING_VIEW, &width, &height);
    view_set_size(width, height);
    sSoundRate = sound_set_mixing(settings_get(SETTING_SOUND_MIXING), settings_get(SETTING_SOUND_INTERPOLATION),
                                  settings_number(SETTING_SOUND_RATE));
}

static void load_settings(void)
{
    char path[1100];

    snprintf(path, sizeof(path), "%smlss.ini", SDL_GetBasePath());
    settings_load(path);
    settings_save(path);
}

int main(int argc, char **argv)
{
    struct RomLoadStats stats = {0};
    const char *romPath = NULL;
    const char *savePath = NULL;
    const u8 *rom;
    int i;

    SetUnhandledExceptionFilter(report_crash);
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
        else
        {
            romPath = argv[i];
        }
    }

    if (romPath == NULL)
        fail("Give the path of the ROM.");

    use_settings();
    rom = load_rom(romPath);
    if (savePath != NULL)
    {
        snprintf(sSavePath, sizeof(sSavePath), "%s", savePath);
    }
    else if (sOutDir == NULL)
    {
        const char *dot = strrchr(romPath, '.');

        snprintf(sSavePath, sizeof(sSavePath), "%.*s.sav", (int)(dot ? dot - romPath : (int)strlen(romPath)), romPath);
    }
    load_save();
    if (sOutDir != NULL)
    {
        char path[1100];

        snprintf(sSavePath, sizeof(sSavePath), "%s/play.sav", sOutDir);
        snprintf(path, sizeof(path), "%s/play.pcm", sOutDir);
        sSound = fopen(path, "wb");
    }

    if (!rom_data_load(rom, ROM_SIZE, &stats))
        fail("There is not enough memory.");
    if (sOutDir != NULL)
        printf("%u tables of %u bytes, %u unknown functions, %u odd pointers\n", stats.copies, stats.copiedBytes,
               stats.missingFunctions, stats.oddPointers);
    else
        open_window();

    system_run();
    return 0;
}
