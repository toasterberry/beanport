#ifndef GUARD_PLATFORM_SYSTEM_H
#define GUARD_PLATFORM_SYSTEM_H

#include "gba/types.h"

/* Runs the game, after rom_data_load. Does not return. */
void system_run(void);

/* Leaves what is being played, from platform_frame. Does not return. */
void system_go_to_title(void);

/* For title_init after a restart: the cursor goes to the game, or to Mario Bros. if that was left. */
u32 system_title_mode(void);

/* Clears all variables of the game but gResetInfo. */
void system_clear_ram(void);

extern bool8 gMarioBrosRuns;

/* The game shows its colours for the Game Boy Player, which are made for a TV. To be set before system_run. */
extern bool8 gUsesTvColours;

/* The console shows a picture one frame after the game has made it, because it draws while the game works on the next.
 * With this the picture comes at once, which makes up for the time that computers and TVs take to show it. */
extern bool8 gShowsAtOnce;

/* The platform shows more pictures than the game makes, with system_draw_between. */
extern bool8 gMotionIsSmooth;

/* Set by the platform when it has no time for the next picture: that isn't drawn, and platform_frame gets the last again. */
extern bool8 gFixesBugs; /* those of the original that a player can meet */
extern bool8 gLeavesOutPicture;

/* From platform_frame: draws the picture between the last one (0) and the present one (VIEW_STEPS). pixels: gViewWidth x
 * gViewHeight. FALSE: there is none, and pixels is as before. */
bool32 system_draw_between(u32 step, u16 *pixels);

/* Whether the controller should rumble now */
bool32 rumble_is_on(void);

/* Each platform has its own of these. */

/* Shows a picture of gViewWidth x gViewHeight colours of 15 bits, waits for its time, and puts the keys in REG_KEYINPUT.
 * NULL: a frame that is neither shown nor heard. */
void platform_frame(const u16 *pixels);

void platform_save(const u8 *data, u32 size); /* the EEPROM has changed */

#define EEPROM_SIZE 0x2000

extern u8 gHwEeprom[];

#endif /* GUARD_PLATFORM_SYSTEM_H */
