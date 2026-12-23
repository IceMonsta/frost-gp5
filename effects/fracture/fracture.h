#ifndef FROST_FRACTURE_H
#define FROST_FRACTURE_H
/* FRACTURE ("FRACTURE FOLDER"): a port of Airwindows Fracture2 (Chris Johnson,
 * MIT license; see THIRD_PARTY_NOTICES.md and the header of fracture.c) to the
 * GP-5: a West Coast wavefolder, a distortion that folds the wave back on
 * itself instead of clipping it.
 *
 * The original, kept: the input times DRIVE, then FRACTURE stages of
 * v *= |v| + 1 (each one makes the wave go exponential before the fold, so it
 * folds faster as it gets louder), then sin(): inside +/- pi/2 a plain sine
 * shaper, beyond it THRESH * sin(v) + (1 - THRESH) * sign(v), so THRESH 0 is a
 * soft clip and THRESH 100 the full fold. Then output and dry/wet.
 *
 * Changed for the pedal:
 *  - float, no libm: sin and cos are an inline polynomial after a 2 pi range
 *    reduction; the folded argument is held to +/- 32 pi (more is noise).
 *  - FRACTURE 0..4 stages (the original 0..8: from 5 stages on, at any real
 *    drive, its double overflows to inf and the output to NaN).
 *  - first-order antiderivative anti-aliasing (ADAA1, as CLIPPER): the fold is
 *    the derivative of -w(v) cos(v) + (1 - THRESH) max(|v| - pi/2, 0), with
 *    w = 1 inside and THRESH outside (continuous: cos(pi/2) = 0), averaged
 *    over each pair of samples, so the fold's high harmonics alias far less
 *    at 48 kHz. The stages before the fold are smooth and run plain.
 *  - TONE (a one-pole low-pass, 1.5 to 12 kHz, as CLIPPER) and a fixed
 *    makeup on the wet so LEVEL 50 is near the dry guitar's loudness.
 *  - without the original's floating-point dither.
 *
 * p: DRIVE 0..100 (40; 0..36 dB, 0 = unity), FRACTURE 0..4 (0), THRESH
 * 0..100 (50), TONE 0..100 (60), MIX 0..100 (100; 0 = the input bit for bit
 * times LEVEL), LEVEL 0..100 (50 = unity, frost_level). Two floats of state,
 * no workspace, mono (no side). */
typedef struct {
    float u;      /* ADAA1: the previous folded argument */
    float tone;   /* TONE low-pass state */
} FrostFracture;
void frost_fracture_reset(FrostFracture *s);
float frost_fracture_sample(FrostFracture *s,float x,const float *p);
void frost_fracture_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);   /* settled block entry */
#endif
