/* Mixes the voices that record.lua wrote and compares: host ROM LOG */

#include <stdio.h>
#include <string.h>
#include <windows.h>
#undef RGB

#include "../../platform/common/sound_mixer.c"

struct Call
{
    struct MixerVoice before[VOICE_COUNT];
    struct MixerVoice after[VOICE_COUNT];
    u8 out[2][SOUND_FRAME_SAMPLES];
};

u8 gHwIo[0x400];
struct MixerVoice gSndVoiceSlots[VOICE_COUNT];

int main(int argc, char **argv)
{
    static struct Call call;
    u8 *rom = VirtualAlloc((void *)0x08000000, 0x1000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    FILE *file = fopen(argv[1], "rb");
    int calls = 0, voices = 0, wrong = 0;
    int i;

    if (rom == NULL || file == NULL || fread(rom, 1, 0x1000000, file) != 0x1000000)
        return 2;
    fclose(file);

    file = fopen(argv[2], "rb");
    for (; fread(&call, sizeof(call), 1, file) == 1; calls++)
    {
        static u8 out[2][SOUND_FRAME_SAMPLES];
        static struct PlayedVoice played[VOICE_COUNT];

        for (i = 0; i < VOICE_COUNT; i++)
            voices += call.before[i].state != VOICE_OFF;
        memcpy(gSndVoiceSlots, call.before, sizeof(call.before));
        mix_voices(out[0], out[1], played);
        if (memcmp(out, call.out, sizeof(out)) != 0 || memcmp(gSndVoiceSlots, call.after, sizeof(call.after)) != 0)
        {
            if (wrong++ < 5)
            {
                for (i = 0; i < SOUND_FRAME_SAMPLES * 2 && out[0][i] == call.out[0][i]; i++)
                    ;
                printf("call %d: byte %d of the samples", calls, i);
                for (i = 0; i < VOICE_COUNT && memcmp(&gSndVoiceSlots[i], &call.after[i], sizeof(call.after[i])) == 0; i++)
                    ;
                printf(", voice %d\n", i);
            }
        }
    }

    printf("%d of %d calls differ, %d voices mixed\n", wrong, calls, voices);
    return wrong != 0 || voices == 0;
}
