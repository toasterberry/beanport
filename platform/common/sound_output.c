/* The four Game Boy channels, and all sound of a frame put together as the GBA does. The game writes their
 * registers at most once per frame. */

#include "global.h"
#include "platform/cutscene.h"
#include "platform/mario_bros.h"
#include "platform/sound.h"
#include "platform/system.h"

#define OVERSAMPLING 4 /* steps of the channels per sample in the original mixing */
#define LEVEL_PARTS  16
#define RESTART      0x8000
#define TIMED        0x4000 /* the length counts */
#define CLOCK_NOISE  524288
#define FRAME_CYCLES 280896
#define CYCLE_BITS   24 /* cycles in a second */
#define NOISE_NARROW 8 /* 7 bits instead of 15 */
#define NOISE_BITS   28 /* fraction of the noise's clock */
#define FULL_VOLUME  0x8000
#define FADES        94 /* a second */
#define STRETCH_PART 30000 /* of the rate, in samples a frame: a thousandth or two */

enum
{
    SQUARE_1,
    SQUARE_2,
    WAVE,
    NOISE,
    CHANNEL_COUNT
};

struct CgbSound
{
    bool8 on;
    u8 level; /* 0-15 */
    u8 envelope;
    u32 envelopeSteps; /* since the level changed */
    u32 stepsLeft;     /* until the length is over */
    u32 phase;         /* one period of the wave is 2^32; of the noise's clock 2^NOISE_BITS */
    u32 noise;
};

static struct CgbSound sChannels[CHANNEL_COUNT];
static u32 sSweepSteps;
static s32 sLevels[CHANNEL_COUNT][2]; /* what the enhanced mixing has of each, left and right */

static bool8 sEnhanced;
static u32 sRate = SOUND_OUTPUT_RATE;
static u32 sSampleSteps = OVERSAMPLING;
static u32 sStepRate = SOUND_OUTPUT_RATE * OVERSAMPLING;
static s32 sStretch;
static u32 sFrameCycles = FRAME_CYCLES;

static const u8 sDuties[4] = {0x01, 0x03, 0x0F, 0xFC};

/* length: the register with the length in its low bits; lengths is 0x40, or 0x100 for the wave channel. A new
 * length is taken over once. */
static void start_channel(struct CgbSound *channel, vu16 *frequency, u32 envelope, vu8 *length, u32 lengths)
{
    if ((*length & (lengths - 1)) || channel->stepsLeft == 0)
        channel->stepsLeft = (lengths - (*length & (lengths - 1))) * (sStepRate / 256);
    *length &= ~(lengths - 1);

    if (!(*frequency & RESTART))
        return;

    *frequency &= ~RESTART;
    channel->on = TRUE;
    channel->level = envelope >> 4;
    channel->envelope = envelope;
    channel->envelopeSteps = 0;
    channel->noise = 0x7FFF;
}

static void step_envelope(struct CgbSound *channel)
{
    u32 period = channel->envelope & 7;

    if (period == 0 || ++channel->envelopeSteps < period * (sStepRate / 64))
        return;

    channel->envelopeSteps = 0;
    if (channel->envelope & 8)
    {
        if (channel->level < 15)
            channel->level++;
    }
    else if (channel->level > 0)
    {
        channel->level--;
    }
}

/* The sweep of the first channel: its pitch rises or falls 128 times a second at most. */
static void step_sweep(struct CgbSound *channel)
{
    u32 sweep = REG_NR10;
    u32 period = sweep >> 4 & 7;
    u32 shift = sweep & 7;
    u32 frequency = REG_SOUND1CNT_X & 0x7FF;

    if (period == 0 || shift == 0 || ++sSweepSteps < period * (sStepRate / 128))
        return;

    sSweepSteps = 0;
    frequency += sweep & 8 ? -(frequency >> shift) : frequency >> shift;
    if (frequency > 0x7FF)
        channel->on = FALSE;
    else
        REG_SOUND1CNT_X = (REG_SOUND1CNT_X & ~0x7FF) | frequency;
}

static void count_length(struct CgbSound *channel, u32 control)
{
    if ((control & TIMED) && channel->stepsLeft != 0 && --channel->stepsLeft == 0)
        channel->on = FALSE;
}

static u32 period_step(u32 frequency, u32 clock)
{
    u32 step = ((u64)clock << 32) / sStepRate / (0x800 - (frequency & 0x7FF));

    return sEnhanced && step >> 31 ? 0 : step; /* higher than the output can be */
}

static s32 square_value(const struct CgbSound *channel, u32 duty)
{
    return sDuties[duty] >> (channel->phase >> 29) & 1 ? channel->level : -channel->level;
}

static s32 wave_value(const struct CgbSound *channel, u32 volume)
{
    u32 index = channel->phase >> 27;
    u32 sample = ((vu8 *)REG_ADDR_WAVE_RAM)[index >> 1];
    u32 highest = 15;

    sample = index & 1 ? sample & 0xF : sample >> 4;

    if (volume & 0x80)
    {
        sample = sample * 3 / 4;
        highest = 11;
    }
    else
    {
        volume = volume >> 5 & 3;
        if (volume == 0)
            return 0;
        sample >>= volume - 1;
        highest >>= volume - 1;
    }
    return (s32)(sample * 2) - (s32)highest;
}

static void next_noise(struct CgbSound *channel, u32 control)
{
    u32 bit = (channel->noise ^ channel->noise >> 1) & 1;

    channel->noise = channel->noise >> 1 | bit << 14;
    if (control & NOISE_NARROW)
        channel->noise = (channel->noise & ~0x40) | bit << 6;
}

static s32 channel_value(u32 number)
{
    const struct CgbSound *channel = &sChannels[number];

    if (!channel->on)
        return 0;
    switch (number)
    {
    case SQUARE_1:
        return square_value(channel, REG_NR11 >> 6);
    case SQUARE_2:
        return square_value(channel, REG_NR21 >> 6);
    case WAVE:
        return wave_value(channel, REG_NR32);
    default:
        return channel->noise & 1 ? -channel->level : channel->level;
    }
}

/* Puts the level of a channel into the enhanced mixing, if it has changed. */
static void take_level(u32 number, u32 time, s32 value, const s32 *gains)
{
    s32 left = value * gains[0] / LEVEL_PARTS;
    s32 right = value * gains[1] / LEVEL_PARTS;

    if (left == sLevels[number][0] && right == sLevels[number][1])
        return;
    sound_edges_add(time, left - sLevels[number][0], right - sLevels[number][1]);
    sLevels[number][0] = left;
    sLevels[number][1] = right;
}

/* Noise that changes more than once in two samples: the mean of each sample is enough. */
static void step_fast_noise(struct CgbSound *channel, u32 step, u32 time, const s32 *gains)
{
    s32 sum = 0;
    s32 count = 0;

    for (channel->phase = (channel->phase & ((1 << NOISE_BITS) - 1)) + step; channel->phase >= 1 << NOISE_BITS;
         channel->phase -= 1 << NOISE_BITS)
    {
        next_noise(channel, REG_NR43);
        sum += channel_value(NOISE);
        count++;
    }
    if (count != 0)
        take_level(NOISE, time, sum * LEVEL_PARTS / count, gains);
}

/* Moves a channel on by a step. gains: for the enhanced mixing, which gets every change at its time, or NULL */
static void step_channel(u32 number, u32 step, u32 time, const s32 *gains)
{
    struct CgbSound *channel = &sChannels[number];
    u32 part = 1 << (number == NOISE ? NOISE_BITS : number == WAVE ? 27 : 29);
    u32 from = channel->phase;
    u32 way;

    if (channel->on && number != WAVE)
        step_envelope(channel);
    if (channel->on && gains != NULL && number == NOISE && step > part / 2)
    {
        step_fast_noise(channel, step, time, gains);
        return;
    }
    if (gains != NULL)
        take_level(number, time, channel_value(number) * LEVEL_PARTS, gains);
    if (!channel->on)
        return;

    if (gains != NULL || number == NOISE)
        for (way = part - (from & (part - 1)); way <= step; way += part)
        {
            channel->phase = from + way;
            if (number == NOISE)
                next_noise(channel, REG_NR43);
            if (gains != NULL)
                take_level(number, time + (way >> 8) * SOUND_EDGE_PLACES / ((step >> 8) + 1),
                           channel_value(number) * LEVEL_PARTS, gains);
        }
    channel->phase = from + step;
}

static u32 noise_clock_step(u32 control)
{
    u32 divisor = control & 7;
    u32 shift = control >> 4;
    u32 clock = divisor == 0 ? CLOCK_NOISE * 2 : CLOCK_NOISE / divisor;

    return shift >= 14 ? 0 : (u32)(((u64)clock << NOISE_BITS) / sStepRate >> (shift + 1));
}

static s32 clamp_sample(s32 sample)
{
    return sample < -0x8000 ? -0x8000 : sample > 0x7FFF ? 0x7FFF : sample;
}

u32 sound_set_mixing(u32 mixing, u32 interpolation, u32 rate)
{
    sEnhanced = mixing == SOUND_ENHANCED;
    sRate = sEnhanced ? rate : SOUND_OUTPUT_RATE;
    sSampleSteps = sEnhanced ? 1 : OVERSAMPLING;
    sStepRate = sRate * sSampleSteps;
    sound_enhanced_init(interpolation);
    sound_edges_init();
    CpuFill32(0, sLevels, sizeof(sLevels));
    return sRate;
}

void sound_stretch(s32 direction)
{
    sStretch = direction;
}

void sound_set_frame_time(u32 nanoseconds)
{
    sFrameCycles = (((u64)nanoseconds << CYCLE_BITS) + 500000000) / 1000000000;
}

static u32 count_samples(void)
{
    static u32 rest;
    static u32 originalRest;
    s32 stretch = sStretch * (s32)(sRate / STRETCH_PART);
    u64 cycles;

    if (!sEnhanced)
    {
        cycles = SOUND_OUTPUT_SAMPLES * sFrameCycles + originalRest;
        originalRest = cycles % FRAME_CYCLES;
        return cycles / FRAME_CYCLES + stretch;
    }

    cycles = (u64)sRate * sFrameCycles + rest;
    rest = cycles & ((1 << CYCLE_BITS) - 1);
    return (cycles >> CYCLE_BITS) + stretch;
}

/* Silent while a cutscene is skipped */
static void fade(s16 (*out)[2], u32 count)
{
    static u32 volume = FULL_VOLUME;
    bool32 silent = cutscene_is_skipped();
    u32 step = FULL_VOLUME * FADES / sRate;
    u32 i;

    if (!silent && volume == FULL_VOLUME)
        return;

    for (i = 0; i < count; i++)
    {
        if (silent)
            volume -= volume < step ? volume : step;
        else
            volume += FULL_VOLUME - volume < step ? FULL_VOLUME - volume : step;
        out[i][0] = out[i][0] * (s32)volume / FULL_VOLUME;
        out[i][1] = out[i][1] * (s32)volume / FULL_VOLUME;
    }
}

u32 sound_render(s16 (*out)[2])
{
    static s32 mix[SOUND_SAMPLES_MAX][2];
    static s32 cgb[SOUND_SAMPLES_MAX][2]; /* in 24 bits, like mix */
    const s8 *samples[2];
    u32 count = count_samples();
    u32 frameSamples = gMarioBrosRuns ? MARIO_BROS_FRAME_SAMPLES : SOUND_FRAME_SAMPLES;
    u32 sides = REG_NR51;
    s32 volumes[2] = {(REG_NR50 >> 4 & 7) + 1, (REG_NR50 & 7) + 1};
    u32 shift = 2 - (REG_SOUNDCNT_H & 3);
    u32 steps[CHANNEL_COUNT];
    s32 gains[CHANNEL_COUNT][2];
    u32 i;
    u32 k;

    for (i = 0; i < 2; i++)
    {
        samples[i] = gMarioBrosRuns ? mario_bros_sound_playing(i) : sound_playing(i);
        if (!(REG_SOUNDCNT_H & 0x3300))
            samples[i] = NULL;
    }

    if (sEnhanced)
    {
        for (i = 0; i < count; i++)
            mix[i][0] = mix[i][1] = 0;
        if (gMarioBrosRuns)
            sound_enhanced_mix(mix, count, mario_bros_voices(), SOUND_VOICES_MAX, frameSamples);
        else
            sound_enhanced_mix(mix, count, sound_take_voices(), SOUND_VOICE_COUNT, frameSamples);
    }

    steps[SQUARE_1] = period_step(REG_SOUND1CNT_X, 131072);
    steps[SQUARE_2] = period_step(REG_SOUND2CNT_H, 131072);
    steps[WAVE] = period_step(REG_SOUND3CNT_X, 65536);
    steps[NOISE] = noise_clock_step(REG_NR43);
    if (REG_SOUND1CNT_X & RESTART)
        sSweepSteps = 0;
    start_channel(&sChannels[SQUARE_1], &REG_SOUND1CNT_X, REG_NR12, &REG_NR11, 0x40);
    start_channel(&sChannels[SQUARE_2], &REG_SOUND2CNT_H, REG_NR22, &REG_NR21, 0x40);
    start_channel(&sChannels[WAVE], &REG_SOUND3CNT_X, 0, &REG_NR31, 0x100);
    start_channel(&sChannels[NOISE], &REG_SOUND4CNT_H, REG_NR42, &REG_NR41, 0x40);

    if (!(REG_NR12 & 0xF8))
        sChannels[SQUARE_1].on = FALSE;
    if (!(REG_NR22 & 0xF8))
        sChannels[SQUARE_2].on = FALSE;
    if (!(REG_NR30 & 0x80))
        sChannels[WAVE].on = FALSE;
    if (!(REG_NR42 & 0xF8))
        sChannels[NOISE].on = FALSE;

    for (i = 0; i < CHANNEL_COUNT; i++)
    {
        s32 gain = sound_player_gain(gMarioBrosRuns ? 0 : gCgbPlayers[i]);

        gains[i][0] = sides >> (i + 4) & 1 ? gain : 0;
        gains[i][1] = sides >> i & 1 ? gain : 0;
        for (k = 0; k < 2 && sEnhanced; k++)
            gains[i][k] = gains[i][k] * volumes[k] >> (shift + 1);
    }

    for (i = 0; i < count; i++)
    {
        s32 sums[2] = {0, 0};

        for (k = 0; k < sSampleSteps; k++)
        {
            u32 c;

            if (sChannels[SQUARE_1].on)
            {
                step_sweep(&sChannels[SQUARE_1]);
                steps[SQUARE_1] = period_step(REG_SOUND1CNT_X, 131072);
            }
            count_length(&sChannels[SQUARE_1], REG_SOUND1CNT_X);
            count_length(&sChannels[SQUARE_2], REG_SOUND2CNT_H);
            count_length(&sChannels[WAVE], REG_SOUND3CNT_X);
            count_length(&sChannels[NOISE], REG_SOUND4CNT_H);

            for (c = 0; c < CHANNEL_COUNT; c++)
            {
                s32 value;

                step_channel(c, steps[c], i * SOUND_EDGE_PLACES, sEnhanced ? gains[c] : NULL);
                if (sEnhanced)
                    continue;
                value = channel_value(c);
                sums[0] += value * gains[c][0];
                sums[1] += value * gains[c][1];
            }
        }

        /* a channel reaches a quarter of what the samples can */
        for (k = 0; k < 2 && !sEnhanced; k++)
            cgb[i][k] = sums[k] * volumes[k] * (64 / OVERSAMPLING) / (SOUND_GAIN_FULL << shift) * 256;
    }
    if (sEnhanced)
        sound_edges_take(cgb, count);

    for (i = 0; i < count; i++)
    {
        for (k = 0; k < 2; k++)
        {
            s32 sample = 0;

            if (samples[k] != NULL)
                sample = sEnhanced ? mix[i][k] : samples[k][i * frameSamples / count] * 0x10000;
            if (gMarioBrosRuns)
                sample = sample / SOUND_GAIN_FULL * sound_player_gain(0);
            out[i][k] = clamp_sample((sample + cgb[i][k]) >> 8);
        }
    }
    fade(out, count);
    return count;
}
