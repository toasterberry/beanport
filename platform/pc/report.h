#ifndef GUARD_PC_REPORT_H
#define GUARD_PC_REPORT_H

#include <windows.h>

#include "../host/host.h"

/* A new file in the folder "reports" next to the program, with the settings and the save file */
void report_start(void);

/* The keys the game gets now, which are also returned. isShown: the frame had a picture */
u32 report_keys(u32 keys, bool isShown);

/* Until the next report_keys the game isn't running, so that it can't hang. */
void report_pause(void);

/* Something looks wrong now, says the player. */
void report_mark(void);

void report_end(void);

LONG WINAPI report_crash(EXCEPTION_POINTERS *info);

#endif /* GUARD_PC_REPORT_H */
