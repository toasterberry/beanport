/* What is assembly in Mario Bros. apart from the sound driver: the start, the interrupts, and what only the link
 * cable needs. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/main.h"
#include "mario_bros/multiboot.h"
#include "platform/mario_bros.h"

void mario_bros_run(void)
{
    for (;;)
        mb_agb_main();
}

/* The slots of gIrqHandlers */
void mario_bros_interrupt(u32 source)
{
    static const u16 sSources[] = {IRQ_GAMEPAK, IRQ_VBLANK, IRQ_SERIAL, IRQ_TIMER3, IRQ_HBLANK, IRQ_VCOUNT};
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sSources); i++)
        if (sSources[i] == source && gIrqHandlerTable[i] != NULL)
            gIrqHandlerTable[i]();
}

s32 multi_boot(void *param)
{
    return 1;
}

void multi_boot_wait_cycles(u32 cycles)
{
}
