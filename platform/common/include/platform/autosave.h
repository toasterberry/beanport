#ifndef GUARD_PLATFORM_AUTOSAVE_H
#define GUARD_PLATFORM_AUTOSAVE_H

#include "gba/types.h"

struct Room;

/* Saves into the slot that is played, once in each room and after a battle, as soon as nothing is going on */
extern bool8 gAutosaves;

/* In each frame of a room */
void autosave_update(struct Room *room);

#endif /* GUARD_PLATFORM_AUTOSAVE_H */
