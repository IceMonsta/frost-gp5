#ifndef FROST_VERBITY2_H
#define FROST_VERBITY2_H
/* VERBITY2: a port of Airwindows Verbity2 (Chris Johnson, MIT license; see
 * THIRD_PARTY_NOTICES.md and the header of verbity2.c) to the GP-5.
 *
 * Topology (the original, kept): five serial groups of five feedback delay
 * lines each, cross-coupled by 5x5 Householder matrices
 * (y_i = 3*x_i - 2*sum of the other four). The first group's lines are fed
 * by the input plus softened, nonlinearly regenerated feedback
 * (regen * fb * (1 - |fb * regen|)); each later group's lines are fed by the
 * previous group's Householder outputs. The wet output is 0.0016 times the
 * sum of the last group's reads, low-passed (TONE), then crossfaded with
 * the dry by MIX.
 *
 * Rates (QUALITY): HQ (0, the value pre-QUALITY presets carry) runs the
 * network at 22,050 Hz, the original's own undersampled rate (input
 * decimated with frost_dr_in, wet interpolated back with frost_dr_out).
 * STD (1) runs the same network at 12,000 Hz (two poles at 3.8 kHz in,
 * each half-rate pair's mean into the core, linear interpolation and one
 * pole at 5 kHz out, as REVERSE/TAPE STD), about half the work and a
 * darker top; the same partition is reused (effective lengths halve, same
 * times). Changing QUALITY clears the ring again. Both take the chain's
 * one delay memory (int16, as SHIMMER/FREEZE).
 *
 * SIZE scales every line length (0.1x at 0 to 1.0x at 100, as the original);
 * the partition is fixed at the SIZE=100 lengths (HQ samples), scaled by
 * 0.61 so all 25 lines fit the 22,088-word delay ring (20,495 words used).
 * DECAY is the regeneration amount. TONE inverts the original Darkness
 * ("mulch"): 0 = dark, 100 = bright; it drives the input high-pass, the
 * feedback softening one-pole and the output low-pass. The original's
 * random feedback interpolation (fpd) is replaced by that fixed one-pole;
 * its 32-bit dither is dropped (the int16 ring truncates toward zero).
 *
 * Stereo (OUTPUT MODE STEREO, engine/stereo.h): one network only. Mid is
 * the wet sum above; side is the orthogonal combination of the same five
 * last-group reads, so left + right is the mono output exactly. In MONO
 * nothing extra is computed.
 *
 * After a reset (or a QUALITY change) the ring is cleared in pieces over
 * the first 1,024 samples (dry only meanwhile), like SHIMMER/FREEZE.
 *
 * Parameters (library human units): SIZE, DECAY, TONE, MIX 0..100, TAIL
 * OFF/ON, QUALITY HQ/STD.
 * No sine, no divide in the core loop, no out-of-line calls per sample.
 *
 * --------------------------------------------------------------------------
 * MIT License
 *
 * Copyright (c) 2023 Airwindows (Chris Johnson)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND
 * OTHER DEALINGS IN THE SOFTWARE.
 * --------------------------------------------------------------------------
 */
#include "../delay/delay.h"
/* Partition maxima at 22,050 Hz (SIZE=100, HQ): the original 44.1 kHz lengths
 * halved, then scaled by 0.61 to primes so all 25 lines fit the ring. */
#define FROST_VERBITY2_WORDS 20520u
typedef char FrostVerbity2RingFits[(FROST_VERBITY2_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;          /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    float hp,lp,sl;            /* input high-pass, output low-pass and side low-pass states */
    float fb[5],pv[5];         /* softened feedbacks and their previous values */
    float za[2],uh,ol,zi;      /* STD: input anti-alias, first half of the pair, last output, image pole */
    unsigned short pos[25];    /* per-line write positions (core steps) */
    unsigned clear;            /* samples of the reset clear done (1,024 = ready) */
    unsigned hq;               /* QUALITY the ring was cleared for (1 = HQ) */
    unsigned ph;               /* STD: which half of the pair */
} FrostVerbity2;
void frost_verbity2_reset(FrostVerbity2 *s);
float frost_verbity2_sample(FrostVerbity2 *s,float x,const float *p);
void frost_verbity2_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
float frost_verbity2_ring_sample(FrostVerbity2 *s,float x,const float *p);   /* the pedal's kernel beside a tail delay (delay.h FROST_RING_PARTS) */
void frost_verbity2_ring_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
#endif
