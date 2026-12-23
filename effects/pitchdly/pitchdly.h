#ifndef FROST_PITCHDLY_H
#define FROST_PITCHDLY_H
/* PITCHDLY ("PITCH DELAY"): a port of Airwindows PitchDelay (Chris Johnson, MIT license; see
 * THIRD_PARTY_NOTICES.md and the header of pitchdly.c) to the GP-5: an echo whose repeats
 * are pitch shifted, through a resonant band-pass in the feedback loop.
 *
 * The original, kept: the write head moves through the ring SPEED samples per input step
 * (filling the gaps by linear interpolation), so the echo time is the ring over SPEED; two
 * read taps half a cycle apart sweep away from the write head and are crossfaded by a
 * raised cosine, a classic two-tap pitch shifter inside the delay; the pitch ratio is
 * 1 + 0.002 v |v|, v = (PITCH - 50) x 0.618, so PITCH 50 is no shift, about 86 an octave
 * up, about 24 an octave down, about 14 frozen (the repeats hold still) and below that the
 * repeats play backwards. The taps' sum is soft clipped by a sine (the regeneration, so the
 * loop cannot run away: REGEN can go past unity and stays bounded), fed back through a
 * band-pass (FREQ, RESO), and the echo comes out through the same band-pass, 1.618 x the Q.
 * MIX 50 is full dry and full wet (the original's dry/wet: 0 dry only, 100 wet only).
 *
 * Changed for the pedal:
 *  - the ring is 16,384 int16 words of the delay workspace at the 24,000 Hz delay rate
 *    (frost_dr_*, delay.h): TIME 100 is 743 ms (the original reaches 2 s), TIME 0 is
 *    35 ms; TIME runs the other way from the original's knob (higher = longer).
 *  - FREQ's band-pass tops out at 9.3 kHz (the half-rate ring's limit).
 *  - the taps' window is capped at 95 % of the ring: at short times with a big shift the
 *    crossfade cycles faster than the original's (grainier).
 *  - mono (the original is two identical channels); sin and tan are polynomials, tan once
 *    a block.
 *  - after a reset the ring is cleared in pieces over the first 1,024 samples (23 ms, the
 *    wet path silent meanwhile), as LOFI does.
 * Parameters (library human units): TIME, REGEN, FREQ, RESO, PITCH, MIX 0..100.
 * No libm, no divide in the sample loop. Filter states under 1e-20 are zeroed each step. */
#include "../delay/delay.h"
#define FROST_PITCHDLY_WORDS 16384u              /* ring words used (power of two) */
typedef char FrostPitchdlyRingFits[(FROST_PITCHDLY_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;      /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned clear;        /* samples of the reset clear done (1,024 = ready) */
    float head;            /* write head, ring words (moves down) */
    float prev;            /* last sample written (the interpolation's start) */
    float regen;           /* sin of the last taps' sum */
    float phase;           /* the taps' sweep, 0..1 */
    float rz[2],oz[2];     /* feedback and output band-pass states */
} FrostPitchdly;
void frost_pitchdly_reset(FrostPitchdly *s);
float frost_pitchdly_sample(FrostPitchdly *s,float x,const float *p);
void frost_pitchdly_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
