#ifndef GUARD_WII_SOUND_OUTPUT_H
#define GUARD_WII_SOUND_OUTPUT_H

#include <gctypes.h>

#include "platform/sound.h"

void sound_open(u32 framesPer1000Seconds);

/* The rate of the samples for sound_play; before sound_open too */
void sound_set_source(u32 rate);

void sound_play(s16 (*samples)[2], u32 sampleCount); /* once per frame */
void sound_close(void);

#endif /* GUARD_WII_SOUND_OUTPUT_H */
