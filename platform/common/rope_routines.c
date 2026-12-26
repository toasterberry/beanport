/* C versions of minigame/rope_physics.s */

#include "global.h"
#include "platform/draw_routines.h"
#include "struct/rope_jump.h"
#include "system/ram_routines.h"

/* The products wrap around at 32 bits, as on the ARM. */
static s32 multiply(s32 a, s32 b)
{
    return (u32)a * (u32)b;
}

static s32 length_squared(s32 x, s32 y, s32 z)
{
    return (u32)multiply(x, x) + (u32)multiply(y, y) + (u32)multiply(z, z);
}

/* Moves the two ends of a segment until it has its length, but not an end that a player holds. */
static void correct_segment(struct Rope *rope, s32 from, s32 to)
{
    struct Vec3 *a = &rope->points[from];
    struct Vec3 *b = &rope->points[to];
    s32 x = b->x - a->x;
    s32 y = b->y - a->y;
    s32 z = b->z - a->z;
    u32 length = USQRT(length_squared(x, y, z));
    s32 scale = DIV((rope->segmentLength << 15) - (length << 15), length);

    x = multiply(scale, x) >> 16;
    y = multiply(scale, y) >> 16;
    z = multiply(scale, z) >> 16;

    if (from != 0 && from != ROPE_POINTS - 1)
    {
        a->x -= x;
        a->y -= y;
        a->z -= z;
    }

    if (to != 0 && to != ROPE_POINTS - 1)
    {
        b->x += x;
        b->y += y;
        b->z += z;
    }
}

void rope_move(struct Rope *rope)
{
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
    {
        struct Vec3 *point = &rope->points[i];

        rope->prevPoints[i] = *point;
        point->x += rope->velocities[i].x;
        point->y += rope->gravity + rope->velocities[i].y;
        point->z += rope->velocities[i].z;
    }

    for (i = 0; i < ROPE_POINTS - 1; i++)
        correct_segment(rope, i, i + 1);

    for (i = ROPE_POINTS - 1; i > 0; i--)
        correct_segment(rope, i, i - 1);

    for (i = 0; i < ROPE_POINTS; i++)
    {
        struct Vec3 *point = &rope->points[i];
        struct Vec3 *velocity = &rope->velocities[i];

        velocity->x = multiply(rope->damping, point->x - rope->prevPoints[i].x) >> 8;
        velocity->y = multiply(rope->damping, point->y - rope->prevPoints[i].y) >> 8;
        velocity->z = multiply(rope->damping, point->z - rope->prevPoints[i].z) >> 8;

        if (point->y >= 0)
        {
            point->y = 0;
            velocity->y = -velocity->y;
        }
    }
}

u32 rope_stop_points_near(struct Rope *rope, const struct Vec3 *point, s32 distanceSquared)
{
    u32 count = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
    {
        struct Vec3 *near = &rope->points[i];
        s32 distance = length_squared(near->x - point->x, near->y - point->y, near->z - point->z);

        if ((s32)((u32)distanceSquared - (u32)distance) >= 0)
        {
            rope->velocities[i].x = 0;
            rope->velocities[i].y = 0;
            rope->velocities[i].z = 0;
            count++;
        }
    }

    return count;
}
