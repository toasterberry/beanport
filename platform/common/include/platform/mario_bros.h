#ifndef GUARD_PLATFORM_MARIO_BROS_H
#define GUARD_PLATFORM_MARIO_BROS_H

#include "gba/types.h"

/* Mario Bros., the second program of the ROM (src/mario_bros) */

#define MARIO_BROS_FRAME_SAMPLES 176

void mario_bros_run(void);
void mario_bros_interrupt(u32 source); /* IRQ_* */
void mario_bros_clear(void *p, u32 size);

/* The frame of samples that plays now, or NULL for silence */
const s8 *mario_bros_sound_playing(u32 right);

/* Its MIXER_CHANNELS voices, or NULL */
const struct PlayedVoice *mario_bros_voices(void);

void m4a_place_players(void);

#endif /* GUARD_PLATFORM_MARIO_BROS_H */
