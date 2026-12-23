#ifndef FROST_TAPE_H
#define FROST_TAPE_H
#include "../delay/delay.h"
/* TAPE: mono tape echo. QUALITY (parameter 7, after TAIL): 0 = HQ, the echo at 24,000 Hz with a
 * two-pole AGE low-pass; 1 = STD, the echo at 12,000 Hz (two poles at 3.8 kHz in, each pair's
 * mean, linear interpolation and one pole at 5 kHz out, as LOFI) with a one-pole AGE low-pass:
 * a darker, vintage top for about half the DSP. A QUALITY change restarts the tape (empty). */
typedef struct {
    FrostDelay *ring;      /* first member: SHIMMER, FREEZE, REVERSE and LOFI find their ring here too */
    float distance,phase,flutter,lp[2],hp;
    unsigned q,ph;         /* QUALITY the tape was started for; STD: which half of the pair */
    float za[2],uh,ol,zi;  /* STD: input anti-alias, first half of the pair, last echo, image pole */
    FrostRingView v;       /* the ring view as a tail delay beside a ring owner (delay.h, 2026-12-20) */
} FrostTape;
void frost_tape_reset(FrostTape *s);
float frost_tape_sample(FrostTape *s,float x,const float *p);
void frost_tape_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
float frost_tape_ring_sample(FrostTape *s,float x,const float *p);   /* the pedal's kernel with the tail path (delay.h FROST_RING_PARTS) */
void frost_tape_ring_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
#endif
