#ifndef GUARD_PLATFORM_SOUND_H
#define GUARD_PLATFORM_SOUND_H

#include "gba/types.h"

#define SOUND_FRAME_SAMPLES 0x108
#define SOUND_RATE          15768

/* The frame of samples that plays now, one byte each */
const s8 *sound_playing(u32 right);

#endif /* GUARD_PLATFORM_SOUND_H */
