#ifndef FROST_FREEZE_H
#define FROST_FREEZE_H
/* FREEZE: holds a moment of the guitar as a sustained pad (a "freeze" or drone pedal).
 * The dry signal always passes at unity, so you play over the held sound.
 *
 *  - Recording: the input goes into a ring of FROST_FREEZE_LEN (8,192) samples, 186 ms at
 *    48 kHz, in the chain's delay workspace (int16, as SHIMMER).
 *  - HOLD ON: 100 ms later (past the pick attack) that ring is frozen.
 *  - Playback: four grains of 4,096 samples a quarter apart, each starting at a random place
 *    in the frozen ring and never crossing its seam, two forwards and two backwards, under
 *    equal-power windows. No fixed loop period.
 *  - Even volume: the pad is pulled towards the level of what was captured (+/- 6 dB).
 *  - Cloud: two allpasses (11 and 17 ms, g = 0.65) with 0.4 fed back from TONE's output;
 *    the second one's delay swings +/- 10 samples at 0.45 Hz. TONE is a one-pole low-pass
 *    (800 Hz .. 16 kHz); a one-pole high-pass at 100 Hz keeps the pad out of the way.
 *  - Envelope: a one-pole follower; to 1 with HOLD ON at RISE (10 ms .. 2 s), to 0 with HOLD
 *    OFF at FALL (20 ms .. 4 s).  y = x + pad * LEVEL.
 *  - Two rings: the one being recorded and the one being played. HOLD ON swaps them. A pad
 *    still sounding then fades out in 50 .. 250 ms while the new one rises; recording waits
 *    until it has gone. HOLD again before a full new ring is recorded brings the latest pad
 *    back (never an older one).
 *  - STACK ON: whatever pad is sounding is recorded together with the guitar, so the next
 *    HOLD freezes both. Layers build up while the pad is held or still fading out.
 *  - STEREO output: the difference between the forward and backward grains goes to the side
 *    (engine/stereo.h); left + right is the mono pad.
 *  - After a reset the workspace holds another effect's words: it is cleared in pieces over
 *    the first 1,024 samples (dry only meanwhile). A preset loaded with HOLD already ON does
 *    not freeze until HOLD goes OFF and ON again (it would only freeze silence).
 * Parameters (library human units): HOLD OFF/ON, RISE, FALL, TONE, LEVEL 0..100, FOOT (used
 * by the controller only), STACK OFF/ON.
 * No libm, no divide in the sample loop except the level follower's one every 64 samples. */
#include "../delay/delay.h"
#define FROST_FREEZE_LEN 8192u                   /* samples a ring (power of two) */
#define FROST_FREEZE_GRAIN 4096u                 /* samples a grain (power of two) */
#define FROST_FREEZE_SPREAD_BITS 12u             /* grain starts: 0 .. 4,095 = LEN - GRAIN */
#define FROST_FREEZE_WAIT 4800u                  /* HOLD to capture: 100 ms */
#define FROST_FREEZE_AP1 487u                    /* 11 ms (prime) */
#define FROST_FREEZE_AP2_DELAY 751u              /* 17 ms (prime), swept */
#define FROST_FREEZE_AP2 (FROST_FREEZE_AP2_DELAY+12u)   /* its ring, with room for the sweep */
#define FROST_FREEZE_WORDS (2u*FROST_FREEZE_LEN+FROST_FREEZE_AP1+FROST_FREEZE_AP2)
typedef char FrostFreezeRingFits[(FROST_FREEZE_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef char FrostFreezeGrainFits[((1u<<FROST_FREEZE_SPREAD_BITS)+FROST_FREEZE_GRAIN<=FROST_FREEZE_LEN)?1:-1];
typedef struct {
    FrostDelay *ring;      /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned rec;          /* write position in the recording ring */
    unsigned play;         /* the ring being played (0 / 1); the other one records */
    unsigned seam,oseam;   /* frozen write position of the pad and of the old pad still fading */
    unsigned gph;          /* grain phase */
    unsigned a1,a2;        /* allpass positions */
    unsigned clear;        /* samples of the reset clear done (1,024 = ready) */
    unsigned hold;         /* HOLD in the last sample (edge detection) */
    unsigned pend;         /* samples until the capture, 0 = none waiting */
    unsigned fill;         /* new samples in the recording ring (up to LEN) */
    unsigned tail;         /* samples the cloud still rings for */
    unsigned rng;          /* grain positions */
    uint16_t start[4];     /* where each grain started */
    float env,oenv,ostep;  /* pad envelope; the old pad's level and its step down */
    float tone,hp,side;    /* TONE low-pass, 100 Hz high-pass, side low-pass */
    float lfo;             /* the sweep's phase, 0 .. 1 */
    float ref,want;        /* mean square being recorded, and of the capture */
    float power,gain,aim;  /* mean square of the grains; the level correction and its target */
    float fb;              /* the pad's last sample, for STACK */
} FrostFreeze;
void frost_freeze_reset(FrostFreeze *s);
float frost_freeze_sample(FrostFreeze *s,float x,const float *p);
void frost_freeze_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
