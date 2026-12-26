/* The GBA's memory and its DMA channels. */

#include "global.h"
#include "platform/hardware.h"

u8 gHwIo[HW_IO_SIZE] ALIGNED(32);
u8 gHwPltt[HW_PLTT_SIZE] ALIGNED(32);
u8 gHwVram[HW_VRAM_SIZE] ALIGNED(32);
u8 gHwOam[HW_OAM_SIZE] ALIGNED(32);
u8 gHwEwram[HW_EWRAM_SIZE] ALIGNED(32);
u8 gHwIwram[HW_IWRAM_SIZE] ALIGNED(32);

struct DmaChannel
{
    const u8 *src;
    u8 *dst;
    u8 *firstDst;
    u32 count;
};

static struct DmaChannel sDma[4];

#define DMA_CONTROL(channel) (((vu16 *)REG_ADDR_DMA0CNT_H)[(channel) * 6])

/* The step of an address after each unit: 0 up, 1 down, 2 none, 3 up */
static s32 address_step(u32 mode, s32 unit)
{
    return mode == 1 ? -unit : mode == 2 ? 0 : unit;
}

static void dma_transfer(struct DmaChannel *dma, u32 control)
{
    s32 unit = control & DMA_32BIT ? 4 : 2;
    s32 srcStep = address_step(control >> 7 & 3, unit);
    s32 dstStep = address_step(control >> 5 & 3, unit);
    u32 i;

    for (i = 0; i < dma->count; i++)
    {
        if (unit == 4)
            *(vu32 *)dma->dst = *(const vu32 *)dma->src;
        else
            *(vu16 *)dma->dst = *(const vu16 *)dma->src;

        dma->src += srcStep;
        dma->dst += dstStep;
    }
}

void dma_set(u32 channel, const void *src, void *dst, u32 control)
{
    struct DmaChannel *dma = &sDma[channel];
    u32 flags = control >> 16;

    dma->src = src;
    dma->dst = dma->firstDst = dst;
    dma->count = control & 0xFFFF;
    if (dma->count == 0)
        dma->count = channel == 3 ? 0x10000 : 0x4000;

    if ((flags & DMA_ENABLE) && !(flags & DMA_START_MASK))
    {
        dma_transfer(dma, flags);
        flags &= ~DMA_ENABLE;
    }

    DMA_CONTROL(channel) = flags;
}

void dma_run_waiting(u32 start)
{
    u32 channel;

    for (channel = 0; channel < 4; channel++)
    {
        struct DmaChannel *dma = &sDma[channel];
        u32 flags = DMA_CONTROL(channel);

        if (!(flags & DMA_ENABLE) || (flags & DMA_START_MASK) != start || dma->src == NULL)
            continue;

        dma_transfer(dma, flags);
        if ((flags & DMA_DEST_RELOAD) == DMA_DEST_RELOAD)
            dma->dst = dma->firstDst;
        if (!(flags & DMA_REPEAT))
            DMA_CONTROL(channel) = flags & ~DMA_ENABLE;
    }
}
