/* Enhanced mixing: the voices of the mixers of the game and of Mario Bros., each played straight at the output
 * rate. The original mixers still run and say where each voice is at the start of a frame. */

#include "global.h"
#include "platform/sound.h"

double sin(double x);
double cos(double x);
double floor(double x);

#define PHASE_BITS  8
#define PHASES      (1 << PHASE_BITS)
#define COEF_BITS   14
#define TAPS_MAX    4
#define RAMP_PART   4  /* a volume changes within this part of a frame */
#define ENDING_PART 12 /* the same for a voice that is cut off */
#define GAIN_BITS   8
#define PI          3.14159265358979323846

struct Channel
{
    struct PlayedVoice voice;
    u64 position; /* 32 bits of fraction */
    s32 gains[2];
    bool8 looped;
};

static struct Channel sChannels[SOUND_VOICES_MAX];
static struct Channel sEnding[SOUND_VOICES_MAX]; /* fade out where another sound took their place */
static s16 sCoefs[PHASES][TAPS_MAX];
static u32 sTaps;

void sound_enhanced_init(u32 interpolation)
{
    static const u8 taps[] = {1, 2, TAPS_MAX};
    u32 phase;
    u32 i;

    sTaps = taps[interpolation];
    if (sTaps < TAPS_MAX)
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
    return index < 0 ? 0 : (s8)(voice->data[index] ^ voice->silence);
}

/* 16 bits */
static s32 read_sample(const struct Channel *channel)
{
    s32 index = channel->position >> 32;
    u32 fraction = (u32)channel->position;
    u32 taps = sTaps == 1 && channel->voice.linear ? 2 : sTaps;
    const s16 *coefs;
    s32 sum;
    u32 i;

    if (taps == 1)
        return sample_at(channel, index) * 256;

    if (taps == 2)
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

static void mix_channel(struct Channel *channel, const u16 *targets, s32 ramp, u64 step, s32 (*mix)[2],
                        u32 count)
{
    struct PlayedVoice *voice = &channel->voice;
    u64 end = (u64)voice->length << 32;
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
}

/* What the game's mixer has played since the last frame */
static void take_voices(const struct PlayedVoice *voices, u32 voiceCount)
{
    static const struct PlayedVoice off;
    u32 i;

    for (i = 0; i < SOUND_VOICES_MAX; i++)
    {
        const struct PlayedVoice *voice = i < voiceCount ? &voices[i] : &off;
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
        channel->position = voice->position;
    }
}

void sound_enhanced_mix(s32 (*mix)[2], u32 count, const struct PlayedVoice *voices, u32 voiceCount, u32 frameSamples)
{
    static const u16 nothing[2];
    u32 i;

    if (voices != NULL)
        take_voices(voices, voiceCount);

    for (i = 0; i < SOUND_VOICES_MAX; i++)
    {
        struct PlayedVoice *voice = &sChannels[i].voice;
        struct PlayedVoice *ending = &sEnding[i].voice;

        if (voice->on)
            mix_channel(&sChannels[i], voice->volumes, count / RAMP_PART, voice->step * frameSamples / count, mix, count);
        if (ending->on)
            mix_channel(&sEnding[i], nothing, count / ENDING_PART, ending->step * frameSamples / count, mix, count);
        ending->on = FALSE;
    }
}
