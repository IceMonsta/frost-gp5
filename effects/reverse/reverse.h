#ifndef FROST_REVERSE_H
#define FROST_REVERSE_H
/* REVERSE: a reverse reverb, the late-80s rack sound behind dream-pop and shoegaze. Each note
 * comes back as a wash that swells up over TIME and stops dead, instead of decaying.
 * Frost's own code: no feedback anywhere, so it can never run away or ring on.
 *  - Rates (QUALITY): HQ runs the wash at 24,000 Hz on the delay-class ring's half-rate path
 *    (frost_dr_*, delay.h); STD at 12,000 Hz (two poles at 3.8 kHz, each pair's mean in, back
 *    out by linear interpolation and one pole at 5 kHz, as LOFI), about half the work and a
 *    darker top. Both take the chain's one delay memory (int16, as TAPE and SHIMMER).
 *  - Diffusion: two allpasses before the line (HQ 5, 10 ms; STD 5, 10 ms; g 0.68) turn each
 *    note into a cloud, so every tap is a smear rather than an echo.
 *  - Swell: taps spread over TIME (100 .. 700 ms), the last at TIME itself; HQ sixteen, closer
 *    together in the second half, STD twelve. Their gains rise towards the last, the shape set
 *    by SHAPE (0 = all equal, a gated reverb; 100 = 0.2 f + 0.8 f^2, the reverse swell, f the
 *    tap's place in TIME) and carry fixed, irregular signs (no comb, no machine-gun). The gains
 *    are normalised so the wash is about as loud as the guitar whatever SHAPE.
 *  - After the taps: allpasses that blur the steps between taps (HQ 6, 13 ms; STD 6 ms;
 *    g 0.68), then TONE, a one-pole low-pass (1 .. 9 kHz; STD tops out near 5 kHz).
 *  - TIME glides (at most 0.73 ms of TIME a block), so turning it bends the wash, no click.
 *  - Ring words: one 16,384-word ring with one pointer for the diffusers and the line (each
 *    index is one mask); after a reset or a QUALITY change it is cleared in pieces over the
 *    first 1,024 samples (23 ms, dry only meanwhile).
 * MIX is a full crossfade: 0 dry, 100 all wash.
 * Parameters (library human units): TIME 100..700 ms, SHAPE, MIX, TONE 0..100, QUALITY STD/HQ.
 * No libm, no divide in the sample loop. */
#include "../delay/delay.h"
#define FROST_REVERSE_WORDS 16384u               /* ring words used (power of two) */
#define FROST_REVERSE_TAPS 16u                   /* HQ; STD uses 12 */
typedef char FrostReverseRingFits[(FROST_REVERSE_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;      /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned n;            /* the ring's pointer (one step per core sample) */
    unsigned clear;        /* samples of the reset clear done (1,024 = ready) */
    unsigned hq;           /* QUALITY the ring was cleared for */
    unsigned ph;           /* STD: which half of the pair */
    float time;            /* TIME in core samples, gliding (0 = not set yet) */
    float lp;              /* TONE's state */
    float za[2],uh,ol,zi;  /* STD: input anti-alias, first half of the pair, last output, image pole */
} FrostReverse;
void frost_reverse_reset(FrostReverse *s);
float frost_reverse_sample(FrostReverse *s,float x,const float *p);
void frost_reverse_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
float frost_reverse_ring_sample(FrostReverse *s,float x,const float *p);   /* the pedal's kernel beside a tail delay (delay.h FROST_RING_PARTS) */
void frost_reverse_ring_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
#endif
