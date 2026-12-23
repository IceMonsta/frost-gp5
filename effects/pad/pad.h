#ifndef FROST_PAD_H
#define FROST_PAD_H
/* PAD (Synth Pad): FREEZE's held pad at half rate, with AUTO captures and a swept resonant filter.
 * Its own effect and overlay module, not a FREEZE upgrade: the two new controls made FREEZE's module
 * 756 bytes bigger (arm-none-eabi-gcc 13.2), over the 300-byte limit in the plan, so FREEZE stays as it was.
 *
 *  - The same pad as FREEZE (effects/freeze/freeze.h): two rings, four grains a quarter apart (two
 *    forwards, two backwards), the level pulled to the capture's, the allpass cloud, TONE, the 100 Hz
 *    high-pass, RISE / FALL, STACK, STEREO side. The dry guitar always passes at unity.
 *  - Half rate: the whole pad runs at 24,000 Hz (frost_dr_*, as DD-3, TAPE and GRAIN ECO), so a ring of
 *    8,192 samples holds 372 ms and the work is about half of FREEZE's. TONE stops at 11 kHz.
 *  - AUTO ON: the pad stays on, and each new pick attack (a fast follower of the input jumping over
 *    twice a slow one, 200 ms, and over -40 dB) captures again 100 ms later, with the crossfade of a new
 *    HOLD. HOLD ON while AUTO is on keeps the pad that is sounding.
 *  - SWEEP: a resonant low-pass on the pad (Chamberlin; Q 0.77 .. 2.5 as SWEEP grows) whose cutoff an LFO
 *    (SPEED, 0.05 .. 5 Hz, triangle) moves from 3 kHz down to 5 x SWEEP octaves lower. SWEEP 0: no filter.
 *  - After a reset the workspace holds another effect's words: it is cleared in pieces over the first
 *    1,024 samples (dry only meanwhile), as FREEZE does.
 * Parameters (library human units): 0 HOLD OFF/ON, 1 RISE, 2 FALL, 3 TONE, 4 LEVEL 0..100, 5 FOOT (the
 * controller's, as FREEZE's), 6 STACK OFF/ON, 7 AUTO OFF/ON, 8 SWEEP 0..100, 9 SPEED 0..100.
 * No libm, no divide in the sample loop except the level follower's one every 64 core samples. */
#include "../delay/delay.h"
#define FROST_PAD_LEN 8192u                    /* core samples a ring (power of two): 372 ms */
#define FROST_PAD_GRAIN 4096u                  /* core samples a grain (power of two) */
#define FROST_PAD_SPREAD_BITS 12u              /* grain starts: 0 .. 4,095 = LEN - GRAIN */
#define FROST_PAD_WAIT 2400u                   /* HOLD to capture: 100 ms */
#define FROST_PAD_AP1 241u                     /* 11 ms (prime) */
#define FROST_PAD_AP2_DELAY 373u               /* 17 ms (prime), swept */
#define FROST_PAD_AP2 (FROST_PAD_AP2_DELAY+8u) /* its ring, with room for the sweep */
#define FROST_PAD_WORDS (2u*FROST_PAD_LEN+FROST_PAD_AP1+FROST_PAD_AP2)
typedef char FrostPadRingFits[(FROST_PAD_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef char FrostPadGrainFits[((1u<<FROST_PAD_SPREAD_BITS)+FROST_PAD_GRAIN<=FROST_PAD_LEN)?1:-1];
typedef struct {
    FrostDelay *ring;      /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned rec,play,seam,oseam,gph,a1,a2;   /* as FREEZE's */
    unsigned clear;        /* output samples of the reset clear done (1,024 = ready) */
    unsigned hold;         /* HOLD (or AUTO) in the last core sample */
    unsigned pend,fill,tail,rng;
    uint16_t start[4];
    float env,oenv,ostep,tone,hp,side,lfo,ref,want,power,gain,aim,fb;   /* as FREEZE's */
    float fast,slow;       /* AUTO: the attack detector's two followers of |input| */
    float slp,sbp,slfo;    /* SWEEP: the low-pass's two states and its LFO phase */
    unsigned armed;        /* AUTO: the last attack has died down */
} FrostPad;
void frost_pad_reset(FrostPad *s);
float frost_pad_sample(FrostPad *s,float x,const float *p);
void frost_pad_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
#endif
