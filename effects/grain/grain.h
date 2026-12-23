#ifndef FROST_GRAIN_H
#define FROST_GRAIN_H
#include <stdint.h>
#include "../delay/delay.h"
/* GRAIN ("GRANULAR DELAY"): a delay that plays back small pieces (grains) of what you played, each from a
 * point about TIME ago, at another speed or reversed. Written for the Frost GP-5; it copies no code from any
 * product.
 *
 * The ring is the chain's delay workspace (int16, scale 8192 = +/-4.0, as the other delays), all 22,088 words.
 * QUALITY ECO runs the ring and the grains at 24,000 Hz (frost_dr_*, as DD-3 and TAPE), so the ring holds
 * about 1 s and the work halves; HQ runs them at 48,000 Hz (about 0.5 s, TIME is clamped to it). The ring is
 * never cleared in a loop: reads stay inside what has been written since the reset (FrostDelay.valid); a grain
 * that would reach further back than that is skipped, so the first grains come TIME after you start playing.
 *
 * Up to three grains play at once (DENSITY), each SIZE long, under a parabolic window; a new one starts every
 * SIZE / DENSITY. Each starts TIME ago plus a random part of TIME (SPRAY), at 0.5x, 1x or 2x speed (PITCH;
 * RND OCT picks one for each grain), backwards with the chance REVERSE. Its start is moved so the whole grain
 * stays inside the written part of the ring and behind the write head. FEEDBACK records the grains back into
 * the ring (with a soft limit), so they pile up into a cloud.
 *
 * Parameters:
 *  0 TIME     20..1000 ms (tap tempo sets it, as on the other delays; HQ reaches 480 ms)
 *  1 SIZE     20..200 ms, the length of a grain
 *  2 DENSITY  1 / 2 / 3 grains at once (stepped)
 *  3 PITCH    0.5X / 1X / 2X / RND OCT (stepped)
 *  4 REVERSE  0..100  % of the grains played backwards
 *  5 SPRAY    0..100  how far the start points scatter, up to TIME more
 *  6 FEEDBACK 0..100
 *  7 QUALITY  ECO / HQ (stepped; a change starts the ring again)
 *  8 MIX      0..100  (100 grains only)
 * Mono. */
#define FROST_GRAIN_VOICES 3u
typedef struct {
    FrostDelay *ring;        /* first member: the delay workspace (the engine binds it, as for TAPE) */
    uint32_t rng;            /* grain choices */
    uint32_t clock;          /* core samples until the next grain */
    unsigned next;           /* the voice the next grain takes */
    unsigned q;              /* QUALITY the ring was started for, +1 (0: not started) */
    float d[FROST_GRAIN_VOICES];        /* read distance behind the write head, core samples */
    float speed[FROST_GRAIN_VOICES];    /* read speed (negative: backwards) */
    float t[FROST_GRAIN_VOICES];        /* window position 0..1 */
    float dt[FROST_GRAIN_VOICES];       /* its step a core sample (1 / length, one divide a grain); 0: free */
    float wet;               /* the last core output (fed back, and the ECO resampler's input) */
} FrostGrain;
void frost_grain_reset(FrostGrain *s);
float frost_grain_sample(FrostGrain *s,float x,const float *p);
void frost_grain_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
