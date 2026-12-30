/* GameCube controller, Wii Remote held sideways or with a Nunchuk, and Classic Controller, all at the same time */

#include <gccore.h>
#include <math.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>

#include "platform/home_menu.h"
#include "../host/host.h"
#include "controls.h"

#define KEY_RIGHT_BIT 0x10
#define KEY_LEFT_BIT  0x20
#define KEY_UP_BIT    0x40
#define KEY_DOWN_BIT  0x80
#define KEYS_SHOULDER 0x300
#define PAD_PUSHED    40  /* of about 100 */
#define STICK_PUSHED  0.4 /* of 1 */

/* In the order of REG_KEYINPUT, then the key for skipping */
static const u32 sGamecube[KEY_COUNT] = {PAD_BUTTON_A,    PAD_BUTTON_B,  PAD_TRIGGER_Z,   PAD_BUTTON_START, PAD_BUTTON_RIGHT,
                                         PAD_BUTTON_LEFT, PAD_BUTTON_UP, PAD_BUTTON_DOWN, PAD_TRIGGER_R,    PAD_TRIGGER_L,
                                         PAD_BUTTON_X};
static const u32 sSideways[KEY_COUNT] = {WPAD_BUTTON_2,  WPAD_BUTTON_1,     WPAD_BUTTON_MINUS, WPAD_BUTTON_PLUS, WPAD_BUTTON_DOWN,
                                         WPAD_BUTTON_UP, WPAD_BUTTON_RIGHT, WPAD_BUTTON_LEFT,  WPAD_BUTTON_A,    WPAD_BUTTON_B};
static const u32 sNunchuk[KEY_COUNT] = {
    WPAD_BUTTON_A,    WPAD_BUTTON_B,  WPAD_BUTTON_MINUS, WPAD_BUTTON_PLUS,        WPAD_BUTTON_RIGHT,
    WPAD_BUTTON_LEFT, WPAD_BUTTON_UP, WPAD_BUTTON_DOWN,  WPAD_NUNCHUK_BUTTON_Z, WPAD_NUNCHUK_BUTTON_C,
    WPAD_BUTTON_1};
static const u32 sClassic[KEY_COUNT] = {
    WPAD_CLASSIC_BUTTON_A,     WPAD_CLASSIC_BUTTON_B,    WPAD_CLASSIC_BUTTON_MINUS, WPAD_CLASSIC_BUTTON_PLUS,
    WPAD_CLASSIC_BUTTON_RIGHT, WPAD_CLASSIC_BUTTON_LEFT, WPAD_CLASSIC_BUTTON_UP,    WPAD_CLASSIC_BUTTON_DOWN,
    WPAD_CLASSIC_BUTTON_FULL_R, WPAD_CLASSIC_BUTTON_FULL_L, WPAD_CLASSIC_BUTTON_X};

static bool sUsesPad; /* the one used last rumbles */
static volatile bool sLeaves;
static volatile bool sTurnsOff;

static u32 find_keys(u32 held, const u32 *buttons)
{
    u32 keys = 0;
    u32 i;

    for (i = 0; i < KEY_COUNT; i++)
        if (held & buttons[i])
            keys |= 1 << i;
    return keys;
}

static u32 find_directions(f32 x, f32 y, f32 pushed)
{
    return (x > pushed ? KEY_RIGHT_BIT : x < -pushed ? KEY_LEFT_BIT : 0) |
           (y > pushed ? KEY_UP_BIT : y < -pushed ? KEY_DOWN_BIT : 0);
}

static u32 read_stick(const joystick_t *stick)
{
    f32 angle = stick->ang * M_PI / 180;

    return find_directions(stick->mag * sinf(angle), stick->mag * cosf(angle), STICK_PUSHED);
}

static u32 read_remote(void)
{
    u32 held = WPAD_ButtonsHeld(0);
    expansion_t expansion;
    u32 type;
    u32 keys;
    u32 home;

    if (WPAD_Probe(0, &type) != WPAD_ERR_NONE)
        return 0;

    WPAD_Expansion(0, &expansion);
    home = held & WPAD_BUTTON_HOME || (type == WPAD_EXP_CLASSIC && held & WPAD_CLASSIC_BUTTON_HOME) ? KEY_HOME : 0;
    if (type == WPAD_EXP_NUNCHUK)
        return home | find_keys(held, sNunchuk) | read_stick(&expansion.nunchuk.js);

    keys = find_keys(held, sSideways);
    if ((keys & KEYS_SHOULDER) == KEYS_SHOULDER) /* it has no button left */
        keys |= KEY_SKIP;
    if (type == WPAD_EXP_CLASSIC)
        keys |= find_keys(held, sClassic) | read_stick(&expansion.classic.ljs);
    return home | keys;
}

static void leave(u32 irq, void *context)
{
    sLeaves = true;
}

static void turn_off(void)
{
    sTurnsOff = true;
}

static void turn_off_by_remote(s32 channel)
{
    sTurnsOff = true;
}

static void end(void)
{
    if (sTurnsOff)
        SYS_ResetSystem(SYS_POWEROFF, 0, 0);
}

void controls_open(void)
{
    atexit(end);
    PAD_Init();
    WPAD_Init();
    SYS_SetResetCallback(leave);
    SYS_SetPowerCallback(turn_off);
    WPAD_SetPowerButtonCallback(turn_off_by_remote);
}

u32 controls_read(void)
{
    u32 pad;
    u32 remote;

    PAD_ScanPads();
    WPAD_ScanPads();
    pad = find_keys(PAD_ButtonsHeld(0), sGamecube) | find_directions(PAD_StickX(0), PAD_StickY(0), PAD_PUSHED);
    if (PAD_ButtonsHeld(0) & PAD_BUTTON_Y)
        pad |= KEY_HOME;
    remote = read_remote();
    if (pad != 0 || remote != 0)
        sUsesPad = pad != 0;
    if (sTurnsOff || sLeaves)
        exit(0);
    return pad | remote;
}

void controls_rumble(bool isOn)
{
    static bool wasOn;

    if (isOn == wasOn)
        return;
    wasOn = isOn;
    PAD_ControlMotor(0, isOn && sUsesPad ? PAD_MOTOR_RUMBLE : PAD_MOTOR_STOP);
    WPAD_Rumble(0, isOn && !sUsesPad);
}
