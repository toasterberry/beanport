/* C versions of src/sound/mixer.s, mixer_iwram.s and pitch_lookup.s: eight voices at 15768 Hz, 8 bits. */

#include "global.h"
#include "platform/sound.h"

#define VOICE_COUNT   SOUND_VOICE_COUNT
#define POSITION_BITS 10

/* Voice.state */
enum VoiceState
{
    VOICE_OFF,
    VOICE_START = 0x80,
    VOICE_ATTACK,
    VOICE_DECAY,
    VOICE_SUSTAIN /* any other: release */
};

struct MixerVoice
{
    u8 state;
    u8 level;
    u16 tone; /* bit 15: key 60 without fine tuning */
    u32 position;
    u8 volumes[2]; /* of the lower and the upper halfword of a mixed word */
    u16 pitch; /* key, and in the low byte the fine tuning */
    u8 attack;
    u8 decay;
    u8 sustain;
    u8 release;
};

struct Sample
{
    u8 filler0[3];
    u8 flags;
    u32 rate;
    u32 loopStart;
    u32 length;
    u8 data[4];
};

#define SAMPLE_LOOPS 0x40

extern struct MixerVoice gSndVoiceSlots[];
extern const u32 gToneTable[]; /* offsets from its start */
extern const u32 gPitchTable[];
extern const u8 gPitchSelectTable[];

u8 gVoicePlayers[VOICE_COUNT];
u8 gCgbPlayers[4];

static s32 sGains[2] = {SOUND_GAIN_FULL, SOUND_GAIN_FULL}; /* effects, music */
static u32 sMixBuffer[SOUND_FRAME_SAMPLES];
static u8 sOutput[2][2][SOUND_FRAME_SAMPLES]; /* left and right, two halves each */
static u8 sHalfMixed[2];
static u8 sHalfPlaying;
static struct PlayedVoice sPlayed[2][VOICE_COUNT];
static bool8 sPlayedNew[2];

void sound_set_volumes(u32 music, u32 effects)
{
    sGains[0] = effects * effects * SOUND_GAIN_FULL / 10000;
    sGains[1] = music * music * SOUND_GAIN_FULL / 10000;
}

s32 sound_player_gain(u32 player)
{
    return sGains[player != 0];
}

static u32 multiply_high(u32 a, u32 b)
{
    return (u64)a * b >> 32;
}

static u32 pitch_step(u32 rate, u32 key, u32 fine)
{
    u32 octaves = gPitchSelectTable[key];
    const u32 *semitone = &gPitchTable[octaves & 0xF];
    u32 pitch = semitone[0] + ((semitone[1] - semitone[0]) * fine >> 8);
    u32 step = multiply_high(rate, pitch >> (octaves >> 4));

    return step + multiply_high(step, 0x0A080000);
}

/* Steps the envelope. Returns the level, which is not always within a byte. */
static u32 step_envelope(struct MixerVoice *voice)
{
    u32 level = voice->level;

    switch (voice->state)
    {
    case VOICE_START:
        level = voice->attack;
        voice->state = VOICE_ATTACK;
        break;
    case VOICE_ATTACK:
        level += voice->attack;
        if (level >= 0xFF)
        {
            level = 0xFF;
            voice->state = VOICE_DECAY;
        }
        break;
    case VOICE_DECAY:
        /* (the original's test is the wrong way round: the decay takes one frame) */
        if (level >= voice->decay || VOICE_DECAY <= voice->sustain)
        {
            level = voice->sustain;
            voice->state = VOICE_SUSTAIN;
        }
        else
        {
            level -= voice->decay;
        }
        break;
    case VOICE_SUSTAIN:
        return level;
    default:
        if (level <= voice->release)
        {
            voice->state = VOICE_OFF;
            return 0;
        }
        level -= voice->release;
        break;
    }

    voice->level = level;
    return level;
}

static void mix_voice(struct MixerVoice *voice, u32 volumes, u32 *mix, u32 count)
{
    const struct Sample *sample =
        (const struct Sample *)((const u8 *)gToneTable + gToneTable[voice->tone & 0x7FFF]);
    bool32 untuned = voice->tone >> 15;
    u32 step = pitch_step(sample->rate, untuned ? 60 : voice->pitch >> 8, untuned ? 0 : voice->pitch & 0xFF);
    u32 position = voice->position;
    u32 end = sample->length << POSITION_BITS;

    for (;;)
    {
        u32 left = end - position + step - 1;
        u32 n = count;

        if (step * count >= left)
            n = left / step;
        count -= n;

        for (; n != 0; n--)
        {
            *mix++ += sample->data[position >> POSITION_BITS] * volumes;
            position += step;
        }

        if ((s32)position < (s32)end)
            break;

        if (!(sample->flags & SAMPLE_LOOPS))
        {
            voice->state = VOICE_OFF;
            for (; count != 0; count--)
                *mix++ += volumes * 0x80;
            break;
        }

        position += (sample->loopStart - sample->length) << POSITION_BITS;
        if (count == 0)
            break;
    }

    voice->position = position;
}

static void note_voice(struct PlayedVoice *played, const struct MixerVoice *voice, u32 level, u32 gain,
                       bool32 started)
{
    const struct Sample *sample =
        (const struct Sample *)((const u8 *)gToneTable + gToneTable[voice->tone & 0x7FFF]);
    bool32 untuned = voice->tone >> 15;

    played->data = sample->data;
    played->length = sample->length;
    played->loopStart = sample->loopStart;
    played->position = (u64)voice->position << (32 - POSITION_BITS);
    played->step = (u64)pitch_step(sample->rate, untuned ? 60 : voice->pitch >> 8, untuned ? 0 : voice->pitch & 0xFF)
                   << (32 - POSITION_BITS);
    played->silence = 0x80;
    played->linear = FALSE;
    played->volumes[0] = (u8)level * voice->volumes[1] * gain / SOUND_GAIN_FULL;
    played->volumes[1] = (u8)level * voice->volumes[0] * gain / SOUND_GAIN_FULL;
    played->on = TRUE;
    played->started = started;
    played->loops = (sample->flags & SAMPLE_LOOPS) && sample->loopStart < sample->length;
}

static void mix_voices(u8 *left, u8 *right, struct PlayedVoice *played)
{
    u32 silence = 0; /* the samples are unsigned */
    u32 i;

    for (i = 0; i < SOUND_FRAME_SAMPLES; i++)
        sMixBuffer[i] = 0;

    for (i = 0; i < VOICE_COUNT; i++)
    {
        struct MixerVoice *voice = &gSndVoiceSlots[i];
        u32 volumes;
        u32 level;
        u32 gain = sound_player_gain(gVoicePlayers[i]);
        bool32 started = voice->state == VOICE_START;

        played[i].on = FALSE;
        if (voice->state == VOICE_OFF)
            continue;

        level = step_envelope(voice);
        if (voice->state == VOICE_OFF)
            continue;

        volumes = (level * (voice->volumes[1] << 16 | voice->volumes[0]) >> 8) & ~0xFF00;
        if (gain != SOUND_GAIN_FULL)
            volumes = ((volumes >> 16) * gain >> 8) << 16 | (volumes & 0xFF) * gain >> 8;
        silence += volumes << 7;
        note_voice(&played[i], voice, level, gain, started);
        mix_voice(voice, volumes, sMixBuffer, SOUND_FRAME_SAMPLES);
    }

    for (i = 0; i < SOUND_FRAME_SAMPLES; i++)
    {
        u32 sum = sMixBuffer[i] - silence;

        left[i] = sum >> 24;
        right[i] = sum >> 8;
    }
}

void sound_driver_init(void)
{
    u32 i;
    u32 k;

    for (i = 0; i < VOICE_COUNT; i++)
        for (k = 0; k < sizeof(struct MixerVoice); k++)
            ((u8 *)&gSndVoiceSlots[i])[k] = 0;

    for (i = 0; i < sizeof(sOutput); i++)
        ((u8 *)sOutput)[i] = 0;

    sHalfMixed[0] = sHalfMixed[1] = 1;
    sPlayedNew[0] = sPlayedNew[1] = FALSE;
    sHalfPlaying = 0;

    REG_SOUNDCNT_X = 0x80;
    REG_SOUNDBIAS = 0x4200;
    REG_SOUNDCNT_H = 0x120E;
}

/* Once per frame, when one half has been played */
void sound_dma_flip(void)
{
    sHalfPlaying ^= 1;
    sHalfMixed[sHalfPlaying] = 0;
}

/* Mixes the half that is not playing, unless that has been done. */
void sound_buffer_kick(void)
{
    u32 half;

    if (!sHalfMixed[0] && sHalfPlaying == 1)
        half = 0;
    else if (!sHalfMixed[1] && sHalfPlaying == 0)
        half = 1;
    else
        return;

    sHalfMixed[half] = 1;
    mix_voices(sOutput[0][half], sOutput[1][half], sPlayed[half]);
    sPlayedNew[half] = TRUE;
}

const struct PlayedVoice *sound_take_voices(void)
{
    if (!sPlayedNew[sHalfPlaying])
        return NULL;

    sPlayedNew[sHalfPlaying] = FALSE;
    return sPlayed[sHalfPlaying];
}

const s8 *sound_playing(u32 right)
{
    return (const s8 *)sOutput[right][sHalfPlaying];
}
