#ifndef GUARD_GLOBAL_H
#define GUARD_GLOBAL_H

#include "gba/gba.h"

/* The bool of C++, in which the game was written: a truth value in one byte. A function that returns one does
 * not narrow it to a byte first, as it does with a u8. As a parameter it is a BoolArg
 * (struct/stack_arg.h). */
typedef enum
{
    BOOL_FALSE,
    BOOL_TRUE
} __attribute__((packed)) bool;

#define false ((bool)0)
#define true  ((bool)1)

#define ALIGNED(n)           __attribute__((aligned(n)))

/* agbcc makes every struct a whole number of words, and lets a bitfield cross the end of its type. */
#ifdef PORT
#define WORD_SIZED __attribute__((aligned(4)))
#define STRADDLES  __attribute__((packed))
#else
#define WORD_SIZED
#define STRADDLES
#endif

#define ALIGN_UP(address, n) (((uptr)(address) + (n) - 1) & ~((n) - 1))

/* All bits of a u16 but these */
#define ALL_BUT(bits)           (0xFFFF & ~(bits))
#define U16_MAX                 0xFFFF
#define S16_MAX                 0x7FFF
#define S32_MAX                 0x7FFFFFFF
#define S32_MIN                 (-0x80000000)
#define U32_MAX                 0xFFFFFFFF
#define ARRAY_COUNT(a)          (sizeof(a) / sizeof((a)[0]))
#define OFFSET_OF(type, member) ((uptr) & ((type *)0)->member)

/* For the places where the original uses NULL as an object, which the GBA lets pass */
#ifdef PORT
#define EXISTS(object) ((object) != NULL)
#else
#define EXISTS(object) 1
#endif

/* For divisors that can be 0, by which the GBA's division gives 0 */
#ifdef PORT
#define QUOTIENT(num, den) ((den) != 0 ? (num) / (den) : 0)
#else
#define QUOTIENT(num, den) ((num) / (den))
#endif

/* The tests of the lowest bit, and of bit n */
static inline bool is_even(u32 number)
{
    return !(number & 1);
}

#define BIT_IS_CLEAR(bits, n) is_even((bits) >> (n))

#endif /* GUARD_GLOBAL_H */
