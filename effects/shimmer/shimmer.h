#ifndef FROST_SHIMMER_H
#define FROST_SHIMMER_H
/* SHIMMER: a shimmer reverb. A smooth plate whose tail climbs an octave each time it goes
 * round, so held chords bloom into a high, glassy pad (the "shimmer" of ambient guitar).
 * Frost's own code on the plate topology Jon Dattorro published ("Effect Design, Part 1",
 * JAES 1997), built to cost about 1.5 TAPEs: it rides the delay-class ring's 24,000 Hz
 * path (frost_dr_*, delay.h), so it takes the chain's one delay memory, and its tank runs at
 * 12,000 Hz (each pair's mean in, linear interpolation out).
 *  - Two rates: the tank runs at 12,000 Hz (each pair's mean in, linear interpolation out),
 *    the octave at 24,000 Hz so its top reaches 9 kHz instead of 4.
 *  - Input: two poles at 4 kHz at 24,000 Hz before the pair mean (no guitar treble folding
 *    back as inharmonic ringing), then two long allpass diffusers (22, 39 ms) make the
 *    attack swell (dry only).
 *  - Tank: two cross-fed branches, each a modulated allpass, a long delay, a one-pole damping
 *    low-pass (TONE), a fixed allpass and a second delay; DECAY scales both halves, SIZE the
 *    four delays (55..100 % of 142, 120, 133, 102 ms). Two parabolic LFOs at unrelated rates
 *    (0.73, 0.51 Hz) move the two first allpasses (+/- 0.5 ms, up to about 5 cents, the
 *    detune gliding through zero rather than held), so no mode stays put long enough to
 *    ring metallic. Line lengths are primes. A one-pole low cut at 40 Hz on the tank's input
 *    (no DC or rumble going round). Output: four late taps per channel spread over both
 *    branches (after Dattorro's, signs mixed; 25..81 % of each line, so the pad blooms rather
 *    than slaps, and the tail is denser than with two); the output comes back to
 *    24,000 Hz by linear interpolation, then two poles at 4.5 kHz hold down its images
 *    (12,000 Hz - f, inharmonic: a cymbal-like edge).
 *  - Shimmer: the tank's two branch ends, interpolated to 24,000 Hz, go into a pitch buffer
 *    read back an octave up (two 186 ms grains at double speed, equal-power crossfade; each
 *    grain restarts 0..46 ms further back at random, so the two heads' overlap, a small
 *    comb, moves instead of repeating every 186 ms),
 *    high-passed at 300 Hz, diffused by two allpasses (13, 21 ms; the second swept +/- 0.7 ms
 *    by the 0.51 Hz LFO) and low-passed at 3..9 kHz (TONE). Voiced like the classic
 *    shimmer: the plain reverb stays the body (SHIMMER 100 only takes it to 75 %); the
 *    octave, under 3.2 kHz, is fed back into both tank branches over the whole knob, so it
 *    climbs octave by octave from inside the reverb, and only a halo of it (up to 0.2) is
 *    heard directly: it is heard through the reverb, not raw in front of it. DECAY gives back 3 % at full SHIMMER so the loop stays under unity.
 *  - DECAY: tank gain 0.45 at 0, 0.92 at 78, 0.96 at 100 (a curve: most of the knob is in
 *    the long, pad-like range).
 *  - Ring words: two 8,192-word circular rings, the tank's (quarter-rate pointer) and the
 *    pitch buffer's (half-rate pointer), then a 2,048-word ring for the octave's diffusers
 *    (half-rate pointer), so every index is one mask. After a reset all are cleared in
 *    pieces over the first 1,024 samples (23 ms, no wet meanwhile).
 *  - QUALITY HQ: the octave's two grains twice as long (372 ms, the whole pitch ring), so
 *    it crossfades half as often: fewer seams (each a small comb while two copies of the
 *    tail overlap) and a steadier octave, closer to a clean pitch shifter (no restart jitter:
 *    the grains already span the whole ring). A little more DSP
 *    than STD (out of line, in the overlay, so STD keeps its size); changing QUALITY clears
 *    the rings again (23 ms without wet).
 * MIX is a full crossfade: 0 dry, 100 all wet.
 * Stereo (OUTPUT MODE STEREO, engine/stereo.h): left is tank branch A, right branch B, and
 * the octave's two grains are spread apart; left + right is the mono output exactly. In MONO nothing more
 * is computed.
 * Parameters (library human units): DECAY, SHIMMER, MIX, TONE, SIZE 0..100, TAIL OFF/ON,
 * QUALITY STD/HQ.
 * No sine, no divide; out-of-line calls per sample only in HQ. */
#include "../delay/delay.h"
#define FROST_SHIMMER_WORDS 16384u               /* ring words used (power of two) */
#define FROST_SHIMMER_GRAIN 4096u                /* half-rate samples (186 ms) */
typedef char FrostShimmerRingFits[(FROST_SHIMMER_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct { FrostDelay *ring; float lp[18],lfo,dir,lfo2,dir2,uh,ol,pl,os,sl,sw,sv; unsigned n,n2,ph,clear,hq,jit[3]; } FrostShimmer;
void frost_shimmer_reset(FrostShimmer *s);
float frost_shimmer_sample(FrostShimmer *s,float x,const float *p);
void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
float frost_shimmer_ring_sample(FrostShimmer *s,float x,const float *p);   /* the pedal's kernel beside a tail delay (delay.h FROST_RING_PARTS) */
void frost_shimmer_ring_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
#endif
