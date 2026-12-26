#ifndef GUARD_PLATFORM_HARDWARE_H
#define GUARD_PLATFORM_HARDWARE_H

#include "gba/types.h"

#define HW_IO_SIZE    0x400
#define HW_PLTT_SIZE  0x400
#define HW_VRAM_SIZE  0x18000
#define HW_OAM_SIZE   0x400
#define HW_EWRAM_SIZE 0x40000
#define HW_IWRAM_SIZE 0x8000

extern u8 gHwIo[];
extern u8 gHwPltt[];
extern u8 gHwVram[];
extern u8 gHwOam[];
extern u8 gHwEwram[];
extern u8 gHwIwram[];

/* Outside this range nothing is on the GBA's cartridge. */
extern uptr gRomStart;
extern uptr gRomEnd;

void dma_set(u32 channel, const void *src, void *dst, u32 control);

/* Runs a channel that waits for HBlank or VBlank (DMA_START_*). */
void dma_run_waiting(u32 start);

/* Each platform has its own of these. */
void platform_stop(void); /* asleep until the wake-up keys are pressed */

#endif /* GUARD_PLATFORM_HARDWARE_H */
