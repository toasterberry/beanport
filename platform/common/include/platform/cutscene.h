#ifndef GUARD_PLATFORM_CUTSCENE_H
#define GUARD_PLATFORM_CUTSCENE_H

#include "gba/types.h"

/* Faster text, and cutscenes that run at many times their speed while a key is held. */

enum TextSpeed
{
    TEXT_SPEED_ORIGINAL, /* a letter every other frame */
    TEXT_SPEED_FAST,     /* a letter every frame */
    TEXT_SPEED_INSTANT
};

extern u8 gTextSpeed; /* enum TextSpeed */

/* With faster text, holding A runs through it: it is printed at once, and each page goes on by itself. */
bool32 text_is_hurried(void);

/* Whether the page that waits for a key goes on. Called in every frame it waits. */
bool32 text_page_is_over(void);

/* Called in every frame in which the save menu only writes: with faster text, that runs fast too. */
void cutscene_saves(void);

/* The key for skipping is held. Set by the platform. */
extern bool8 gSkipHeld;

/* Whether a cutscene runs fast now. Most frames then have neither picture nor sound. */
bool32 cutscene_is_skipped(void);

/* Whether this frame is shown */
bool32 cutscene_next_frame(void);

/* After the field's scripts */
void cutscene_field_ran(void);

/* A script looks at the keys. */
void cutscene_asks_keys(void);

#endif /* GUARD_PLATFORM_CUTSCENE_H */
