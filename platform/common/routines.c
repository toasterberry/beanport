/* C versions of the assembly routines that the game copies to RAM */

#include "global.h"
#include "system/ram_routines.h"
#include "platform/routines.h"

void iwram_fill(u32 value, void *dst, u32 size)
{
    u32 *word = dst;

    for (size /= 4; size != 0; size--)
        *word++ = value;
}

/* Eleven words are loaded before they are stored, which shows when src and dst overlap. */
void iwram_copy(const void *src, void *dst, u32 size)
{
    const u32 *from = src;
    u32 *to = dst;

    size &= ~3; /* text boxes ask for half words too */

    while (size != 0)
    {
        u32 block[11];
        u32 count = size < sizeof(block) ? size / 4 : 11;
        u32 i;

        for (i = 0; i < count; i++)
            block[i] = from[i];

        for (i = 0; i < count; i++)
            to[i] = block[i];

        from += count;
        to += count;
        size -= count * 4;
    }
}

s32 iwram_sqrt(s32 x)
{
    u32 root = 0;
    u32 bit;

    for (bit = 0x8000; bit != 0; bit >>= 1)
    {
        u32 next = root + bit;

        if (next * next <= (u32)x)
            root = next;
    }

    return root;
}

/* |num| / |den|. The original never tries bit 31 and compares signed numbers, so S32_MIN comes out odd. */
static u32 divide(s32 num, s32 den, u32 *rest)
{
    u32 left = num < 0 ? -(u32)num : (u32)num;
    u32 divisor = den < 0 ? -(u32)den : (u32)den;
    u32 quotient = 0;
    s32 shift;

    if (den == 0)
    {
        *rest = 0;
        return 0;
    }

    if (num != S32_MIN && den != S32_MIN)
    {
        *rest = left % divisor;
        return left / divisor;
    }

    for (shift = 30; shift >= 0; shift--)
    {
        if ((s32)divisor <= (s32)(left >> shift))
        {
            left -= divisor << shift;
            quotient += 1u << shift;
        }
    }

    *rest = left;
    return quotient;
}

s32 iwram_div(s32 num, s32 den)
{
    u32 rest;
    u32 quotient = divide(num, den, &rest);

    return (num ^ den) < 0 ? -quotient : quotient;
}

s32 iwram_modulo(s32 num, s32 den)
{
    u32 rest;

    divide(num, den, &rest);
    return num < 0 ? -rest : rest;
}

u32 script_read_bits(uptr *pos, s16 *bitsLeft, u32 count)
{
    const u8 *byte = (const u8 *)*pos;
    u32 value = 0;
    s32 left = *bitsLeft - count;

    while (left < 0)
    {
        u32 bitsRead = count + left;
        u32 mask = bitsRead < 8 ? (1u << bitsRead) - 1 : 0xFF;

        value = (value << 8) + (*byte++ & mask);
        left += 8;
    }

    value = (value << (8 - left)) + ((*byte >> left) & (count < 32 ? (1u << count) - 1 : U32_MAX));

    if (left == 0)
    {
        left = 8;
        byte++;
    }

    *pos = (uptr)byte;
    *bitsLeft = left;
    return value;
}

#define FULL_LEVEL 32
#define RED_BLUE   (0x1F | 0x1F << 10)
#define GREEN_MASK (0x1F << 5)

static u32 scale_color(u32 color, u32 level)
{
    return (((color & RED_BLUE) * level >> 5) & RED_BLUE) | (((color & GREEN_MASK) * level >> 5) & GREEN_MASK);
}

static void copy_colors(u16 *dst, const u16 *src, s32 count)
{
    s32 i;

    for (i = 0; i < count; i++)
        dst[i] = src[i];
}

static void blend_colors(u16 *dst, const u16 *from, const u16 *to, s32 count, s32 level)
{
    s32 i;

    if (level <= 0)
    {
        copy_colors(dst, from, count);
        return;
    }

    if (level >= FULL_LEVEL)
    {
        copy_colors(dst, to, count);
        return;
    }

    for (i = 0; i < count; i++)
        dst[i] = scale_color(from[i], FULL_LEVEL - level) + scale_color(to[i], level);
}

void palette_blend(void *dst, const void *from, const void *to, u32 count, u32 level)
{
    blend_colors(dst, from, to, count, level);
}

void palette_blend_to_color(void *dst, const void *src, u16 color, u16 count, u16 level)
{
    u16 *out = dst;
    const u16 *from = src;
    u32 i;

    if (level < FULL_LEVEL)
    {
        for (i = 0; i < count; i++)
            blend_colors(out + i, from + i, &color, 1, level);
    }
    else
    {
        for (i = 0; i < count; i++)
            out[i] = color;
    }
}

static void rotate_colors(u16 *dst, const u16 *src, s32 first, s32 last, s32 count, s32 by)
{
    s32 i;

    while (by > last - first)
        by -= last - first + 1;

    if (by == 0)
    {
        if (dst != src)
            copy_colors(dst, src, count);

        return;
    }

    if (dst == src)
    {
        for (; by > 0; by--)
        {
            u16 color = dst[last];

            for (i = last; i > first; i--)
                dst[i] = dst[i - 1];

            dst[first] = color;
        }

        return;
    }

    copy_colors(dst, src, first);

    for (i = first; i <= last; i++)
        dst[i + by > last ? i + by - last - 1 + first : i + by] = src[i];

    if (last + 1 == count)
        return;

    /* The original compares a byte offset with the count, so it stops halfway. */
    i = last + 1;

    do
    {
        dst[i] = src[i];
        i++;
    } while (i * 2 < count);
}

void palette_rotate(void *dst, const void *src, u32 first, u32 last, u32 count, u32 by)
{
    rotate_colors(dst, src, first, last, count, by);
}
