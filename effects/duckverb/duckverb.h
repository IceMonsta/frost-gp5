#ifndef FROST_DUCKVERB_H
#define FROST_DUCKVERB_H
/* DUCKVERB: a ducking hall reverb. The wet stays down while you play and blooms in the pauses,
 * so a long hall never washes over the notes. Frost's own code, REVERB's STD network on the
 * delay-class ring:
 *  - Rate: the ring's 24,000 Hz path (frost_dr_*, delay.h); the mid comes back through
 *    frost_dr_out on rate.a, the STEREO side through the same on rate.b.
 *  - Input: two 180 Hz high-pass poles (no mud into the hall), then two allpasses (5.1, 7.6 ms;
 *    g +0.6, -0.6).
 *  - Tank: four prime lines (31, 37, 42, 48 ms) mixed by the orthogonal 4x4 Hadamard matrix
 *    (scale 0.5); lines 0 and 2 read through a parabolic LFO (0.6 Hz, +/-5 samples, opposite
 *    signs). Each line: a one-pole TONE damping low-pass, then its gain g_i = 10^(-3 L_i / RT60)
 *    (equal decay rate on every line); RT60 0.4 .. 12.8 s over DECAY, so every g_i < 1.
 *  - Output: mid 0.25 (d0 - d1 + d2 - d3), STEREO side 0.25 (d0 + d1 - d2 - d3), so left +
 *    right is the mono output exactly.
 *  - Ducking: a peak follower on the dry (half-rate) input, attack 5 ms, release RELEASE
 *    (60 ms .. 1.5 s, exponential). gain = 1 - depth min(env sens, 1), depth up to 0.92 (DUCK 100
 *    never mutes the wet), on the mid and the side alike. Only the output is ducked: the tank
 *    keeps filling, so the bloom after a phrase is the phrase's own reverb.
 *  - Ring words: one 4,096-word ring, one pointer, int16 at +/- 4.0 full scale, stored truncated
 *    toward zero and saturated; after a reset it is cleared in pieces over the first 512
 *    samples (12 ms, dry only meanwhile).
 * MIX is a full crossfade: 0 dry, 100 all wet. TAIL is handled by the engine (engine/effect.c).
 * Parameters (library human units): DECAY, TONE, DUCK, RELEASE, MIX 0..100, TAIL OFF/ON (last).
 * No libm, no divide or out-of-line call in the sample loop. Filter states under 1e-20 are
 * zeroed every 64 tank steps (on the tank pointer, so the block and sample entries agree). */
#include "../delay/delay.h"
#define FROST_DUCKVERB_WORDS 4096u               /* ring words used (power of two) */
typedef char FrostDuckverbRingFits[(FROST_DUCKVERB_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;      /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned n;            /* tank pointer (half-rate steps) */
    unsigned clear;        /* samples of the reset clear done (512 = ready) */
    float lfo,dir;         /* the taps' LFO: phase and direction */
    float hp[2];           /* input high-pass */
    float lp[4];           /* per line: TONE damping */
    float env;             /* the dry input's peak follower */
    FrostDelayRate rate;   /* 2026-12-20 (option 2): its resampler while it plays from the reverb's memory (ring 0) */
} FrostDuckverb;
void frost_duckverb_reset(FrostDuckverb *s);
float frost_duckverb_sample(FrostDuckverb *s,float x,const float *p);
void frost_duckverb_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
float frost_duckverb_ring_sample(FrostDuckverb *s,float x,const float *p);   /* the pedal's kernel in the reverb's memory (delay.h FROST_RING_PARTS) */
void frost_duckverb_ring_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
/* 2026-12-20 (option 2): the reverb workspace's words while the chain plays a DUCKVERB there (its ring pointer is then
 * 0), else 0. Set by engine/chain.h frost_ring_bind. */
extern int16_t *frost_duckverb_rev;
#endif
