#ifndef FROST_DUALECHO_H
#define FROST_DUALECHO_H
/* DUALECHO: two independent delay lines, A and B, side by side (the GP-200 "Dual Echo" idea,
 * Frost's own code). Each line has its own TIME and F.BACK and feeds only itself.
 *  - Stereo: A fully left, B fully right. The mid carries (A + B) / 2 and the side (A - B) / 2
 *    (engine/stereo.h), so left = A, right = B, and mono = (left + right) / 2 = (A + B) / 2.
 *  - Ring: the delay workspace in two equal halves of 11,024 int16 words (A, B) with one write
 *    index; scale 8192 (+/- 4.0), saturated, truncated toward zero (repeats die to exact zero).
 *  - QUALITY: HQ runs the lines at 24,000 Hz (frost_dr_*, delay.h): TIME tops out at 500 ms.
 *    STD (the default) at 12,000 Hz (two poles at 3.8 kHz, each pair's mean in, back out by
 *    linear interpolation and one pole at 5 kHz, as TAPE STD): TIME up to 1,000 ms, darker.
 *  - TONE: one one-pole low-pass in each loop, 1.2 kHz .. 9 kHz (STD 1.2 .. 4.5 kHz).
 *  - TIME glides like TAPE's (a 1/512 slew, at most 2 samples a step in HQ, 1 in STD) with a
 *    linearly interpolated read, so turning it bends the repeats, no click.
 *  - A reset or a QUALITY change clears both lines in pieces over 1,378 samples (31 ms, dry only).
 * MIX is a full crossfade: 0 dry, 100 only the echoes.
 * Parameters: TIME A, TIME B 20..1000 ms, F.BACK A, F.BACK B (0 .. 0.95), TONE, MIX, TAIL,
 * QUALITY STD/HQ. No libm, no divide in the sample loop. */
#include "../delay/delay.h"
#define DE_LINE_WORDS 11024u
typedef char FrostDualEchoFits[(2u*DE_LINE_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;        /* first member: engine/effect.c sets it like TAPE's */
    unsigned pos,valid;      /* one write index for both lines; words recorded so far */
    unsigned clear;          /* samples of the reset clear done */
    unsigned hq,ph;          /* QUALITY the lines were cleared for; STD: which half of the pair */
    float dist[2],lp[2];     /* each line's gliding distance (0 = not set yet) and TONE state */
    float za[2],uh,ol[2],zi[2];   /* STD: input anti-alias, first half of the pair; mid and side */
} FrostDualEcho;
void frost_dualecho_reset(FrostDualEcho *s);
float frost_dualecho_sample(FrostDualEcho *s,float x,const float *p);
void frost_dualecho_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
