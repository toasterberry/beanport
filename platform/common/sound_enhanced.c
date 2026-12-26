/* Enhanced mixing: the voices of the game's own mixer, each played straight at the output rate. The game's mixer
 * still runs and says where each voice is at the start of a frame. */

#include "global.h"
#include "platform/sound.h"

double sin(double x);
double cos(double x);
double floor(double x);

#define PHASE_BITS  8
#define PHASES      (1 << PHASE_BITS)
#define COEF_BITS   14
#define TAPS_MAX    8
#define RAMP_PART   4 /* a volume changes within this part of a frame */
#define GAIN_BITS   8
#define SILENCE     0x80
#define PI          3.14159265358979323846

struct Channel
{
    struct PlayedVoice voice;
    u64 position; /* 32 bits of fraction */
    s32 gains[2];
    bool8 looped;
};

static struct Channel sChannels[SOUND_VOICE_COUNT];
static struct Channel sEnding[SOUND_VOICE_COUNT]; /* fade out where another sound took their place */
static s16 sCoefs[PHASES][TAPS_MAX];
static u32 sTaps;

void sound_enhanced_init(u32 interpolation)
{
    static const u8 taps[] = {1, 2, 4, 8};
    u32 phase;
    u32 i;

    sTaps = taps[interpolation];
    if (sTaps < 4)
        return;

    for (phase = 0; phase < PHASES; phase++)
    {
        double values[TAPS_MAX];
        double sum = 0;

        for (i = 0; i < sTaps; i++)
        {
            double x = (double)phase / PHASES + (sTaps / 2 - 1) - i;

            values[i] = x == 0 ? 1 : sin(PI * x) / (PI * x) * (0.5 + 0.5 * cos(PI * x / (sTaps / 2)));
            sum += values[i];
        }
        for (i = 0; i < sTaps; i++)
            sCoefs[phase][i] = floor(values[i] / sum * (1 << COEF_BITS) + 0.5);
    }
}

static s32 sample_at(const struct Channel *channel, s32 index)
{
    const struct PlayedVoice *voice = &channel->voice;
    s32 length = voice->length;
    s32 loop = length - (s32)voice->loopStart;

    if (index >= length)
    {
        if (!voice->loops)
            return 0;
        index = voice->loopStart + (index - length) % loop;
    }
    else if (channel->looped && index < (s32)voice->loopStart)
    {
        index += loop;
    }
    return index < 0 ? 0 : voice->data[index] - SILENCE;
}

/* 16 bits */
static s32 read_sample(const struct Channel *channel)
{
    s32 index = channel->position >> 32;
    u32 fraction = (u32)channel->position;
    const s16 *coefs;
    s32 sum;
    u32 i;

    if (sTaps == 1)
        return (channel->voice.data[index] - SILENCE) * 256;

    if (sTaps == 2)
    {
        s32 first = sample_at(channel, index);

        return first * 256 + ((sample_at(channel, index + 1) - first) * (s32)(fraction >> 16) >> 8);
    }

    coefs = sCoefs[fraction >> (32 - PHASE_BITS)];
    sum = 0;
    for (i = 0; i < sTaps; i++)
        sum += sample_at(channel, index + (s32)i - (s32)(sTaps / 2 - 1)) * coefs[i];
    sum >>= COEF_BITS - 8;
    return sum < -0x8000 ? -0x8000 : sum > 0x7FFF ? 0x7FFF : sum;
}

static void mix_channel(struct Channel *channel, const u16 *targets, s32 (*mix)[2], u32 count)
{
    struct PlayedVoice *voice = &channel->voice;
    u64 step = ((u64)voice->step * SOUND_FRAME_SAMPLES << (32 - SOUND_POSITION_BITS)) / count;
    u64 end = (u64)voice->length << 32;
    s32 ramp = count / RAMP_PART;
    s32 changes[2];
    u32 i;
    u32 side;

    for (side = 0; side < 2; side++)
        changes[side] = ((targets[side] << GAIN_BITS) - channel->gains[side]) / ramp;

    for (i = 0; i < count; i++)
    {
        s32 sample;

        while (channel->position >= end)
        {
            if (!voice->loops)
            {
                voice->on = FALSE;
                return;
            }
            channel->position -= (u64)(voice->length - voice->loopStart) << 32;
            channel->looped = TRUE;
        }

        sample = read_sample(channel);
        for (side = 0; side < 2; side++)
        {
            if ((s32)i < ramp)
                channel->gains[side] += changes[side];
            else
                channel->gains[side] = targets[side] << GAIN_BITS;
            mix[i][side] += sample * (channel->gains[side] >> GAIN_BITS) >> 8;
        }
        channel->position += step;
    }

    if (targets[0] == 0 && targets[1] == 0 && channel->gains[0] == 0 && channel->gains[1] == 0 && channel >= sEnding &&
        channel < sEnding + SOUND_VOICE_COUNT)
        voice->on = FALSE;
}

/* What the game's mixer has played since the last frame */
static void take_voices(const struct PlayedVoice *voices)
{
    u32 i;

    for (i = 0; i < SOUND_VOICE_COUNT; i++)
    {
        const struct PlayedVoice *voice = &voices[i];
        struct Channel *channel = &sChannels[i];
        bool32 goesOn = voice->on && channel->voice.on && !voice->started && voice->data == channel->voice.data;

        if (!goesOn)
        {
            if (channel->voice.on)
                sEnding[i] = *channel;
            channel->looped = FALSE;
            channel->gains[0] = voice->volumes[0] << GAIN_BITS;
            channel->gains[1] = voice->volumes[1] << GAIN_BITS;
        }

        channel->voice = *voice;
        channel->position = (u64)voice->position << (32 - SOUND_POSITION_BITS);
    }
}

/* Adds count samples of 24 bits. */
void sound_enhanced_mix(s32 (*mix)[2], u32 count)
{
    static const u16 nothing[2];
    const struct PlayedVoice *voices = sound_take_voices();
    u32 i;

    if (voices != NULL)
        take_voices(voices);

    for (i = 0; i < SOUND_VOICE_COUNT; i++)
    {
        if (sChannels[i].voice.on)
            mix_channel(&sChannels[i], sChannels[i].voice.volumes, mix, count);
        if (sEnding[i].voice.on)
            mix_channel(&sEnding[i], nothing, mix, count);
    }
}
