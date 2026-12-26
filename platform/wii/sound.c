/* The sound output: a ring of samples that the audio hardware plays block by block at 48 kHz. Each frame's
 * sound is resampled to the time that a frame takes on the screen. */

#include <gccore.h>
#include <math.h>
#include <string.h>

#include "sound_output.h"

#define OUTPUT_RATE 48000
#define BLOCK       256 /* samples */
#define RING_BLOCKS 32
#define RING        (BLOCK * RING_BLOCKS)
#define WAITING     1600 /* samples that should be waiting in the ring */
#define STRETCH     4    /* samples that a frame can be longer or shorter to keep it so */
#define FILTER      16
#define PHASES      128
#define CUTOFF      0.7 /* of half the rate of the game's samples; just below half of OUTPUT_RATE */

static s16 sRing[RING][2] ATTRIBUTE_ALIGN(32); /* right, left */
static s16 sSilence[BLOCK][2] ATTRIBUTE_ALIGN(32);
static volatile u32 sWritten; /* samples since the start */
static volatile u32 sPlayed;
static u32 sFrameSamples;
static f32 sFilter[PHASES][FILTER];

/* The next block to play; called when the one before has started */
static void next_block(void)
{
    if (sWritten - sPlayed >= BLOCK)
    {
        AUDIO_InitDMA((u32)sRing[sPlayed % RING], sizeof(sSilence));
        sPlayed += BLOCK;
    }
    else
    {
        AUDIO_InitDMA((u32)sSilence, sizeof(sSilence));
    }
}

static void make_filter(void)
{
    u32 phase;
    u32 i;

    for (phase = 0; phase < PHASES; phase++)
    {
        f64 sum = 0;
        f64 values[FILTER];

        for (i = 0; i < FILTER; i++)
        {
            f64 x = (f64)i - FILTER / 2 + 1 - (f64)phase / PHASES;
            f64 window = 0.5 + 0.5 * cos(M_PI * x / (FILTER / 2));

            values[i] = x == 0 ? CUTOFF : sin(M_PI * CUTOFF * x) / (M_PI * x) * window;
            sum += values[i];
        }
        for (i = 0; i < FILTER; i++)
            sFilter[phase][i] = values[i] / sum;
    }
}

void sound_open(u32 framesPer1000Seconds)
{
    sFrameSamples = (OUTPUT_RATE * 1000 + framesPer1000Seconds / 2) / framesPer1000Seconds;
    make_filter();
    DCFlushRange(sSilence, sizeof(sSilence));
    AUDIO_Init(NULL);
    AUDIO_SetDSPSampleRate(AI_SAMPLERATE_48KHZ);
    AUDIO_RegisterDMACallback(next_block);
    next_block();
    AUDIO_StartDMA();
}

static void put(s32 left, s32 right)
{
    s16 *to = sRing[sWritten % RING];

    to[0] = right;
    to[1] = left;
    if (++sWritten % BLOCK == 0)
        DCFlushRange(sRing[(sWritten - BLOCK) % RING], sizeof(sSilence));
}

static s32 to_sample(f32 value)
{
    return value > 32767 ? 32767 : value < -32768 ? -32768 : (s32)value;
}

void sound_play(s16 (*samples)[2])
{
    static s16 source[FILTER + SOUND_OUTPUT_SAMPLES][2];
    s32 waiting = sWritten - sPlayed;
    s32 stretch = (WAITING - waiting) / 64;
    u32 count;
    u32 i;

    if (waiting > RING - (s32)sFrameSamples * 2)
        return;
    if (waiting < BLOCK)
        for (; waiting < WAITING; waiting++)
            put(0, 0);

    count = sFrameSamples + (stretch > STRETCH ? STRETCH : stretch < -STRETCH ? -STRETCH : stretch);
    memcpy(source[FILTER], samples, SOUND_OUTPUT_SAMPLES * sizeof(source[0]));
    for (i = 0; i < count; i++)
    {
        u32 position = i * (SOUND_OUTPUT_SAMPLES * PHASES) / count;
        const f32 *filter = sFilter[position % PHASES];
        s16(*from)[2] = &source[position / PHASES];
        f32 left = 0;
        f32 right = 0;
        u32 k;

        for (k = 0; k < FILTER; k++)
        {
            left += from[k][0] * filter[k];
            right += from[k][1] * filter[k];
        }
        put(to_sample(left), to_sample(right));
    }
    memcpy(source, source[SOUND_OUTPUT_SAMPLES], FILTER * sizeof(source[0]));
}

void sound_close(void)
{
    AUDIO_StopDMA();
    AUDIO_RegisterDMACallback(NULL);
}
