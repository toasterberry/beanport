#ifndef GUARD_PLATFORM_SOUND_H
#define GUARD_PLATFORM_SOUND_H

#include "gba/types.h"

#define SOUND_FRAME_SAMPLES 0x108
#define SOUND_RATE          15768

/* The frame of samples that plays now, one byte each */
const s8 *sound_playing(u32 right);

#define SOUND_OUTPUT_RATE    (SOUND_RATE * 4)
#define SOUND_OUTPUT_SAMPLES (SOUND_FRAME_SAMPLES * 4)

/* All sound of the frame, left and right; to be called once per frame */
void sound_render(s16 (*out)[2]);

#endif /* GUARD_PLATFORM_SOUND_H */
