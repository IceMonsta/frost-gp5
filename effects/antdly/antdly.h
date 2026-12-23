#ifndef FROST_ANTDLY_H
#define FROST_ANTDLY_H
/* ANT DELAY (ANTDLY): a light slapback echo that lives in the TAIL of the delay-class ring, the
 * words a reverb on that ring leaves unused, so it can follow SHIMMER (or FREEZE, REVERSE, LOFI,
 * DUCKVERB, PITCHDLY) in the same chain. No new RAM: the delay ring (44,224 B, LARGE) and the 152 B
 * slot state already exist; LARGE has 12 B free and VARS 156 B, so a ring of its own does not fit.
 * It is not a delay-class type (it takes no workspace of its own): the chain hands it the delay
 * ring, and frost_antdly_route_ok (engine/metadata.h) admits it beside at most one partner.
 *  - Ring: int16 words [FROST_ANTDLY_OFF, FROST_DELAY_WORDS) of FrostDelay.line.pcm, i.e. after
 *    SHIMMER's 18,432 words (two 8,192 rings + the 2,048-word diffuser ring). 3,656 words.
 *  - Rate: the echo path runs at 24,000 Hz like DD-3/TAPE/PING (frost_dr_*, delay.h), with its
 *    OWN FrostDelayRate in the slot state: the ring's rate (FrostDelay.rate) belongs to the
 *    partner (SHIMMER keeps its output interpolator there). Ring position and fill count are in
 *    the slot state too; FrostDelay.position/valid/distance are never touched.
 *  - TIME 40..165 ms (3,638 half-rate samples; the ring holds 3,654 plus the interpolation
 *    neighbour). Changes glide like DD-3 (~0.2 s).
 *  - Stale words in the tail (another effect's, or the tuner's) are never read: reads beyond the
 *    fill count give zero, so no clearing pass and no dry-only start.
 *  - REPEAT 0..100 = 0..0.6 a pass (0 = the classic single slap), TONE 0..100 = two one-poles at
 *    1.5..8 kHz in the loop (a tape-style darker repeat at 0), LEVEL 0..100 (echo level, dry at unity).
 *  - Without a ring (no delay workspace bound, e.g. the controller-delay experiment) it passes dry.
 * Parameters (library human units): TIME ms, LEVEL, REPEAT, TONE.
 * No sine, no divide, no out-of-line call per sample. */
#include "../delay/delay.h"
#include "../../engine/metadata.h"
/* FROST_ANTDLY_OFF (engine/metadata.h): 18,432 = SHIMMER's SH_WORDS */
#define FROST_ANTDLY_WORDS (FROST_DELAY_WORDS-FROST_ANTDLY_OFF)    /* 3,656 */
#define FROST_ANTDLY_MAX_MS 150.0f                               /* the same words hold less time at 48 kHz */
#define FROST_ANTDLY_MAX_H 3601u
typedef char FrostAntDelayFits[(FROST_ANTDLY_MAX_H+2u<=FROST_ANTDLY_WORDS)?1:-1];
typedef struct { FrostDelay *ring; FrostDelayRate rate; float distance,lp[2]; unsigned pos,valid; } FrostAntDelay;
void frost_antdly_reset(FrostAntDelay *s);
float frost_antdly_sample(FrostAntDelay *s,float x,const float *p);
void frost_antdly_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
#endif
