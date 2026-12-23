#ifndef FROST_LOFI_H
#define FROST_LOFI_H
/* LOFI: a lo-fi tape reverb (VHS / cassette). A dark, warm reverb whose tail wobbles and melts
 * into tape saturation as it fades. Frost's own code: a four-line Hadamard feedback delay
 * network run at 12,000 Hz on purpose (the ~5 kHz ceiling is the tape's bandwidth).
 *  - Rates: the delay-class ring's 24,000 Hz path (frost_dr_*, delay.h), two poles at 3.8 kHz
 *    there, then each pair's mean into the tank at 12,000 Hz; the output comes back by linear
 *    interpolation and one pole at 5 kHz (holds down the interpolation's images).
 *  - Input: two allpass diffusers (10, 21 ms; g +0.65, -0.60) soften the attack.
 *  - Tank: four prime delay lines (111, 132, 154, 175 ms at SIZE 100; SIZE 0 = 55 %) mixed by
 *    an orthogonal 4x4 Hadamard matrix (scale 0.5). Each line: DECAY gain (0.40 .. 0.96), a
 *    one-pole damping low-pass (1.6 x TONE's frequency, so the tail stays long), a one-pole
 *    low cut at 70 Hz (no DC or mud from the saturation), and a tape saturator: s = pre x
 *    clipped to +/-1, s (1.5 - 0.5 s^2) plus a little even (asymmetric) part, scaled back so
 *    small signals pass at unity: loud tails are compressed, quiet ones decay at DECAY. It
 *    cannot self-oscillate.
 *  - Wow & flutter (WEAR): a slow wow (0.43 Hz, up to +/-19 samples, 1.7 ms) wandered by a
 *    slow random walk, and flutter (4.7 Hz, up to +/-3 samples) move the four lines' read
 *    points with different signs (linear interpolation). Parabolic LFOs, no sine.
 *  - Hiss (WEAR over 30): filtered noise that follows the wet tail's level, so the pedal is
 *    silent when nothing is played.
 *  - Output: mono 0.25 (d0 - d1 + d2 - d3); STEREO side 0.25 (d0 + d1 - d2 - d3), so left +
 *    right is the mono output exactly; both through TONE, a one-pole low-pass from a dark
 *    cassette (700 Hz) to warm tape (4.2 kHz).
 *  - Ring words: one 8,192-word ring, one pointer (each index is one mask), int16 at +/- 2.0
 *    full scale (the saturator keeps the tank under 0.8); after a reset it
 *    is cleared in pieces over the first 1,024 samples (23 ms, no wet meanwhile).
 * MIX is a full crossfade: 0 dry, 100 all wet. TAIL is handled by the engine (engine/effect.c).
 * QUALITY STD (default) trims the tank (lofi.c, C1..C4) for less DSP; HQ is the full tank.
 * Parameters (library human units): DECAY, WEAR, TONE, MIX, SIZE 0..100, TAIL OFF/ON, QUALITY STD/HQ.
 * No libm, no divide in the sample loop. Filter states under 1e-20 are zeroed once a block. */
#include "../delay/delay.h"
#define FROST_LOFI_WORDS 8192u                   /* ring words used (power of two) */
typedef char FrostLofiRingFits[(FROST_LOFI_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef struct {
    FrostDelay *ring;      /* the delay workspace (first member: engine/effect.c sets it like TAPE's) */
    unsigned n;            /* tank pointer (quarter-rate steps) */
    unsigned clear;        /* samples of the reset clear done (1,024 = ready) */
    unsigned ph;           /* which half of the pair */
    unsigned rng;          /* xorshift: the wow's random walk and the hiss */
    float lfo[4];          /* wow and flutter: phase and direction each */
    float walk;            /* the wow's random walk (low-passed noise) */
    float lp[4],hp[4];     /* per line: damping low-pass, low cut */
    float za[2];           /* input anti-alias (half rate) */
    float to[2];           /* output TONE (mid, side) */
    float uh;              /* first half of the pair */
    float ol,sl;           /* last tank outputs (mid, side) for the interpolation */
    float zi[2];           /* image poles (mid, side) */
    float sp;              /* last half-rate side sample (full-rate interpolation) */
    float env,hz;          /* wet level follower, hiss low-pass */
    float mw,mf,dmw,dmf;   /* wow and flutter now, and their ramps (QUALITY STD: LFOs every 16 steps) */
} FrostLofi;
void frost_lofi_reset(FrostLofi *s);
float frost_lofi_sample(FrostLofi *s,float x,const float *p);
void frost_lofi_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
