/* The frame: the picture line by line with the interrupts in between, and what else is assembly in src/system. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "platform/cutscene.h"
#include "platform/draw_routines.h"
#include "platform/mario_bros.h"
#include "platform/rom_data.h"
#include "platform/system.h"
#include "platform/video.h"
#include "platform/hit_total.h"
#include "platform/view.h"
#include "struct/reset_info.h"
#include "struct/sys.h"
#include "struct/title_screen.h"
#include "struct/unpack_job.h"
#include "system/hardware.h"
#include "system/interwork_glue.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/unpack.h"

#define LINE_COUNT       228
#define DMA_START_VBLANK 0x1000

void agb_main(void);
void mb_soft_reset(void);

const u32 gUnpackStackTop = 0;
extern u8 gUnpackQueueHead;

bool8 gUsesTvColours;
bool8 gShowsAtOnce;
bool8 gMotionIsSmooth;

#define DISPLAY_REGISTERS 0x60

static u8 sLineRegisters[SCREEN_HEIGHT][DISPLAY_REGISTERS]; /* with smooth motion: as they were for each line */
static u16 sPixels[VIEW_HEIGHT_MAX * VIEW_WIDTH_MAX];
static void *sRestart[5];

bool8 gMarioBrosRuns;

/* ==========================================================================
 * Frames and interrupts
 * ========================================================================== */

static void interrupt(u32 slot, u32 source, u32 enabled)
{
    if ((REG_DISPSTAT & enabled) && (REG_IE & source) && (REG_IME & 1))
    {
        if (gMarioBrosRuns)
            mario_bros_interrupt(source);
        else
            gIrqHandlerTable[slot]();
    }
}

static void start_line(u32 line)
{
    REG_VCOUNT = line;
    if (REG_DISPSTAT >> DISPSTAT_VCOUNT_SHIFT == line)
        interrupt(IRQ_SLOT_VCOUNT, IRQ_VCOUNT, DISPSTAT_VCOUNT_IRQ);
}

static void end_line(void)
{
    REG_DISPSTAT |= DISPSTAT_HBLANK_FLAG;
    if (!(REG_DISPSTAT & DISPSTAT_VBLANK_FLAG))
        dma_run_waiting(DMA_START_HBLANK);
    interrupt(IRQ_SLOT_HBLANK, IRQ_HBLANK, DISPSTAT_HBLANK_IRQ);
    REG_DISPSTAT &= ~DISPSTAT_HBLANK_FLAG;
}

/* The picture of what the game has put into the registers and the memory by the last VBlank */
bool8 gLeavesOutPicture;
bool8 gFixesBugs;

static void show_picture(void)
{
    bool32 shows = cutscene_next_frame();
    bool32 draws = shows && !gLeavesOutPicture;
    u32 line;

    REG_DISPSTAT &= ~DISPSTAT_VBLANK_FLAG;
    video_start_frame();
    for (line = 0; line < SCREEN_HEIGHT; line++)
    {
        start_line(line);
        if (shows && gMotionIsSmooth)
            memcpy(sLineRegisters[line], gHwIo, DISPLAY_REGISTERS);
        if (draws)
            video_draw_line(line, sPixels);
        end_line();
    }

    if (draws)
    {
        video_end_picture(sPixels);
        hit_total_draw(sPixels);
    }
    platform_frame(shows ? sPixels : NULL);
    REG_DISPSTAT |= DISPSTAT_VBLANK_FLAG;
}

bool32 system_draw_between(u32 step, u16 *pixels)
{
    u8 kept[DISPLAY_REGISTERS];
    u32 line;

    if (!view_go_between(step))
        return FALSE;

    memcpy(kept, gHwIo, sizeof(kept));
    memcpy(gHwIo, sLineRegisters[0], sizeof(kept));
    gDrawsBetween = TRUE;
    video_start_frame();
    for (line = 0; line < SCREEN_HEIGHT; line++)
    {
        memcpy(gHwIo, sLineRegisters[line], sizeof(kept));
        video_draw_line(line, pixels);
    }
    video_end_picture(pixels);
    hit_total_draw(pixels);
    gDrawsBetween = FALSE;
    memcpy(gHwIo, kept, sizeof(kept));
    view_go_back();
    return TRUE;
}

static void run_vblank(void)
{
    u32 line;

    start_line(SCREEN_HEIGHT);
    dma_run_waiting(DMA_START_VBLANK);
    interrupt(IRQ_SLOT_VBLANK, IRQ_VBLANK, DISPSTAT_VBLANK_IRQ);
    view_flip();
    end_line();
    for (line = SCREEN_HEIGHT + 1; line < LINE_COUNT; line++)
    {
        start_line(line);
        end_line();
    }
}

/* From one VBlank to the next. The rest of the program then runs as if at the end of it. */
static void run_frame(void)
{
    if (gShowsAtOnce)
    {
        run_vblank();
        show_picture();
        REG_VCOUNT = LINE_COUNT - 1;
    }
    else
    {
        show_picture();
        run_vblank();
    }
}

void vblank_intr_wait(void)
{
    run_frame();
}

void intr_wait(u32 discardOld, u32 flags)
{
    run_frame();
}

/* ==========================================================================
 * Start and restart
 * ========================================================================== */

void system_run(void)
{
    __builtin_setjmp(sRestart);
    view_forget_room();
    view_fade(0, 1);
    gMarioBrosRuns = FALSE;
    agb_main();
}

void soft_reset(u32 flags)
{
    register_ram_reset(flags & RESET_ALL_BUT_RAM);
    __builtin_longjmp(sRestart, 1);
}

static bool8 sLeavesForTitle;

void system_go_to_title(void)
{
    if (gMarioBrosRuns)
        mb_soft_reset();
    sLeavesForTitle = TRUE;
    if (gSys.saveValid && gSys.lang <= LANG_SPANISH)
    {
        gResetInfo.score = 0; /* no new record */
        gResetInfo.phase = 0;
        gResetInfo.lang = gSys.lang;
        gResetInfo.bootMode = BOOT_RESTARTED;
    }
    restart_game();
}

u32 system_title_mode(void)
{
    u32 mode = sLeavesForTitle ? TITLE_AT_ENTRY(TITLE_MENU_PLAY) : TITLE_AT_ENTRY(TITLE_MENU_MARIO_BROS);

    sLeavesForTitle = FALSE;
    return mode;
}

void system_clear_ram(void)
{
    register_ram_reset(RESET_EWRAM | RESET_IWRAM);
    ram_variables_clear(&gResetInfo);
}

void __mario_bros_start_from_thumb(void)
{
    system_clear_ram();
    gMarioBrosRuns = TRUE;
    mario_bros_run();
}

/* ==========================================================================
 * The unpack task: it always gets to the end.
 * ========================================================================== */

void unpack_queue_run(void)
{
    while (gUnpackQueueCount != 0)
    {
        struct UnpackJob *job = gUnpackQueue[gUnpackQueueHead];

        decompress(job->src, job->dst);
        if (job->onDone != NULL)
            job->onDone();
        job->state = UNPACK_DONE;
        gUnpackQueue[gUnpackQueueHead] = NULL;
        gUnpackQueueHead = (gUnpackQueueHead + 1) % 32;
        gUnpackQueueCount--;
    }
}

void __unpack_task_resume_from_thumb(void)
{
    if (gUnpackTask != NULL)
        gUnpackTask();
}

/* ==========================================================================
 * Other
 * ========================================================================== */

void sound_bias_off(void)
{
}

void sound_bias_on(void)
{
}

s32 rand_below(s32 range, u32 seed)
{
    return (u64)(u32)range * seed >> 32;
}
