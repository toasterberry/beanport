#ifndef GUARD_STACK_ARG_H
#define GUARD_STACK_ARG_H

#include "global.h"

/* Parameters of type bool. C++ passes them as a byte (strb on the stack), C would widen them to an int first.
 * The caller passes a bool, the function reads `.value`; both types are transparent unions, which are passed
 * like their first member:
 * - BoolArg: the value is worked out before the address of its place on the stack.
 * - BoolSlotArg: the other way round, the value is written straight to its place. */
typedef union __attribute__((packed))
{
    bool value;
} BoolArg __attribute__((transparent_union));

#ifdef PORT
/* Functions are called with either, and some machines pass a struct in another way. */
typedef BoolArg BoolSlotArg;
#else
struct BoolSlot
{
    bool value;
    u8 end[0];
} __attribute__((packed));

typedef union __attribute__((packed))
{
    struct BoolSlot slot;
    bool value;
} BoolSlotArg __attribute__((transparent_union));
#endif

/* A halfword stack argument: callers pass an int (stored as a word), the callee reads the low
 * halfword `.value` straight from the stack slot (ldrh) instead of narrowing a copy. */
typedef union
{
    s32 word;
#ifdef BIG_ENDIAN_PORT
    struct
    {
        u16 filler;
        u16 value;
    };
#else
    u16 value;
#endif
} HalfArg __attribute__((transparent_union));

#endif /* GUARD_STACK_ARG_H */
