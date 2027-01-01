#include <ctype.h>
#include <string.h>

#include "../host/host.h"
#include "controls.h"

#define INPUTS_MAX      4 /* for one key */
#define STICK_THRESHOLD 16000
#define RUMBLE_STRENGTH 0x8000
#define RUMBLE_MS       100 /* longer than a frame, so that it doesn't stop in between */

enum InputKind
{
    INPUT_NONE,
    INPUT_BUTTON,
    INPUT_AXIS_UP, /* towards positive values */
    INPUT_AXIS_DOWN
};

struct PadInput
{
    u8 kind; /* enum InputKind */
    u8 number;
};

struct PadName
{
    const char *name;
    struct PadInput input;
};

/* In the order of REG_KEYINPUT, then the one that skips cutscenes */
static const char *const sKeyNames[KEY_COUNT] = {"a", "b", "select", "start", "right", "left", "up", "down", "r", "l", "skip"};

static const char *const sStandardKeys[KEY_COUNT] = {
    "X", "Z", "Right Shift", "Return", "Right", "Left", "Up", "Down", "S", "A", "Tab",
};
static const char *const sStandardPad[KEY_COUNT] = {
    "east",
    "south",
    "back",
    "start",
    "dpad-right or stick-right",
    "dpad-left or stick-left",
    "dpad-up or stick-up",
    "dpad-down or stick-down",
    "right-shoulder or right-trigger",
    "left-shoulder or left-trigger",
    "west",
};

static const struct PadName sPadNames[] = {
    {"south", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_SOUTH}},
    {"east", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_EAST}},
    {"west", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_WEST}},
    {"north", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_NORTH}},
    {"back", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_BACK}},
    {"start", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_START}},
    {"dpad-up", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_DPAD_UP}},
    {"dpad-down", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_DPAD_DOWN}},
    {"dpad-left", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_DPAD_LEFT}},
    {"dpad-right", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}},
    {"left-shoulder", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}},
    {"right-shoulder", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}},
    {"left-stick", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_LEFT_STICK}},
    {"right-stick", {INPUT_BUTTON, SDL_GAMEPAD_BUTTON_RIGHT_STICK}},
    {"left-trigger", {INPUT_AXIS_UP, SDL_GAMEPAD_AXIS_LEFT_TRIGGER}},
    {"right-trigger", {INPUT_AXIS_UP, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}},
    {"stick-right", {INPUT_AXIS_UP, SDL_GAMEPAD_AXIS_LEFTX}},
    {"stick-left", {INPUT_AXIS_DOWN, SDL_GAMEPAD_AXIS_LEFTX}},
    {"stick-down", {INPUT_AXIS_UP, SDL_GAMEPAD_AXIS_LEFTY}},
    {"stick-up", {INPUT_AXIS_DOWN, SDL_GAMEPAD_AXIS_LEFTY}},
};

static SDL_Scancode sKeys[KEY_COUNT][INPUTS_MAX];
static struct PadInput sPad[KEY_COUNT][INPUTS_MAX];
static bool sReady;

static SDL_Thread *sPadThread;
static SDL_AtomicInt sPadEnds;
static SDL_AtomicInt sPadKeys; /* those that are held */
static SDL_AtomicInt sRumbles;
static SDL_Gamepad *sGamepad; /* only for that thread, as is all of SDL's about gamepads */

static struct PadInput pad_input(const char *name)
{
    struct PadInput none = {INPUT_NONE};
    size_t i;

    for (i = 0; i < SDL_arraysize(sPadNames); i++)
        if (SDL_strcasecmp(name, sPadNames[i].name) == 0)
            return sPadNames[i].input;
    return none;
}

/* Several names, with " or " in between. Unknown ones are left out. */
static void set_inputs(int key, bool isPad, const char *names)
{
    char text[256];
    char *name = text;
    int count = 0;

    SDL_strlcpy(text, names, sizeof(text));
    if (isPad)
        memset(sPad[key], 0, sizeof(sPad[key]));
    else
        memset(sKeys[key], 0, sizeof(sKeys[key]));

    while (name != NULL && count < INPUTS_MAX)
    {
        char *next = strstr(name, " or ");

        if (next != NULL)
        {
            *next = 0;
            next += 4;
        }
        if (isPad)
        {
            sPad[key][count] = pad_input(name);
            count += sPad[key][count].kind != INPUT_NONE;
        }
        else
        {
            sKeys[key][count] = SDL_GetScancodeFromName(name);
            count += sKeys[key][count] != SDL_SCANCODE_UNKNOWN;
        }
        name = next;
    }
}

static void set_standard(void)
{
    int i;

    if (sReady)
        return;

    sReady = true;
    for (i = 0; i < KEY_COUNT; i++)
    {
        set_inputs(i, false, sStandardKeys[i]);
        set_inputs(i, true, sStandardPad[i]);
    }
}

void controls_set(const char *text)
{
    char name[16];
    char value[256] = "";
    size_t length;
    int i;

    set_standard();
    if (sscanf(text, " %15[^= \t] = %255[^\r\n]", name, value) < 1)
        return;

    for (length = strlen(value); length > 0 && isspace((unsigned char)value[length - 1]); length--)
        value[length - 1] = 0;

    for (i = 0; i < KEY_COUNT; i++)
        if (strlen(name) > 4 && strcmp(name + 4, sKeyNames[i]) == 0)
        {
            if (strncmp(name, "key_", 4) == 0)
                set_inputs(i, false, value);
            else if (strncmp(name, "pad_", 4) == 0)
                set_inputs(i, true, value);
        }
}

static const char *pad_name(struct PadInput input)
{
    size_t i;

    for (i = 0; i < SDL_arraysize(sPadNames); i++)
        if (sPadNames[i].input.kind == input.kind && sPadNames[i].input.number == input.number)
            return sPadNames[i].name;
    return "";
}

void controls_write(FILE *file)
{
    size_t n;
    int i;
    int k;

    set_standard();
    fprintf(file, "\n# Several keys: \"X or Space\"\n");
    for (i = 0; i < KEY_COUNT; i++)
    {
        fprintf(file, "key_%s = ", sKeyNames[i]);
        for (k = 0; k < INPUTS_MAX && sKeys[i][k] != SDL_SCANCODE_UNKNOWN; k++)
            fprintf(file, "%s%s", k > 0 ? " or " : "", SDL_GetScancodeName(sKeys[i][k]));
        fprintf(file, "\n");
    }

    fprintf(file, "\n#");
    for (n = 0; n < SDL_arraysize(sPadNames); n++)
        fprintf(file, " %s", sPadNames[n].name);
    fprintf(file, "\n");
    for (i = 0; i < KEY_COUNT; i++)
    {
        fprintf(file, "pad_%s = ", sKeyNames[i]);
        for (k = 0; k < INPUTS_MAX && sPad[i][k].kind != INPUT_NONE; k++)
            fprintf(file, "%s%s", k > 0 ? " or " : "", pad_name(sPad[i][k]));
        fprintf(file, "\n");
    }
}

static SDL_Gamepad *open_first_gamepad(void)
{
    int count;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    SDL_Gamepad *gamepad = ids != NULL && count > 0 ? SDL_OpenGamepad(ids[0]) : NULL;

    SDL_free(ids);
    return gamepad;
}

static bool pad_is_held(struct PadInput input)
{
    switch (input.kind)
    {
    case INPUT_BUTTON:
        return SDL_GetGamepadButton(sGamepad, input.number);
    case INPUT_AXIS_UP:
        return SDL_GetGamepadAxis(sGamepad, input.number) > STICK_THRESHOLD;
    case INPUT_AXIS_DOWN:
        return SDL_GetGamepadAxis(sGamepad, input.number) < -STICK_THRESHOLD;
    default:
        return false;
    }
}

static u32 read_pad(void)
{
    u32 keys = 0;
    int i;
    int k;

    for (i = 0; i < KEY_COUNT; i++)
        for (k = 0; k < INPUTS_MAX; k++)
            if (pad_is_held(sPad[i][k]))
                keys |= 1 << i;

    return keys;
}

static void rumble(bool on)
{
    static bool sWasOn;

    if (on || sWasOn)
        SDL_RumbleGamepad(sGamepad, on ? RUMBLE_STRENGTH : 0, on ? RUMBLE_STRENGTH : 0, on ? RUMBLE_MS : 0);
    sWasOn = on;
}

static int SDLCALL pad_thread(void *unused)
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        return 0;

    SDL_SetGamepadEventsEnabled(false);
    SDL_SetJoystickEventsEnabled(false);
    while (!SDL_GetAtomicInt(&sPadEnds))
    {
        SDL_UpdateGamepads();
        if (sGamepad != NULL && !SDL_GamepadConnected(sGamepad))
        {
            SDL_CloseGamepad(sGamepad);
            sGamepad = NULL;
        }
        if (sGamepad == NULL)
            sGamepad = open_first_gamepad();

        SDL_SetAtomicInt(&sPadKeys, sGamepad != NULL ? read_pad() : 0);
        if (sGamepad != NULL)
            rumble(SDL_GetAtomicInt(&sRumbles));
        SDL_Delay(sGamepad != NULL ? 1 : 20);
    }
    SDL_CloseGamepad(sGamepad);
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    return 0;
}

void controls_start(void)
{
    set_standard();
    SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    sPadThread = SDL_CreateThread(pad_thread, "gamepad", NULL);
}

void controls_end(void)
{
    SDL_SetAtomicInt(&sPadEnds, 1);
    SDL_WaitThread(sPadThread, NULL);
    sPadThread = NULL;
}

u32 controls_read(void)
{
    const bool *keyboard = SDL_GetKeyboardState(NULL);
    bool takesKeys = !(SDL_GetModState() & SDL_KMOD_ALT); /* Alt+Enter is not for the game */
    u32 keys = SDL_GetAtomicInt(&sPadKeys);
    int i;
    int k;

    set_standard();
    for (i = 0; i < KEY_COUNT; i++)
        for (k = 0; k < INPUTS_MAX; k++)
            if (takesKeys && sKeys[i][k] != SDL_SCANCODE_UNKNOWN && keyboard[sKeys[i][k]])
                keys |= 1 << i;

    return keys;
}

void controls_rumble(bool on)
{
    SDL_SetAtomicInt(&sRumbles, on);
}
