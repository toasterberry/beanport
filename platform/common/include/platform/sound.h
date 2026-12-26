#ifndef GUARD_PLATFORM_SOUND_H
#define GUARD_PLATFORM_SOUND_H

#include "gba/types.h"

#define SOUND_FRAME_SAMPLES 0x108
#define SOUND_RATE          15768

/* The frame of samples that plays now, one byte each */
const s8 *sound_playing(u32 right);

#define SOUND_VOICE_COUNT   8
#define SOUND_POSITION_BITS 10

/* A voice of the game's mixer at the start of a frame */
struct PlayedVoice
{
    const u8 *data; /* 0x80 is silence */
    u32 length;
    u32 loopStart;
    u32 position; /* with SOUND_POSITION_BITS of fraction */
    u32 step;     /* per sample at SOUND_RATE */
    u16 volumes[2]; /* left, right */
    bool8 on;
    bool8 started;
    bool8 loops;
};

/* The voices of the frame that plays now; NULL if the game has mixed nothing for it */
const struct PlayedVoice *sound_take_voices(void);

void sound_enhanced_init(u32 interpolation);
void sound_enhanced_mix(s32 (*mix)[2], u32 count);

enum SoundMixing
{
    SOUND_ORIGINAL,
    SOUND_ENHANCED
};

enum SoundInterpolation
{
    SOUND_NEAREST,
    SOUND_LINEAR,
    SOUND_SINC_4,
    SOUND_SINC_8
};

/* Of the original mixing, whose samples it repeats */
#define SOUND_OUTPUT_RATE    (SOUND_RATE * 4)
#define SOUND_OUTPUT_SAMPLES (SOUND_FRAME_SAMPLES * 4)

#define SOUND_SAMPLES_MAX 1700 /* a frame at 96000 Hz */

/* rate: only for the enhanced mixing. Returns the rate of what sound_render gives. */
u32 sound_set_mixing(u32 mixing, u32 interpolation, u32 rate);

/* All sound of the frame, left and right; to be called once per frame. Returns the number of samples. */
u32 sound_render(s16 (*out)[2]);

#endif /* GUARD_PLATFORM_SOUND_H */
