#ifndef GUARD_WII_SOUND_OUTPUT_H
#define GUARD_WII_SOUND_OUTPUT_H

#include <gctypes.h>

#include "platform/sound.h"

void sound_open(u32 framesPer1000Seconds);
void sound_play(s16 (*samples)[2]); /* SOUND_OUTPUT_SAMPLES, once per frame */
void sound_close(void);

#endif /* GUARD_WII_SOUND_OUTPUT_H */
