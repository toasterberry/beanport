/* C version of src/mario_bros/m4a_1.s: the mixer, the songs' commands and the music players of Mario Bros. */

#include "global.h"
#include "mario_bros/m4a.h"
#include "platform/mario_bros.h"
#include "platform/rom_data.h"
#include "platform/sound.h"

#define TYPE_CGB       0x07
#define TYPE_KEY_SPLIT 0x40
#define TYPE_DRUMS     0x80
#define WAVE_LOOPS     0xC0
#define TRACK_CHANGED  (TRACK_PITCH_CHANGED | TRACK_VOLUME_CHANGED)
#define TICK           150

#define FRACTION_BITS 23
#define FRACTION_KEPT ~0x3F800000

#define PCM_PARTS      (PCM_BUFFER_SIZE / MARIO_BROS_FRAME_SAMPLES)
#define PLAYER_ENTRIES 32
#define TRACK_MEMORY   36
#define GBA_TRACK_SIZE 0x50

/* struct ToneData in the ROM */
struct RomTone
{
    u8 type;
    u8 key;
    u8 length;
    u8 panSweep;
    u32 wave;
    u8 attack;
    u8 decay;
    u8 sustain;
    u8 release;
};

extern const u8 gClockTable[];

u32 midi_key_to_freq(struct WaveData *wave, u8 key, u8 fineAdjust);
void fade_out_body(struct MusicPlayer *player);
void track_volume_pitch_set(struct MusicPlayer *player, struct MusicTrack *track);

static struct MusicPlayer sPlayers[PLAYER_ENTRIES];
static struct MusicTrack sTracks[TRACK_MEMORY];
static struct PlayedVoice sPlayed[PCM_PARTS][MIXER_CHANNELS];
static bool8 sPlayedNew[PCM_PARTS];

/* Gives the players and tracks that gMPlayTable has in unnamed memory a place. The driver compares the
 * addresses of tracks, so they stay in their order. */
void m4a_place_players(void)
{
    struct MusicPlayerEntry *table = (struct MusicPlayerEntry *)gMPlayTable;
    uptr first = ~(uptr)0;
    s32 i;
    s32 k;

    for (i = 0; i < PLAYER_ENTRIES; i++)
        if (table[i].tracks != NULL && (uptr)table[i].tracks < first)
            first = (uptr)table[i].tracks;
    if (first < IWRAM_START || first >= IWRAM_END)
        return;

    for (i = 0; i < PLAYER_ENTRIES; i++)
        if (table[i].tracks != NULL)
            table[i].tracks = &sTracks[((uptr)table[i].tracks - first) / GBA_TRACK_SIZE];

    for (i = PLAYER_ENTRIES - 1; i >= 0; i--)
    {
        if (table[i].player == &gMPlayMusic)
            continue;

        for (k = 0; table[k].player != table[i].player; k++)
            ;
        table[i].player = &sPlayers[k];
    }
}

u32 umul_high(u32 a, u32 b)
{
    return (u64)a * b >> 32;
}

/* ==========================================================================
 * The mixer
 * ========================================================================== */

/* Steps the envelope. Returns FALSE when the channel is off. */
static bool32 step_envelope(struct SoundChannel *channel)
{
    u32 volume = channel->envelopeVolume;

    if (channel->status & CHANNEL_START)
    {
        if (channel->status & CHANNEL_STOP)
            goto off;

        channel->status = CHANNEL_ENVELOPE_ATTACK;
        if (channel->wave->status & WAVE_LOOPS)
            channel->status |= CHANNEL_LOOP;
        channel->position = channel->wave->data;
        channel->samplesLeft = channel->wave->size;
        channel->fraction = 0;
        volume = 0;
        goto attack;
    }

    if (channel->status & CHANNEL_ECHO)
    {
        if (channel->echoLength-- <= 1)
            goto off;
    }
    else if (channel->status & CHANNEL_STOP)
    {
        volume = volume * channel->release >> 8;
        if (volume <= channel->echoVolume)
            goto echo;
    }
    else if ((channel->status & CHANNEL_ENVELOPE) == CHANNEL_ENVELOPE_DECAY)
    {
        volume = volume * channel->decay >> 8;
        if (volume <= channel->sustain)
        {
            volume = channel->sustain;
            if (volume == 0)
                goto echo;
            channel->status--;
        }
    }
    else if ((channel->status & CHANNEL_ENVELOPE) == CHANNEL_ENVELOPE_ATTACK)
    {
    attack:
        volume += channel->attack;
        if (volume >= 0xFF)
        {
            volume = 0xFF;
            channel->status--;
        }
    }
    goto done;

echo:
    volume = channel->echoVolume;
    if (volume == 0)
        goto off;
    channel->status |= CHANNEL_ECHO;

done:
    channel->envelopeVolume = volume;
    return TRUE;

off:
    channel->status = 0;
    return FALSE;
}

static void mix_channel(struct SoundInfo *info, struct SoundChannel *channel, s8 *right, s8 *left)
{
    const struct WaveData *wave = channel->wave;
    const s8 *position = channel->position;
    s32 samplesLeft = channel->samplesLeft;
    s32 loopLength = channel->status & CHANNEL_LOOP ? wave->size - wave->loopStart : 0;
    bool32 fixed = channel->type & TONE_FIXED;
    u32 step = fixed ? 1 << FRACTION_BITS : info->divFreq * channel->frequency;
    u32 fraction = fixed ? 0 : channel->fraction;
    s32 i;

    for (i = 0; i < info->samplesPerFrame; i++)
    {
        s32 sample = position[0];
        s32 advance;

        if (!fixed)
            sample += (s32)(fraction * (position[1] - position[0])) >> FRACTION_BITS;
        right[i] += channel->envelopeRight * sample >> 8;
        left[i] += channel->envelopeLeft * sample >> 8;

        fraction += step;
        advance = fraction >> FRACTION_BITS;
        if (advance == 0)
            continue;

        fraction &= FRACTION_KEPT;
        position += advance;
        samplesLeft -= advance;
        if (samplesLeft > 0)
            continue;

        if (loopLength == 0)
        {
            channel->status = 0;
            return;
        }

        position = wave->data + wave->loopStart - samplesLeft;
        while ((samplesLeft += loopLength) <= 0)
            position -= loopLength;
    }

    if (!fixed)
        channel->fraction = fraction;
    channel->samplesLeft = samplesLeft;
    channel->position = (s8 *)position;
}

static void note_voice(struct PlayedVoice *played, const struct SoundInfo *info, const struct SoundChannel *channel,
                       u32 volume, bool32 started)
{
    const struct WaveData *wave = channel->wave;
    bool32 fixed = channel->type & TONE_FIXED;
    u32 step = fixed ? 1 << FRACTION_BITS : info->divFreq * channel->frequency;

    played->data = (const u8 *)wave->data;
    played->length = wave->size;
    played->loopStart = wave->loopStart;
    played->position = (u64)(channel->position - wave->data) << 32;
    if (!fixed)
        played->position += (u64)channel->fraction << (32 - FRACTION_BITS);
    played->step = (u64)step << (32 - FRACTION_BITS);
    played->volumes[0] = volume * channel->leftVolume >> 4;
    played->volumes[1] = volume * channel->rightVolume >> 4;
    played->silence = 0;
    played->linear = !fixed;
    played->on = TRUE;
    played->started = started;
    played->loops = (channel->status & CHANNEL_LOOP) && wave->loopStart < wave->size;
}

/* What is left of the last round of the buffer, or silence */
static void start_buffer(struct SoundInfo *info, s8 *right, s8 *left, s32 toNext)
{
    s32 i;

    for (i = 0; i < info->samplesPerFrame; i++)
    {
        s32 sample = 0;

        if (info->reverb != 0)
        {
            sample = (left[i] + right[i] + left[i + toNext] + right[i + toNext]) * info->reverb >> 9;
            if (sample & 0x80)
                sample++;
        }
        right[i] = left[i] = sample;
    }
}

/* Once per frame: the players, the Game Boy channels, and the samples for the next frame. MAX_LINES is 0: it
 * may take as long as it needs. */
void sound_main(void)
{
    struct SoundInfo *info = SOUND_INFO;
    s32 part;
    s32 offset;
    s32 i;

    if (info->ident != SOUND_IDENT)
        return;
    info->ident++;

    if (info->mplayMain != NULL)
        info->mplayMain(info->firstPlayer);
    info->cgbSound();

    part = info->dmaCounter > 1 ? info->dmaPeriod - (info->dmaCounter - 1) : 0;
    offset = part * info->samplesPerFrame;
    start_buffer(info, info->pcmBuffer[0] + offset, info->pcmBuffer[1] + offset,
                 info->dmaCounter == 2 ? -offset : info->samplesPerFrame);

    for (i = 0; i < info->channelCount; i++)
    {
        struct SoundChannel *channel = &info->channels[i];
        bool32 started = channel->status & CHANNEL_START;
        u32 volume;

        if (part < PCM_PARTS)
            sPlayed[part][i].on = FALSE;
        if (!(channel->status & CHANNEL_ON) || !step_envelope(channel))
            continue;
        if (part < PCM_PARTS)
            note_voice(&sPlayed[part][i], info, channel, channel->envelopeVolume * (info->masterVolume + 1), started);

        volume = channel->envelopeVolume * (info->masterVolume + 1) >> 4;
        channel->envelopeRight = volume * channel->rightVolume >> 8;
        channel->envelopeLeft = volume * channel->leftVolume >> 8;
        mix_channel(info, channel, info->pcmBuffer[0] + offset, info->pcmBuffer[1] + offset);
    }
    if (part < PCM_PARTS)
    {
        for (; i < MIXER_CHANNELS; i++)
            sPlayed[part][i].on = FALSE;
        sPlayedNew[part] = TRUE;
    }

    info->ident = SOUND_IDENT;
}

/* The first thing in VBlank: the next part of the buffer plays. */
void m4a_sound_vsync(void)
{
    struct SoundInfo *info = SOUND_INFO;

    if (info->ident - SOUND_IDENT > 1)
        return;

    if ((s8)(info->dmaCounter - 1) > 0)
        info->dmaCounter--;
    else
        info->dmaCounter = info->dmaPeriod;
}

const s8 *mario_bros_sound_playing(u32 right)
{
    struct SoundInfo *info = SOUND_INFO;

    if (info == NULL || info->samplesPerFrame != MARIO_BROS_FRAME_SAMPLES || info->dmaCounter == 0)
        return NULL;
    return info->pcmBuffer[right ? 0 : 1] + (info->dmaPeriod - info->dmaCounter) * info->samplesPerFrame;
}

/* The game clears the buffer to stop all sound at once. */
static bool32 is_silent(void)
{
    const s8 *left = mario_bros_sound_playing(0);
    const s8 *right = mario_bros_sound_playing(1);
    s32 i;

    for (i = 0; left != NULL && i < MARIO_BROS_FRAME_SAMPLES; i++)
        if (left[i] != 0 || right[i] != 0)
            return FALSE;
    return TRUE;
}

const struct PlayedVoice *mario_bros_voices(void)
{
    static const struct PlayedVoice silence[MIXER_CHANNELS];
    struct SoundInfo *info = SOUND_INFO;
    u32 part;

    if (is_silent())
        return silence;
    part = info->dmaPeriod - info->dmaCounter;
    if (part >= PCM_PARTS || !sPlayedNew[part])
        return NULL;

    sPlayedNew[part] = FALSE;
    return sPlayed[part];
}

/* ==========================================================================
 * Channels
 * ========================================================================== */

static void unlink_channel(void *p)
{
    struct SoundChannel *channel = p;

    if (channel->track == NULL)
        return;

    if (channel->prev != NULL)
        channel->prev->next = channel->next;
    else
        channel->track->channel = channel->next;
    if (channel->next != NULL)
        channel->next->prev = channel->prev;
    channel->track = NULL;
}

static u32 clamp_byte(s32 value)
{
    return value > 0xFF ? 0xFF : value;
}

static void set_channel_volume(struct SoundChannel *channel, struct MusicTrack *track)
{
    s32 pan = (s8)channel->rhythmPan;

    channel->rightVolume = clamp_byte(channel->velocity * (0x80 + pan) * track->volumeRight >> 14);
    channel->leftVolume = clamp_byte(channel->velocity * (0x7F - pan) * track->volumeLeft >> 14);
}

static u32 channel_frequency(struct SoundChannel *channel, struct MusicTrack *track)
{
    s32 key = channel->key + (s8)track->midiKey;
    u32 number = channel->type & TYPE_CGB;

    if (key < 0)
        key = 0;
    return number != 0 ? SOUND_INFO->midiKeyToCgbFreq(number, key, track->pitch)
                       : midi_key_to_freq(channel->wave, key, track->pitch);
}

/* Stops the notes of the track at once. */
void track_stop(struct MusicPlayer *player, struct MusicTrack *track)
{
    struct SoundChannel *channel;

    if (!(track->flags & TRACK_ON))
        return;

    for (channel = track->channel; channel != NULL; channel = channel->next)
    {
        if (channel->status != 0)
        {
            if (channel->type & TYPE_CGB)
                SOUND_INFO->cgbOscOff(channel->type & TYPE_CGB);
            channel->status = 0;
        }
        channel->track = NULL;
    }
    track->channel = NULL;
}

/* ==========================================================================
 * The commands of the songs
 * ========================================================================== */

static u32 next_byte(struct MusicTrack *track)
{
    return *track->command++;
}

static void ply_fine(struct MusicPlayer *player, struct MusicTrack *track)
{
    struct SoundChannel *channel;

    for (channel = track->channel; channel != NULL; channel = channel->next)
    {
        if (channel->status & CHANNEL_ON)
            channel->status |= CHANNEL_STOP;
        unlink_channel(channel);
    }
    track->flags = 0;
}

static void ply_goto(struct MusicPlayer *player, struct MusicTrack *track)
{
    const u8 *p = track->command;

    track->command = (u8 *)(uptr)(p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24);
}

static void ply_patt(struct MusicPlayer *player, struct MusicTrack *track)
{
    if (track->patternLevel >= 3)
    {
        ply_fine(player, track);
        return;
    }

    track->patternStack[track->patternLevel++] = track->command + 4;
    ply_goto(player, track);
}

static void ply_pend(struct MusicPlayer *player, struct MusicTrack *track)
{
    if (track->patternLevel != 0)
        track->command = track->patternStack[--track->patternLevel];
}

static void ply_rept(struct MusicPlayer *player, struct MusicTrack *track)
{
    u32 count = next_byte(track);

    if (count != 0 && ++track->repeats >= count)
    {
        track->repeats = 0;
        track->command += 4;
        return;
    }
    ply_goto(player, track);
}

static void ply_prio(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->priority = next_byte(track);
}

static void ply_tempo(struct MusicPlayer *player, struct MusicTrack *track)
{
    player->tempoSong = next_byte(track) * 2;
    player->tempo = player->tempoSong * player->tempoScale >> 8;
}

static void ply_keysh(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->keyShift = next_byte(track);
    track->flags |= TRACK_PITCH_CHANGED;
}

/* Which parts of an instrument are what depends on its kind, so the conversion of the ROM leaves them alone. */
static struct RomTone read_tone(const struct RomTone *from)
{
#ifdef BIG_ENDIAN_PORT
    u32 address = (u32)from;
    u32 first = rom_data_read_word(address);
    u32 last = rom_data_read_word(address + 8);
    struct RomTone tone = {first, first >> 8, first >> 16, first >> 24, rom_data_read_word(address + 4),
                           last,  last >> 8,  last >> 16,  last >> 24};

    if (!(tone.type & (TYPE_CGB | TYPE_KEY_SPLIT | TYPE_DRUMS)))
    {
        u32 i;

        for (i = 4; i < 16; i += 4)
            *(u32 *)(tone.wave + i) = rom_data_read_word(tone.wave + i);
    }
    return tone;
#else
    return *from;
#endif
}

static void ply_voice(struct MusicPlayer *player, struct MusicTrack *track)
{
#ifdef BIG_ENDIAN_PORT
    struct RomTone tone = read_tone((const struct RomTone *)&player->tones[next_byte(track)]);

    memcpy(&track->tone, &tone, sizeof(tone));
#else
    track->tone = player->tones[next_byte(track)];
#endif
}

static void ply_vol(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->volume = next_byte(track);
    track->flags |= TRACK_VOLUME_CHANGED;
}

static void ply_pan(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->pan = next_byte(track) - 0x40;
    track->flags |= TRACK_VOLUME_CHANGED;
}

static void ply_bend(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->bend = next_byte(track) - 0x40;
    track->flags |= TRACK_PITCH_CHANGED;
}

static void ply_bendr(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->bendRange = next_byte(track);
    track->flags |= TRACK_PITCH_CHANGED;
}

static void clear_modulation(struct MusicTrack *track)
{
    track->modValue = 0;
    track->lfoPhase = 0;
    track->flags |= track->modType == MOD_VIBRATO ? TRACK_PITCH_CHANGED : TRACK_VOLUME_CHANGED;
}

void ply_lfos(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->lfoSpeed = next_byte(track);
    if (track->lfoSpeed == 0)
        clear_modulation(track);
}

static void ply_lfodl(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->lfoDelay = next_byte(track);
}

void ply_mod(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->modDepth = next_byte(track);
    if (track->modDepth == 0)
        clear_modulation(track);
}

static void ply_modt(struct MusicPlayer *player, struct MusicTrack *track)
{
    u32 type = next_byte(track);

    if (track->modType != type)
    {
        track->modType = type;
        track->flags |= TRACK_CHANGED;
    }
}

static void ply_tune(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tune = next_byte(track) - 0x40;
    track->flags |= TRACK_PITCH_CHANGED;
}

static void ply_port(struct MusicPlayer *player, struct MusicTrack *track)
{
    vu8 *reg = &REG_BYTE(0x060 + next_byte(track));

    *reg = next_byte(track);
}

/* The end of a note that was started without a length */
void ply_endtie(struct MusicPlayer *player, struct MusicTrack *track)
{
    struct SoundChannel *channel;

    if (*track->command < 0x80)
        track->key = next_byte(track);

    for (channel = track->channel; channel != NULL; channel = channel->next)
    {
        if ((channel->status & (CHANNEL_START | CHANNEL_ENVELOPE)) && !(channel->status & CHANNEL_STOP) &&
            channel->midiKey == track->key)
        {
            channel->status |= CHANNEL_STOP;
            break;
        }
    }
}

static struct SoundChannel *find_cgb_channel(struct SoundInfo *info, u32 number, u32 priority, struct MusicTrack *track)
{
    struct SoundChannel *channel;

    if (info->cgbChannels == NULL)
        return NULL;

    channel = (struct SoundChannel *)&info->cgbChannels[number - 1]; /* they begin in the same way */
    if (!(channel->status & CHANNEL_ON) || (channel->status & CHANNEL_STOP) || channel->priority < priority ||
        (channel->priority == priority && channel->track >= track))
        return channel;
    return NULL;
}

/* A free channel, else one that is released, else that with the lowest priority, then the one of the last track */
static struct SoundChannel *find_channel(struct SoundInfo *info, u32 priority, struct MusicTrack *track)
{
    struct SoundChannel *found = NULL;
    bool32 released = FALSE;
    s32 i;

    for (i = 0; i < info->channelCount; i++)
    {
        struct SoundChannel *channel = &info->channels[i];

        if (!(channel->status & CHANNEL_ON))
            return channel;

        if (channel->status & CHANNEL_STOP)
        {
            if (!released)
            {
                released = TRUE;
                priority = channel->priority;
                track = channel->track;
                found = channel;
                continue;
            }
        }
        else if (released)
        {
            continue;
        }

        if (channel->priority < priority || (channel->priority == priority && channel->track >= track))
        {
            priority = channel->priority;
            track = channel->track;
            found = channel;
        }
    }

    return found;
}

/* command: number of the length in gClockTable */
void ply_note(u32 command, struct MusicPlayer *player, struct MusicTrack *track)
{
    struct SoundInfo *info = SOUND_INFO;
    struct ToneData tone = track->tone;
    struct SoundChannel *channel;
    u32 key;
    u32 priority;
    u32 pan = 0;

    track->gateTime = gClockTable[command];
    if (*track->command < 0x80)
    {
        track->key = next_byte(track);
        if (*track->command < 0x80)
        {
            track->velocity = next_byte(track);
            if (*track->command < 0x80)
                track->gateTime += next_byte(track);
        }
    }

    key = track->key;
    if (tone.type & (TYPE_KEY_SPLIT | TYPE_DRUMS))
    {
        const struct RomTone *parts = (const struct RomTone *)tone.wave;
        struct RomTone part;
        u32 keys = tone.attack | tone.decay << 8 | tone.sustain << 16 | (u32)tone.release << 24;
        bool32 drums = !(tone.type & TYPE_KEY_SPLIT);

        part = read_tone(parts + (drums ? key : ((const u8 *)(uptr)keys)[key]));
        if (part.type & (TYPE_KEY_SPLIT | TYPE_DRUMS))
            return;

        if (tone.type & TYPE_DRUMS)
        {
            if (part.panSweep & 0x80)
                pan = (part.panSweep - 0xC0) * 2;
            key = part.key;
        }

        tone.type = part.type;
        tone.length = part.length;
        tone.panSweep = part.panSweep;
        tone.wave = (struct WaveData *)(uptr)part.wave;
        tone.attack = part.attack;
        tone.decay = part.decay;
        tone.sustain = part.sustain;
        tone.release = part.release;
    }

    priority = clamp_byte(player->priority + track->priority);
    if (tone.type & TYPE_CGB)
        channel = find_cgb_channel(info, tone.type & TYPE_CGB, priority, track);
    else
        channel = find_channel(info, priority, track);
    if (channel == NULL)
        return;

    unlink_channel(channel);
    channel->prev = NULL;
    channel->next = track->channel;
    if (channel->next != NULL)
        channel->next->prev = channel;
    track->channel = channel;
    channel->track = track;

    track->lfoDelayCounter = track->lfoDelay;
    if (track->lfoDelay != 0)
        clear_modulation(track);
    track_volume_pitch_set(player, track);

    channel->gateTime = track->gateTime;
    channel->midiKey = track->key;
    channel->velocity = track->velocity;
    channel->priority = priority;
    channel->key = key;
    channel->rhythmPan = pan;
    channel->type = tone.type;
    channel->wave = tone.wave;
    channel->attack = tone.attack;
    channel->decay = tone.decay;
    channel->sustain = tone.sustain;
    channel->release = tone.release;
    channel->echoVolume = track->echoVolume;
    channel->echoLength = track->echoLength;
    set_channel_volume(channel, track);

    if (tone.type & TYPE_CGB)
    {
        struct CgbChannel *cgb = (struct CgbChannel *)channel;

        cgb->length = tone.length;
        cgb->sweep = (tone.panSweep & 0x80) || !(tone.panSweep & 0x70) ? 8 : tone.panSweep;
    }

    channel->frequency = channel_frequency(channel, track);
    channel->status = CHANNEL_START;
    track->flags &= 0xF0;
}

/* ==========================================================================
 * The music players
 * ========================================================================== */

void mario_bros_clear(void *p, u32 size)
{
    u8 *bytes = p;

    while (size != 0)
        bytes[--size] = 0;
}

void copy_jump_table(void **table)
{
    s32 i;

    for (i = 0; i < MPLAY_FUNCTIONS; i++)
        table[i] = ply_fine;

    table[1] = ply_goto;
    table[2] = ply_patt;
    table[3] = ply_pend;
    table[4] = ply_rept;
    table[9] = ply_prio;
    table[10] = ply_tempo;
    table[11] = ply_keysh;
    table[12] = ply_voice;
    table[13] = ply_vol;
    table[14] = ply_pan;
    table[15] = ply_bend;
    table[16] = ply_bendr;
    table[17] = ply_lfos;
    table[18] = ply_lfodl;
    table[19] = ply_mod;
    table[20] = ply_modt;
    table[23] = ply_tune;
    table[27] = ply_port;
    table[MPLAY_UNLINK_CHANNEL] = unlink_channel;
}

static void step_vibrato(struct MusicTrack *track)
{
    s32 value;

    if (track->lfoSpeed == 0 || track->modDepth == 0)
        return;

    if (track->lfoDelayCounter != 0)
    {
        track->lfoDelayCounter--;
        return;
    }

    track->lfoPhase += track->lfoSpeed;
    value = (s8)(track->lfoPhase - 0x40) >= 0 ? 0x80 - track->lfoPhase : (s8)track->lfoPhase;
    value = track->modDepth * value >> 6;
    if ((u8)value != (u8)track->modValue)
    {
        track->modValue = value;
        track->flags |= track->modType == MOD_VIBRATO ? TRACK_PITCH_CHANGED : TRACK_VOLUME_CHANGED;
    }
}

/* Returns FALSE when the track has ended. */
static bool32 run_commands(struct SoundInfo *info, struct MusicPlayer *player, struct MusicTrack *track)
{
    while (track->wait == 0)
    {
        u32 command = *track->command;

        if (command < 0x80)
        {
            command = track->runningStatus;
        }
        else
        {
            track->command++;
            if (command >= 0xBD)
                track->runningStatus = command;
        }

        if (command >= 0xCF)
        {
            info->plyNote(command - 0xCF, player, track);
        }
        else if (command > 0xB0)
        {
            player->command = command - 0xB1;
            ((PlyFunc)info->jumpTable[player->command])(player, track);
            if (track->flags == 0)
                return FALSE;
        }
        else
        {
            track->wait = gClockTable[command - 0x80];
        }
    }

    return TRUE;
}

static void step_track(struct SoundInfo *info, struct MusicPlayer *player, struct MusicTrack *track)
{
    struct SoundChannel *channel;

    for (channel = track->channel; channel != NULL; channel = channel->next)
    {
        if (!(channel->status & CHANNEL_ON))
            unlink_channel(channel);
        else if (channel->gateTime != 0 && --channel->gateTime == 0)
            channel->status |= CHANNEL_STOP;
    }

    if (track->flags & TRACK_START)
    {
        mario_bros_clear(track, OFFSET_OF(struct MusicTrack, command));
        track->flags = TRACK_ON;
        track->bendRange = 2;
        track->volumeX = 64;
        track->lfoSpeed = 22;
        track->tone.type = 1;
    }

    if (!run_commands(info, player, track))
        return;

    track->wait--;
    step_vibrato(track);
}

static void update_track(struct MusicPlayer *player, struct MusicTrack *track)
{
    struct SoundChannel *channel;

    track_volume_pitch_set(player, track);
    for (channel = track->channel; channel != NULL; channel = channel->next)
    {
        struct CgbChannel *cgb = channel->type & TYPE_CGB ? (struct CgbChannel *)channel : NULL;

        if (!(channel->status & CHANNEL_ON))
        {
            unlink_channel(channel);
            continue;
        }

        if (track->flags & TRACK_VOLUME_CHANGED)
        {
            set_channel_volume(channel, track);
            if (cgb != NULL)
                cgb->changed |= CGB_VOLUME_CHANGED;
        }
        if (track->flags & TRACK_PITCH_CHANGED)
        {
            channel->frequency = channel_frequency(channel, track);
            if (cgb != NULL)
                cgb->changed |= CGB_PITCH_CHANGED;
        }
    }
    track->flags &= 0xF0;
}

static void run_player(struct SoundInfo *info, struct MusicPlayer *player)
{
    u32 counter;
    s32 i;

    if (player->status & PLAYER_PAUSED)
        return;
    fade_out_body(player);
    if (player->status & PLAYER_PAUSED)
        return;

    for (counter = player->tempoCounter + player->tempo; counter >= TICK; counter = player->tempoCounter - TICK)
    {
        u32 playing = 0;

        player->tempoCounter = counter;
        for (i = 0; i < player->trackCount; i++)
        {
            if (player->tracks[i].flags & TRACK_ON)
            {
                playing |= 1 << i;
                step_track(info, player, &player->tracks[i]);
            }
        }

        player->clock++;
        if (playing == 0)
        {
            player->status = PLAYER_PAUSED;
            return;
        }
        player->status = playing;
    }
    player->tempoCounter = counter;

    for (i = 0; i < player->trackCount; i++)
        if ((player->tracks[i].flags & TRACK_ON) && (player->tracks[i].flags & TRACK_CHANGED))
            update_track(player, &player->tracks[i]);
}

/* One frame of the player and of those behind it in the list */
void mplay_main(struct MusicPlayer *player)
{
    if (player->ident != SOUND_IDENT)
        return;
    player->ident++;

    if (player->nextMain != NULL)
        player->nextMain(player->nextPlayer);
    run_player(SOUND_INFO, player);

    player->ident = SOUND_IDENT;
}
