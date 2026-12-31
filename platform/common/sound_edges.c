/* The Game Boy channels jump between levels. Here each jump is put where it belongs between two samples, without
 * what is too high for the output rate, which would come back as wrong notes. */

#include <string.h>

#include "global.h"
#include "platform/sound.h"

double sin(double x);
double cos(double x);
double floor(double x);

#define TAPS      16
#define EDGE_BITS 14
#define MIX_SHIFT 7 /* from a jump's units to 24 bits */
#define CUTOFF    0.9 /* of half the output rate */
#define PI        3.14159265358979323846

static s16 sEdges[SOUND_EDGE_PLACES][TAPS]; /* each adds up to 1 << EDGE_BITS */
static s32 sJumps[SOUND_SAMPLES_MAX + TAPS + 1][2];
static s32 sLevels[2];

void sound_edges_init(void)
{
    u32 place;
    u32 i;

    memset(sJumps, 0, sizeof(sJumps));
    sLevels[0] = sLevels[1] = 0;
    for (place = 0; place < SOUND_EDGE_PLACES; place++)
    {
        double values[TAPS];
        double sum = 0;
        s32 rest = 1 << EDGE_BITS;

        for (i = 0; i < TAPS; i++)
        {
            double x = (double)i - (TAPS / 2 - 1) - (double)place / SOUND_EDGE_PLACES;

            values[i] = (x == 0 ? CUTOFF : sin(PI * CUTOFF * x) / (PI * x)) *
                        (0.42 + 0.5 * cos(PI * x / (TAPS / 2)) + 0.08 * cos(2 * PI * x / (TAPS / 2)));
            sum += values[i];
        }
        for (i = 0; i < TAPS; i++)
        {
            sEdges[place][i] = floor(values[i] / sum * (1 << EDGE_BITS) + 0.5);
            rest -= sEdges[place][i];
        }
        sEdges[place][TAPS / 2 - 1 + (place >= SOUND_EDGE_PLACES / 2)] += rest;
    }
}

void sound_edges_add(u32 time, s32 left, s32 right)
{
    const s16 *edge = sEdges[time % SOUND_EDGE_PLACES];
    s32(*jumps)[2] = &sJumps[time / SOUND_EDGE_PLACES];
    u32 i;

    for (i = 0; i < TAPS; i++)
    {
        jumps[i][0] += edge[i] * left;
        jumps[i][1] += edge[i] * right;
    }
}

void sound_edges_take(s32 (*out)[2], u32 count)
{
    u32 i;

    for (i = 0; i < count; i++)
    {
        sLevels[0] += sJumps[i][0];
        sLevels[1] += sJumps[i][1];
        out[i][0] = sLevels[0] >> MIX_SHIFT;
        out[i][1] = sLevels[1] >> MIX_SHIFT;
    }
    for (i = 0; i <= TAPS; i++)
    {
        sJumps[i][0] = sJumps[count + i][0];
        sJumps[i][1] = sJumps[count + i][1];
    }
    memset(sJumps[TAPS + 1], 0, count * sizeof(sJumps[0]));
}
