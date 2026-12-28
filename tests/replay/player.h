#ifndef GUARD_REPLAY_PLAYER_H
#define GUARD_REPLAY_PLAYER_H

#define SPELL_SCRIPT 0x82957D0
#define SPELL_LENGTH 48

/* run.py has the same numbers. */
enum
{
    ORDER_STRONG   = 1, /* HP, POW and DEF: at least these */
    ORDER_SPELL    = 6, /* form of the Magikoopas' script */
    ORDER_ORDINARY = 7, /* only the bot: HP, POW and DEF, BP */
    ORDER_ATTACKS  = 8, /* only the bot: all Bros. Attacks */
    ORDER_OLD      = 100, /* whether battles run as when the first part was recorded */
    ORDER_REPORT   = 101, /* every so many frames, from this one on */
    ORDER_LOOK     = 102, /* pictures every so many frames, of a view of this width and height, and some sound */
    ORDER_SHOW     = 103, /* the whole picture of this frame */
    ORDER_END      = 110
};

extern unsigned int gReplaySum;

void state_sum(void);

/* Pictures and sound. gPictureSum: of the picture that was given; gSoundSum: of all since it was set, while gHears */
void state_look(const unsigned short *picture);
extern int gDraws;
extern int gHears;
extern unsigned int gPictureSum;
extern unsigned int gSoundSum;
void state_describe(char *to);
void state_order(int order, int a, int b, int c);

#endif /* GUARD_REPLAY_PLAYER_H */
