/* Gate, wah, compressor, drive, EQ and chorus for the 48 kHz native profile. The tables here are the default settings.
 *
 * They follow Frost's stock effects: GATE (effects/noise_gate), ENVWAH with MODE UP and MIX 100
 * (effects/autowah), SQUASH (effects/dynamics), SCREAM with MODEL CLASSIC (effects/drives), EQ (effects/eq) and CHORUS (effects/chorus). Every one-pole coefficient is 1 - (1 - stock)^(44100/48000), which keeps
 * its corner frequency or time. tests/native_nam_insert_effects_host.c compares them with the stock kernels. */
#ifndef FROST_NATIVE_INSERT_EFFECTS_H
#define FROST_NATIVE_INSERT_EFFECTS_H

#include "post_effects.h"

enum { FROST_CHORUS_WORDS = 1280 };          /* 25 ms, the stock maximum, needs 1,201 */

typedef struct {
    float threshold, attack, release, open, close;
} frost_gate_voice_t;

typedef struct {
    float attack, release;
    float base, reach;                       /* hertz at rest; share of the sweep per unit of envelope */
} frost_wah_voice_t;

typedef struct {
    float gain, attack, release, treble_cut, level;
} frost_comp_voice_t;

typedef struct {
    float gain, bass_cut, bandwidth, tone_split, treble_cut, block_dc, tone, level;
} frost_drive_voice_t;

typedef struct {
    float low_split, high_split, low, mid, high;
} frost_eq_voice_t;

typedef struct {
    float centre, depth;                     /* samples */
    float turn, mix;                         /* LFO turns per block */
} frost_chorus_voice_t;

/* Stock default: threshold 0.001 (-60 dBFS), closing at half of it. */
static const frost_gate_voice_t frost_gate_voice = {
    0.001f, 0.02061821f, 0.00041657f, 0.01036275f, 0.00104108f,
};

/* ENVWAH defaults: SENS 50, MANUAL 25, DECAY 250 ms; 2 ms attack. */
static const frost_wah_voice_t frost_wah_voice = {
    0.010304598f, 8.3326082e-05f, 630.0f, 7.5f,
};

/* SQUASH defaults: SENS and OUTPUT 50; 2 ms attack, 0.5 s release, 8 kHz corner. */
static const frost_comp_voice_t frost_comp_voice = {
    4.75f, 0.010304598f, 4.1664854e-05f, 0.50287185f, 0.8f,
};

/* SCREAM defaults: DRIVE, TONE and LEVEL 50. Corners 720 Hz, 16 kHz, 723 Hz, 9 kHz and 20 Hz. */
static const frost_drive_voice_t frost_drive_voice = {
    37.446809f, 0.08581358f, 0.66419443f, 0.08613906f, 0.53145849f, 0.00261086f, 0.62f, 0.8f,
};

/* LOW -2, MID +3, HIGH +2 dB. The stock default is flat, which could not be heard. */
static const frost_eq_voice_t frost_eq_voice = {
    0.03219703f, 0.27909576f, 0.79432823f, 1.41253754f, 1.25892541f,
};

/* CHORUS defaults: RATE 0.8 Hz, DEPTH 0.5, MIX 0.3. */
static const frost_chorus_voice_t frost_chorus_voice = {
    720.0f, 240.0f, 0.8f * FROST_POST_FRAMES / 48000.0f, 0.3f,
};

typedef struct {
    float envelope, gain;
    uint32_t open;
} frost_gate_state_t;

typedef struct {
    float envelope, z[2];
} frost_wah_state_t;

typedef struct {
    float envelope, treble;
} frost_comp_state_t;

typedef struct {
    float bass, band, tone, treble, dc, clipped;
} frost_drive_state_t;

typedef struct {
    float low, high;
} frost_eq_state_t;

typedef struct {
    float ring[FROST_CHORUS_WORDS];
    unsigned position;
    float phase, delay;                      /* delay: where the last block ended, 0 = not started */
} frost_chorus_state_t;

FROST_POST_INLINE void frost_gate_run(const frost_gate_voice_t *v, frost_gate_state_t *s, float *audio)
{
    float envelope = s->envelope, gain = s->gain, target = s->open ? 1.0f : 0.0f;
    const float opens = v->threshold, closes = 0.5f * v->threshold;
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
        float input = audio[i], size = frost_absf(input);
        envelope += (size > envelope ? v->attack : v->release) * (size - envelope);
        if (envelope > opens)
            target = 1.0f;
        else if (envelope < closes)
            target = 0.0f;
        gain += (target > gain ? v->open : v->close) * (target - gain);
        audio[i] = input * gain;
    }
    s->envelope = frost_post_settle(envelope);
    s->gain = frost_post_settle(gain);
    s->open = target != 0.0f;
}

/* A band-pass that opens with the picking. The corner follows every 8 samples, as in the stock effect. */
FROST_POST_INLINE void frost_wah_run(const frost_wah_voice_t *v, frost_wah_state_t *s, float *audio)
{
    enum { STEP = 8 };
    const float damping = 0.4f;
    float envelope = s->envelope, z0 = s->z[0], z1 = s->z[1], g = 0.0f, share = 0.0f;
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
        float x = audio[i], size = frost_absf(x), band;
        envelope += (size > envelope ? v->attack : v->release) * (size - envelope);
        if (i % STEP == 0) {
            float sweep = envelope * v->reach, w, w2;
            w = (FROST_PI / 48000.0f) * (v->base + 2200.0f * (sweep > 1.0f ? 1.0f : sweep));
            w2 = w * w;
            g = w * (1.0f + w2 * (0.33333333f + w2 * (0.13333333f + w2 * 0.05396825f)));
            share = 1.0f / (1.0f + g * (g + damping));
        }
        band = (z0 + g * (x - z1)) * share;
        z0 = 2.0f * band - z0;
        z1 += 2.0f * g * band;
        audio[i] = 2.0f * damping * band;
    }
    s->envelope = frost_post_settle(envelope);
    s->z[0] = frost_post_settle(z0);
    s->z[1] = frost_post_settle(z1);
}

/* The detector hears the compressor's own output. */
FROST_POST_INLINE void frost_comp_run(const frost_comp_voice_t *v, frost_comp_state_t *s, float *audio)
{
    float envelope = s->envelope, treble = s->treble;
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
        float y = audio[i] * v->gain / (1.0f + 36.0f * envelope * envelope), size = frost_absf(y);
        envelope += (size > envelope ? v->attack : v->release) * (size - envelope);
        audio[i] = v->level * frost_lp(&treble, y, v->treble_cut);
    }
    s->envelope = frost_post_settle(envelope);
    s->treble = frost_post_settle(treble);
}

/* Integral of the stock soft clip, as frost_soft_clip_af with frost_log2 written in place. */
FROST_POST_INLINE float frost_drive_area(float x)
{
    union { float f; uint32_t u; } bits;
    float square = x * x, exponent, ratio, ratio2;
    if (square >= 9.0f)
        return frost_absf(x) - 0.65160752f;
    bits.f = 1.0f + square * (1.0f / 3.0f);
    exponent = (float)((int)(bits.u >> 23) - 127);
    bits.u = (bits.u & 0x007fffffu) | 0x3f800000u;
    ratio = (bits.f - 1.0f) / (bits.f + 1.0f);
    ratio2 = ratio * ratio;
    return square * (1.0f / 18.0f) + 0.92419624f * (exponent +
           2.88539008f * ratio * (1.0f + ratio2 * (0.33333333f + ratio2 * (0.2f + ratio2 * 0.14285714f))));
}

/* Large steps and steps into the flat part, as frost_soft_clip_aa_slow. */
FROST_POST_CODE static float frost_drive_clip_step(float x, float previous)
{
    float step = x - previous;
    if (step > 1e-2f || step < -1e-2f)
        return (frost_drive_area(x) - frost_drive_area(previous)) / step;
    x = 0.5f * (x + previous);
    if (x > 3.0f)
        return 1.0f;
    if (x < -3.0f)
        return -1.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

/* frost_soft_clip_aa: the clip curve averaged over the step from the previous sample, against aliasing. */
FROST_POST_INLINE float frost_drive_clip(float *state, float x)
{
    float previous = *state;
    *state = x;
    if (x >= 3.0f && previous >= 3.0f)
        return 1.0f;
    if (x <= -3.0f && previous <= -3.0f)
        return -1.0f;
    if (x <= 3.0f && x >= -3.0f && previous <= 3.0f && previous >= -3.0f) {
        float sum = x + previous, scale = 1.0f / (6.0f + x * x + previous * previous);
        float t = (x - previous) * sum * scale;
        if (t <= 0.33333333f && t >= -0.33333333f)
            return sum * (1.0f / 18.0f) + 2.66666667f * frost_aa_atanh_s(t * t) * sum * scale;
    }
    return frost_drive_clip_step(x, previous);
}

FROST_POST_INLINE void frost_drive_run(const frost_drive_voice_t *v, frost_drive_state_t *s, float *audio)
{
    float bass = s->bass, band = s->band, tone = s->tone, treble = s->treble, dc = s->dc, clipped = s->clipped;
    const float gain = v->gain * (1.0f / 0.45f);
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
        float x = audio[i], y, low;
        y = x + 0.45f * frost_drive_clip(&clipped, frost_lp(&band, frost_hp(&bass, x, v->bass_cut) * gain, v->bandwidth));
        low = frost_lp(&tone, y, v->tone_split);
        y = frost_lp(&treble, low + v->tone * (y - low), v->treble_cut);
        audio[i] = v->level * frost_hp(&dc, y, v->block_dc);
    }
    s->bass = frost_post_settle(bass);
    s->band = frost_post_settle(band);
    s->tone = frost_post_settle(tone);
    s->treble = frost_post_settle(treble);
    s->dc = frost_post_settle(dc);
    s->clipped = clipped;
}

FROST_POST_INLINE void frost_eq_run(const frost_eq_voice_t *v, frost_eq_state_t *s, float *audio)
{
    float low = s->low, high = s->high;
    const float at_low = v->low - v->mid, at_high = v->mid - v->high;
    FROST_POST_UNROLL
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
        float x = audio[i];
        frost_lp(&low, x, v->low_split);
        frost_lp(&high, x, v->high_split);
        audio[i] = v->high * x + at_high * high + at_low * low;
    }
    s->low = frost_post_settle(low);
    s->high = frost_post_settle(high);
}

/* The stock LFO: a triangle from -1 to 1 and back, eased. */
FROST_POST_INLINE float frost_chorus_lfo(float phase)
{
    return frost_post_shape(phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase);
}

/* level and step fade the input and the wet part, as in the delay. The shortest delay (5 ms) is longer than a block,
 * so all reads come before the writes. The LFO is followed with one straight segment a block. */
FROST_POST_INLINE void frost_chorus_run(const frost_chorus_voice_t *v, frost_chorus_state_t *s, float *audio,
                                        float *echo, float level, float step)
{
    unsigned position = s->position;
    float from = s->delay != 0.0f ? s->delay : v->centre + v->depth * frost_chorus_lfo(s->phase), to, gain = level;
    s->phase += v->turn;
    if (s->phase >= 1.0f)
        s->phase -= 1.0f;
    s->delay = to = v->centre + v->depth * frost_chorus_lfo(s->phase);
    frost_post_read_moving(s->ring, FROST_CHORUS_WORDS, position, from, (to - from) * (1.0f / FROST_POST_FRAMES), echo,
                           FROST_POST_FRAMES, 1);
    level *= v->mix;
    const float rise = step * v->mix;
    /* The ring is a whole number of blocks long, so a block never wraps. */
    float *slot = s->ring + position;
    FROST_POST_UNROLL
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i, gain += step) {
        float x = audio[i];
        slot[i] = gain * x;
        level += rise;
        audio[i] = x + level * (echo[i] - x);
    }
    position += FROST_POST_FRAMES;
    s->position = position == FROST_CHORUS_WORDS ? 0 : position;
}

_Static_assert(FROST_CHORUS_WORDS % FROST_POST_FRAMES == 0, "The chorus writes whole blocks");
#endif
