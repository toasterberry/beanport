#ifndef GUARD_PLATFORM_SOUND_H
#define GUARD_PLATFORM_SOUND_H

#include "gba/types.h"

#define SOUND_FRAME_SAMPLES 0x108
#define SOUND_RATE          15768

/* The frame of samples that plays now, one byte each */
const s8 *sound_playing(u32 right);

#define SOUND_VOICE_COUNT  8
#define SOUND_VOICES_MAX   12

/* A voice of the game's mixer, or of Mario Bros.', at the start of a frame. Positions have 32 bits of fraction. */
struct PlayedVoice
{
    const u8 *data;
    u32 length;
    u32 loopStart;
    u64 position;
    u64 step;       /* per sample of the mixer */
    u16 volumes[2]; /* left, right */
    u8 silence;     /* 0x80 if the samples are unsigned */
    bool8 linear;   /* interpolated in the original too */
    bool8 on;
    bool8 started;
    bool8 loops;
};

/* music, effects: percent. For what is heard the loudness is squared. */
void sound_set_volumes(u32 music, u32 effects);

#define SOUND_GAIN_FULL 256

/* Which of the game's players (0: effects) a voice or one of the four Game Boy channels plays for */
extern u8 gVoicePlayers[SOUND_VOICE_COUNT];
extern u8 gCgbPlayers[4];

s32 sound_player_gain(u32 player);

/* The voices of the frame that plays now; NULL if the game has mixed nothing for it */
const struct PlayedVoice *sound_take_voices(void);

void sound_enhanced_init(u32 interpolation);

/* Adds a frame of count samples of 24 bits. voices may be NULL: the last ones go on. frameSamples: of the mixer */
void sound_enhanced_mix(s32 (*mix)[2], u32 count, const struct PlayedVoice *voices, u32 voiceCount, u32 frameSamples);

enum SoundMixing
{
    SOUND_ORIGINAL,
    SOUND_ENHANCED
};

enum SoundInterpolation
{
    SOUND_NEAREST,
    SOUND_LINEAR,
    SOUND_SINC
};

/* Of the original mixing, whose samples it repeats */
#define SOUND_OUTPUT_RATE    (SOUND_RATE * 4)
#define SOUND_OUTPUT_SAMPLES (SOUND_FRAME_SAMPLES * 4)

#define SOUND_RATE_MAX    384000
#define SOUND_SAMPLES_MAX 6500 /* a frame at that rate */

/* rate: only for the enhanced mixing. Returns the rate of what sound_render gives. */
u32 sound_set_mixing(u32 mixing, u32 interpolation, u32 rate);

/* -1, 0 or 1: the next frames are a little shorter, as they should be, or longer */
void sound_stretch(s32 direction);

/* How long the next frames last, for a screen that is a little faster or slower than the console */
void sound_set_frame_time(u32 nanoseconds);

#define SOUND_EDGE_PLACES 256 /* between two samples */

/* The Game Boy channels in the enhanced mixing: jumps of their levels at a time in the frame, in parts of a sample */
void sound_edges_init(void);
void sound_edges_add(u32 time, s32 left, s32 right);
void sound_edges_take(s32 (*out)[2], u32 count);

/* All sound of the frame, left and right; to be called once per frame. Returns the number of samples. */
u32 sound_render(s16 (*out)[2]);

#endif /* GUARD_PLATFORM_SOUND_H */
