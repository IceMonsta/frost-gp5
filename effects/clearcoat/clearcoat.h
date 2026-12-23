#ifndef FROST_CLEARCOAT_H
#define FROST_CLEARCOAT_H
/* CLEARCOAT: a port of Airwindows ClearCoat (Chris Johnson, MIT license; see
 * THIRD_PARTY_NOTICES.md and the header of clearcoat.c) to the GP-5: a very
 * dense, short studio room / ambience.
 *
 * Topology (the original's left channel, kept): sixteen delay lines in four
 * serial groups of four (A..D, E..H, I..L, M..P). The first group's lines are
 * fed by the input plus the feedback; each later group by the previous
 * group's 4x4 Householder mix. The last group's reads (line M softened by
 * the original's 3:1 "mulch" average with its previous read) make the wet
 * sum and, Householder-mixed again, the feedback into the first group.
 * The original's matrices are unnormalized (2 x_i - sum, gain 2 a group);
 * here every one is the orthogonal I - 0.5 * ones (half the original), so no
 * line carries more than the input's level: the feedback gain 1/24 becomes
 * 16/24 = 2/3 and the output sum /8 becomes 1 (the same transfer function).
 * After the sum: the original's +/- 1 clamp and its SubTight low tightener
 * (four one-poles at 0.75, sine-free: its sin() of arguments under 0.02 and
 * its 1 % level-dependent pole are dropped), then MIX.
 *
 * SELECT (0..16) picks one of the original's seventeen room tables (seat
 * counts in the labels, 5..203 ms of line delays). Every line delay is the
 * table's sample count at 44,100 Hz, so the core runs at the full rate: the
 * per-line maxima over all tables take 19,424 of the 22,088 ring words (int16,
 * +/- 4.0 full scale, truncated toward zero). A SELECT change fades the wet
 * out over 64 samples, then clears the ring as a reset does (the original
 * also clears its buffers on a change).
 *
 * Stereo (OUTPUT MODE STEREO, engine/stereo.h): one network only. Mid is the
 * wet sum; side is the orthogonal (+ - + -) combination of the same four
 * reads, so left + right is the mono output exactly. In MONO nothing extra
 * is computed.
 *
 * After a reset (or SELECT change) the ring is cleared in pieces over the
 * first 1,024 samples (dry only meanwhile), like SHIMMER/FREEZE/VERBITY2.
 * MIX is a full crossfade (0 dry, 100 all wet; the original's 0.5 = both at
 * full level is not kept). TAIL is handled by the engine (engine/effect.c).
 * QUALITY (after TAIL): STD (0, the default) runs the same network at 24,000 Hz (frost_dr_in /
 * frost_dr_out, as REVERB STD; delays halve, (d + 1) >> 1 with a minimum of 2, on one pointer over a
 * 16,384-word window), HQ (1) at 48,000 Hz. SubTight stays at 48,000 Hz after the output resampler.
 * Changing QUALITY fades and clears the ring as a SELECT change does. The tank works in ring units
 * (+/- 8192 = +/- 1.0): the input is scaled once, the lines store and load the integers directly,
 * and the sum is scaled back once before the clamp (power-of-two scalings: bit-identical to the
 * unscaled arithmetic).
 * Parameters (library human units): SELECT 0..16, MIX 0..100, TAIL OFF/ON, QUALITY STD/HQ.
 * No sine, no divide in the core loop, no out-of-line calls per sample; the
 * SubTight states under 1e-20 are zeroed once a block (silence is exact zero).
 *
 * --------------------------------------------------------------------------
 * MIT License
 *
 * Copyright (c) 2011 Airwindows (Chris Johnson)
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
#define FROST_CLEARCOAT_SELECTS 17u
#define FROST_CLEARCOAT_LINES 16u
/* Ring words (HQ: per-line positions; STD uses the first 16,384): the sum over the sixteen lines of (largest delay over all SELECTs + 1). */
#define FROST_CLEARCOAT_WORDS 21141u
typedef char FrostClearcoatRingFits[(FROST_CLEARCOAT_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;          /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    float fb[4];               /* feedback into lines A..D (already x 2/3) */
    unsigned short pos[16];    /* per-line write positions */
    float pm;                  /* line M's previous read (the original's prevMulch) */
    float st[4];               /* SubTight one-poles */
    unsigned clear;            /* samples of the reset clear done (1,024 = ready) */
    float sh[3];               /* STD: the side's half-rate history (frost_dr_out) */
    unsigned t;                /* STD: the pointer (core steps, counts up; the lines sit at base - t) */
    unsigned char hq;          /* QUALITY the network runs (1 = HQ 48,000 Hz, 0 = STD 24,000 Hz) */
    unsigned char sel;         /* SELECT the network runs */
    unsigned char fade;        /* SELECT change: wet fade-out samples left (0 = none) */
} FrostClearcoat;
void frost_clearcoat_reset(FrostClearcoat *s);
float frost_clearcoat_sample(FrostClearcoat *s,float x,const float *p);
void frost_clearcoat_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
float frost_clearcoat_ring_sample(FrostClearcoat *s,float x,const float *p);   /* the pedal's kernel beside a tail delay (delay.h FROST_RING_PARTS) */
void frost_clearcoat_ring_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
#endif
