/* The functions of the GBA's BIOS that only calculate or move memory. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "platform/hardware.h"
#include "platform/rom_data.h"

/* The first quarter of a sine wave, 0x4000 = 1 */
static const s16 sSineQuarter[65] = {
    0x0000, 0x0192, 0x0323, 0x04B5, 0x0645, 0x07D5, 0x0964, 0x0AF1, 0x0C7C, 0x0E05, 0x0F8C, 0x1111, 0x1294,
    0x1413, 0x158F, 0x1708, 0x187D, 0x19EF, 0x1B5D, 0x1CC6, 0x1E2B, 0x1F8B, 0x20E7, 0x223D, 0x238E, 0x24DA,
    0x261F, 0x275F, 0x2899, 0x29CD, 0x2AFA, 0x2C21, 0x2D41, 0x2E5A, 0x2F6B, 0x3076, 0x3179, 0x3274, 0x3367,
    0x3453, 0x3536, 0x3612, 0x36E5, 0x37AF, 0x3871, 0x392A, 0x39DA, 0x3A82, 0x3B20, 0x3BB6, 0x3C42, 0x3CC5,
    0x3D3E, 0x3DAE, 0x3E14, 0x3E71, 0x3EC5, 0x3F0E, 0x3F4E, 0x3F84, 0x3FB1, 0x3FD3, 0x3FEC, 0x3FFB, 0x4000,
};

/* angle: 0x100 for a full turn */
static s32 bios_sine(u32 angle)
{
    u32 quarter = angle >> 6 & 3;
    u32 i = angle & 0x3F;
    s32 value = sSineQuarter[quarter & 1 ? 64 - i : i];

    return quarter & 2 ? -value : value;
}

void cpu_set(const void *src, void *dst, u32 control)
{
    u32 count = control & 0x1FFFFF;
    u32 step = !(control & CPU_SET_SRC_FIXED);

    if (control & CPU_SET_32BIT)
    {
        const u32 *from = src;
        u32 *to = dst;

        for (; count != 0; count--, from += step)
            *to++ = *from;
    }
    else
    {
        const u16 *from = src;
        u16 *to = dst;

        for (; count != 0; count--, from += step)
            *to++ = *from;
    }
}

void cpu_fast_set(const void *src, void *dst, u32 control)
{
    u32 words = ((control & 0x1FFFFF) + 7) & ~7;

    cpu_set(src, dst, (control & CPU_SET_SRC_FIXED) | CPU_SET_32BIT | words);
}

static s32 arc_tan(s32 tangent)
{
    s32 a = -(tangent * tangent >> 14);
    s32 b = (0xA9 * a >> 14) + 0x390;

    b = (b * a >> 14) + 0x91C;
    b = (b * a >> 14) + 0xFB6;
    b = (b * a >> 14) + 0x16AA;
    b = (b * a >> 14) + 0x2081;
    b = (b * a >> 14) + 0x3651;
    b = (b * a >> 14) + 0xA2F9;
    return tangent * b >> 16;
}

u16 arc_tan2(s16 x, s16 y)
{
    if (y == 0)
        return x >= 0 ? 0 : 0x8000;
    if (x == 0)
        return y >= 0 ? 0x4000 : 0xC000;

    if (y >= 0)
    {
        if (x >= 0)
        {
            if (x >= y)
                return arc_tan((y << 14) / x);
        }
        else if (-x >= y)
        {
            return arc_tan((y << 14) / x) + 0x8000;
        }

        return 0x4000 - arc_tan((x << 14) / y);
    }

    if (x <= 0)
    {
        if (-x > -y)
            return arc_tan((y << 14) / x) + 0x8000;
    }
    else if (x >= -y)
    {
        return arc_tan((y << 14) / x) + 0x10000;
    }

    return 0xC000 - arc_tan((x << 14) / y);
}

static void affine_matrix(s16 *matrix, u32 stride, s32 sx, s32 sy, u16 alpha)
{
    s32 sin = bios_sine(alpha >> 8);
    s32 cos = bios_sine((alpha >> 8) + 0x40);

    matrix[0] = sx * cos >> 14;
    matrix[stride] = -(sx * sin >> 14);
    matrix[stride * 2] = sy * sin >> 14;
    matrix[stride * 3] = sy * cos >> 14;
}

void bg_affine_set(struct BgAffineSrc *src, struct BgAffineDst *dst, u32 count)
{
    for (; count != 0; count--, src++, dst++)
    {
        affine_matrix(&dst->pa, 1, src->sx, src->sy, src->alpha);
        dst->dx = src->texX - (dst->pa * src->scrX + dst->pb * src->scrY);
        dst->dy = src->texY - (dst->pc * src->scrX + dst->pd * src->scrY);
    }
}

/* stride: the bytes from one number of the matrix to the next */
void obj_affine_set(void *src, void *dst, u32 count, u32 stride)
{
    const s16 *from = src;
    s16 *to = dst;

    for (; count != 0; count--, from += 4, to += stride * 2)
        affine_matrix(to, stride / 2, from[0], from[1], from[2]);
}

static void clear(u8 *memory, u32 size)
{
    while (size != 0)
        memory[--size] = 0;
}

void register_ram_reset(u32 flags)
{
    if (flags & RESET_EWRAM)
        clear(gHwEwram, HW_EWRAM_SIZE);
    if (flags & RESET_IWRAM)
        clear(gHwIwram, HW_IWRAM_SIZE - 0x200);
    if (flags & RESET_PALETTE)
        clear(gHwPltt, HW_PLTT_SIZE);
    if (flags & RESET_VRAM)
        clear(gHwVram, HW_VRAM_SIZE);
    if (flags & RESET_OAM)
        clear(gHwOam, HW_OAM_SIZE);
    if (flags & RESET_SIO_REGS)
        clear(gHwIo + 0x120, 0x40);
    if (flags & RESET_SOUND_REGS)
        clear(gHwIo + 0x60, 0x50);
    if (flags & RESET_REGS)
    {
        clear(gHwIo, 0x60);
        clear(gHwIo + 0xB0, 0x60);
        clear(gHwIo + 0x200, HW_IO_SIZE - 0x200);
    }
}

static u32 read_header(const u8 *src)
{
    return src[1] | src[2] << 8 | src[3] << 16;
}

void lz77_uncomp_vram(const void *src, void *dst)
{
    const u8 *from = (const u8 *)src + 4;
    u8 *to = dst;
    u8 *end = to + read_header(src);
    u32 flags = 0;

    while (to < end)
    {
        if (!(flags & 0xFF))
            flags = *from++ << 8 | 0xFF;

        flags <<= 1;
        if (flags & 0x10000)
        {
            u32 count = (from[0] >> 4) + 3;
            u32 distance = ((from[0] & 0xF) << 8 | from[1]) + 1;

            from += 2;
            for (; count != 0 && to < end; count--, to++)
                *to = to[-(s32)distance];
        }
        else
        {
            *to++ = *from++;
        }
    }
#ifdef BIG_ENDIAN_PORT
    byte_order_unpacked(src, dst, end - (u8 *)dst);
#endif
}

void huff_uncomp(const void *src, void *dst)
{
    const u8 *tree = (const u8 *)src + 5;
    const u8 *bits = (const u8 *)src + 4 + (((const u8 *)src)[4] + 1) * 2;
    u32 size = *(const u8 *)src & 0xF;
    u8 *to = dst;
    u8 *end = to + read_header(src);
    const u8 *node = tree;
    u32 value = 0;
    u32 valueBits = 0;

    for (; to < end; bits += 4)
    {
        u32 word = bits[0] | bits[1] << 8 | bits[2] << 16 | (u32)bits[3] << 24;
        s32 i;

        for (i = 31; i >= 0 && to < end; i--)
        {
            u32 right = word >> i & 1;
            bool32 isValue = *node & (right ? 0x40 : 0x80);

            node = (const u8 *)((uptr)node & ~1) + (*node & 0x3F) * 2 + 2 + right;
            if (!isValue)
                continue;

            value |= *node << valueBits;
            valueBits += size;
            node = tree;
            if (valueBits == 8)
            {
                *to++ = value;
                value = valueBits = 0;
            }
        }
    }
#ifdef BIG_ENDIAN_PORT
    byte_order_unpacked(src, dst, end - (u8 *)dst);
#endif
}
