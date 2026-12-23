/* Delay and reverb after the tagged audio return, for the 48 kHz native profile.
 *
 * Both follow Frost's stock effects: DIGI (effects/delays) and REVERB with QUALITY STD
 * (effects/reverb/reverb16.c). They keep the stock half-rate echo and tank paths and filters.
 * Three things differ. The tables below are retuned so that times, corner frequencies and decay per second match
 * the 44.1 kHz effects. The loops run stage by stage over a whole block. The reverb's lines hold floats: this profile
 * has the memory to spare, and the format conversions cost cycles. The stock REVERB STD needs more cycles than the NAM leaves.
 * tests/native_nam_post_effects_host.c compares both with the stock kernels. */
#ifndef FROST_NATIVE_POST_EFFECTS_H
#define FROST_NATIVE_POST_EFFECTS_H

#include <stdint.h>
#include "effects/common/frost_dsp.h"
#include "effects/reverb/reverb.h"
#include "effects/reverb/voicing.h"
#include "../tuning.h"

typedef uint32_t __attribute__((may_alias)) frost_post_word_t;

#define FROST_POST_INLINE static inline __attribute__((always_inline))
/* Code RAM keeps these loops out of the small flash cache that the NAM kernel runs from. Separate multiply and add
 * is faster than fused on the M4, and rounds as the host tests do. noipa keeps the names and calls as written, for the
 * build's symbol check and the emulator. */
#if defined(__arm__) && defined(GP5_FIRMWARE)
#define FROST_POST_CODE GP5_CODE_RAM __attribute__((noipa, optimize("O2", "no-tree-loop-distribute-patterns", "fp-contract=off")))
#else
#define FROST_POST_CODE
#endif
#if defined(__GNUC__) && !defined(__clang__)
#define FROST_POST_UNROLL _Pragma("GCC unroll 4")
#else
#define FROST_POST_UNROLL
#endif

enum {
    FROST_POST_FRAMES = 64,
    FROST_POST_HALF = FROST_POST_FRAMES / 2,
    FROST_POST_FADE_BLOCKS = 4,              /* 256 samples, like the NAM and cab bypass */
    FROST_POST_CLEAR_WORDS = 512,            /* per block, while an effect is silent */
    FROST_POST_TANK_WORDS = 547 + 631 + 701 + 743 + 79 + 113
};

typedef struct {
    unsigned length;                         /* echo time in half-rate samples, at least one block */
    float tone, feedback, level;
} frost_post_delay_voice_t;

typedef struct {
    unsigned line[4], diffuser[2];           /* half-rate samples */
    float send, damp, bass, gain[4];
    float lfo_step, centre, depth, mix;
} frost_post_reverb_voice_t;

/* DIGI defaults: E.LEVEL 50, F.BACK 30, TIME 320 ms. The loop low-pass pole is the stock pole^(22050/24000). */
static const frost_post_delay_voice_t frost_post_delay_voice = {
    7680u, 0.71950634f, 0.291f, 0.6f,
};

/* REVERB STD with DECAY 0.90, DAMP 0.5, MIX 0.40. The stock defaults (0.75, 0.25) leave the tail 27 dB under the dry
 * sound, too quiet to judge on the pedal; the settings do not change the DSP cost. Lines are the nearest primes to the stock lengths in
 * seconds. Poles are the stock poles^(22050/24000). gain = 0.90^(line * 44100 / (24000 * 1218.5)), the stock
 * decay per second. The tap modulation keeps its 0.6 Hz rate and its width in seconds. */
static const frost_post_reverb_voice_t frost_post_reverb_voice = {
    {547u, 631u, 701u, 743u}, {79u, 113u},
    0.045463851f, 0.74536124f, 0.052411897f,
    {0.91676010f, 0.90460608f, 0.89460091f, 0.88865101f},
    0.0001f, 6.5306122f, 5.4421769f, 0.4f,
};

typedef struct {
    int16_t ring[FROST_DELAY_LONGEST];
    unsigned position, length;               /* length: the echo time now playing, 0 = none yet */
    float tone[2], previous, history[3];
} frost_post_delay_t;

typedef struct {
    float ring[FROST_POST_TANK_WORDS];
    unsigned position[6], falling;
    float send[2], damped[4], bass[4], phase, previous, history[3];
} frost_post_reverb_t;

/* steps: 0 silent, FROST_POST_FADE_BLOCKS fully on. cleared: words of the state zeroed since it last ran. */
typedef struct {
    unsigned steps, cleared;
} frost_post_gate_t;

typedef struct {
    float audio[FROST_POST_FRAMES];
    float feed[FROST_POST_HALF], taps[FROST_POST_HALF][4];
    frost_post_gate_t delay_gate, reverb_gate;
    uint32_t delay_cycles, reverb_cycles, total_cycles;   /* worst block since the last read; total: all after the cab */
    frost_post_delay_t delay;
    frost_post_reverb_t reverb;
} frost_post_t;

_Static_assert(sizeof(frost_post_delay_t) % 4 == 0 && sizeof(frost_post_reverb_t) % 4 == 0,
               "Effect states are cleared as words");

FROST_POST_INLINE float frost_post_settle(float state)
{
    return state < 1e-12f && state > -1e-12f ? 0.0f : state;
}

/* The ring keeps 16 bits like the stock delay, from -2 to 2. Rounding is towards zero, so an echo always dies out. */
#define FROST_POST_RING_SCALE 16384.0f
FROST_POST_INLINE int16_t frost_post_ring_store(float sample)
{
#if defined(__arm__) && defined(GP5_FIRMWARE)
    int32_t result;
    __asm__("vcvt.s32.f32 %0, %0, #14\n\tvmov %1, %0\n\tssat %1, #16, %1" : "+t"(sample), "=r"(result));
    return (int16_t)result;
#else
    sample *= FROST_POST_RING_SCALE;
    return (int16_t)(sample >= 32767.0f ? 32767 : sample <= -32768.0f ? -32768 : (int32_t)sample);
#endif
}

FROST_POST_INLINE void frost_post_ring_read(const int16_t *ring, unsigned position, unsigned length, float *tap)
{
    unsigned at = position >= length ? position - length : position + FROST_DELAY_LONGEST - length;
    unsigned left = FROST_POST_HALF;
    while (left) {
        unsigned run = FROST_DELAY_LONGEST - at < left ? FROST_DELAY_LONGEST - at : left;
        const int16_t *slot = ring + at;
        left -= run;
        at = 0;
        do {
            *tap++ = (float)*slot++ * (1.0f / FROST_POST_RING_SCALE);
        } while (--run);
    }
}

/* level: the bypass fade, 0 to 1, changing by step per sample. It scales what enters the effect as well as its wet
 * output. Without that, an effect switched on during a note would repeat the hard start of its input as a click.
 * A new echo time takes over from the old one within a block. taps and old: scratch. */
FROST_POST_INLINE void frost_post_delay_run(const frost_post_delay_voice_t *v, frost_post_delay_t *s, float *audio,
                                            float *taps, float *old, float level, float step)
{
    int16_t *ring = s->ring;
    unsigned position = s->position;
    float tone0 = s->tone[0], tone1 = s->tone[1], previous = s->previous;
    float h0 = s->history[0], h1 = s->history[1], h2 = s->history[2];
    float gain = level;
    const float rise = 2.0f * step;
    level *= v->level;
    step *= v->level;
    frost_post_ring_read(ring, position, v->length, taps);
    if (s->length && s->length != v->length) {
        frost_post_ring_read(ring, position, s->length, old);
        for (unsigned k = 0; k < FROST_POST_HALF; ++k)
            taps[k] = old[k] + (float)(k + 1) * (1.0f / FROST_POST_HALF) * (taps[k] - old[k]);
    }
    s->length = v->length;
    for (unsigned k = 0; k < FROST_POST_HALF; ++k, audio += 2, gain += rise) {
        float even = audio[0], odd = audio[1];
        float input = gain * (0.25f * previous + 0.5f * even + 0.25f * odd);
        float echo = frost_lp(&tone1, frost_lp(&tone0, taps[k], v->tone), v->tone);
        previous = odd;
        ring[position] = frost_post_ring_store(input + v->feedback * echo);
        if (++position == FROST_DELAY_LONGEST)
            position = 0;
        level += step;
        audio[0] = even + level * h1;
        level += step;
        audio[1] = odd + level * (0.0625f * (9.0f * (h1 + h0) - (h2 + echo)));
        h2 = h1;
        h1 = h0;
        h0 = echo;
    }
    s->position = position;
    s->tone[0] = frost_post_settle(tone0);
    s->tone[1] = frost_post_settle(tone1);
    s->previous = previous;
    s->history[0] = h0;
    s->history[1] = h1;
    s->history[2] = h2;
}

FROST_POST_INLINE void frost_post_diffuse(float *line, unsigned length, unsigned *position, float gain, float *signal)
{
    unsigned at = *position, left = FROST_POST_HALF;
    while (left) {
        unsigned run = length - at < left ? length - at : left;
        float *slot = line + at;
        left -= run;
        at = at + run == length ? 0 : at + run;
        do {
            float input = *signal, output = *slot - gain * input;
            *slot++ = input + gain * output;
            *signal++ = output;
        } while (--run);
    }
    *position = at;
}

/* Every line is longer than a half-rate block, so a block's reads never depend on its own writes. */
FROST_POST_INLINE void frost_post_read(const float *line, unsigned length, unsigned position, float *tap)
{
    unsigned left = FROST_POST_HALF;
    while (left) {
        unsigned run = length - position < left ? length - position : left;
        const float *slot = line + position;
        left -= run;
        position = 0;
        do {
            *tap = *slot++;
            tap += 4;
        } while (--run);
    }
}

/* count taps, stride words apart, whose delay moves by slope per sample. Each run ends where the line wraps or the delay passes a
 * whole sample, so inside a run the older neighbour is just the previous sample. */
FROST_POST_INLINE void frost_post_read_moving(const float *line, unsigned length, unsigned position, float delay,
                                              float slope, float *tap, unsigned count, unsigned stride)
{
    /* The fraction is carried on its own: next to a whole number of samples a slow slope would be lost in delay, and
     * every sample would start a new run. */
    int whole = (int)delay;
    float fraction = delay - (float)whole;
    for (unsigned k = 0; k < count;) {
        int index = (int)(position + k) - whole;
        float end, older;
        unsigned run = count - k;
        if (index < 0)
            index += (int)length;
        if (length - (unsigned)index < run)
            run = length - (unsigned)index;
        end = fraction + slope * (float)run;
        if (end >= 1.0f || end < 0.0f) {
            unsigned cross = 1u + (unsigned)(((end < 0.0f ? 0.0f : 1.0f) - fraction) / slope);
            if (cross < run)
                run = cross;
        }
        k += run;
        older = line[index ? index - 1 : (int)length - 1];
        const float *slot = line + index;
        do {
            float newer = *slot++;
            *tap = newer + fraction * (older - newer);
            older = newer;
            fraction += slope;
            tap += stride;
        } while (--run);
        if (fraction < 0.0f) {
            fraction += 1.0f;
            --whole;
        } else if (fraction >= 1.0f) {
            fraction -= 1.0f;
            ++whole;
        }
    }
}

FROST_POST_INLINE float frost_post_shape(float phase)
{
    return phase * (1.5f - 0.5f * phase * phase);
}

FROST_POST_INLINE void frost_post_reverb_run(const frost_post_reverb_voice_t *v, float *ring, frost_post_reverb_t *s,
                                             float *audio, float *feed, float (*taps)[4], float level, float step)
{
    float *const line0 = ring, *const line1 = line0 + v->line[0], *const line2 = line1 + v->line[1];
    float *const line3 = line2 + v->line[2], *const diffuser0 = line3 + v->line[3];
    float *const diffuser1 = diffuser0 + v->diffuser[0];
    float *const lines[4] = {line0, line1, line2, line3};

    {   /* Decimate by two, then the two-pole 180 Hz high-pass of the stock wet send. */
        float previous = s->previous, gain = level, send[2] = {s->send[0], s->send[1]};
        const float rise = 2.0f * step;
        FROST_POST_UNROLL
        for (unsigned k = 0; k < FROST_POST_HALF; ++k, gain += rise) {
            float even = audio[2 * k], odd = audio[2 * k + 1];
            /* The stock 0.25 feed-in is included here. */
            float input = gain * (0.0625f * previous + 0.125f * even + 0.0625f * odd);
            previous = odd;
            feed[k] = frost_reverb_send_a(send, input, v->send);
        }
        s->previous = previous;
        s->send[0] = frost_post_settle(send[0]);
        s->send[1] = frost_post_settle(send[1]);
    }
    frost_post_diffuse(diffuser0, v->diffuser[0], &s->position[4], 0.6f, feed);
    frost_post_diffuse(diffuser1, v->diffuser[1], &s->position[5], -0.6f, feed);

    {   /* The LFO moves 0.02 sample per block. Follow it with one straight segment a block. */
        float from = frost_post_shape(s->phase) * v->depth, to;
        float phase = s->phase + (s->falling ? -v->lfo_step : v->lfo_step) * (float)FROST_POST_HALF;
        if (phase > 1.0f) {
            phase = 2.0f - phase;
            s->falling = 1u;
        } else if (phase < -1.0f) {
            phase = -2.0f - phase;
            s->falling = 0u;
        }
        s->phase = phase;
        to = (frost_post_shape(phase) * v->depth - from) * (1.0f / (float)FROST_POST_HALF);
        frost_post_read_moving(line0, v->line[0], s->position[0], (float)v->line[0] - v->centre + from, to, taps[0],
                               FROST_POST_HALF, 4);
        frost_post_read_moving(line2, v->line[2], s->position[2], (float)v->line[2] - v->centre - from, -to, taps[0] + 2,
                               FROST_POST_HALF, 4);
    }
    frost_post_read(line1, v->line[1], s->position[1], taps[0] + 1);
    frost_post_read(line3, v->line[3], s->position[3], taps[0] + 3);

    for (unsigned i = 0; i < 4; ++i) {
        float damped = s->damped[i], bass = s->bass[i], *tap = taps[0] + i;
        const float cut = 1.0f - v->gain[i];
        FROST_POST_UNROLL
        for (unsigned k = 0; k < FROST_POST_HALF; ++k, tap += 4)
            *tap = frost_reverb_bass_a(&bass, frost_lp(&damped, *tap, v->damp), cut, v->bass);
        s->damped[i] = frost_post_settle(damped);
        s->bass[i] = frost_post_settle(bass);
    }

    /* Mix the lines through the stock 4x4 Hadamard matrix, its 0.5 included in the gains. Store them and leave four
     * times the wet signal in feed. */
    const float gain0 = 0.5f * v->gain[0], gain1 = 0.5f * v->gain[1];
    const float gain2 = 0.5f * v->gain[2], gain3 = 0.5f * v->gain[3];
    for (unsigned k = 0; k < FROST_POST_HALF;) {
        unsigned run = FROST_POST_HALF - k;
        float *slot0 = lines[0] + s->position[0], *slot1 = lines[1] + s->position[1];
        float *slot2 = lines[2] + s->position[2], *slot3 = lines[3] + s->position[3];
        for (unsigned i = 0; i < 4; ++i)
            if (v->line[i] - s->position[i] < run)
                run = v->line[i] - s->position[i];
        for (unsigned i = 0; i < 4; ++i)
            s->position[i] = s->position[i] + run == v->line[i] ? 0 : s->position[i] + run;
        for (unsigned end = k + run; k < end; ++k) {
            const float *tap = taps[k];
            float tap0 = tap[0], tap1 = tap[1], tap2 = tap[2], tap3 = tap[3], in = feed[k];
            float f0 = gain0 * tap0, f1 = gain1 * tap1, f2 = gain2 * tap2, f3 = gain3 * tap3;
            float a = f0 + f1, b = f0 - f1, c = f2 + f3, d = f2 - f3;
            feed[k] = tap0 - tap1 + tap2 - tap3;
            *slot0++ = in + (a + c);
            *slot1++ = in + (b + d);
            *slot2++ = in + (a - c);
            *slot3++ = in + (b - d);
        }
    }

    {   /* Back to 48 kHz with the stock half-band midpoint. */
        float h0 = s->history[0], h1 = s->history[1], h2 = s->history[2];
        level *= v->mix;
        step *= v->mix;
        for (unsigned k = 0; k < FROST_POST_HALF; ++k, audio += 2) {
            float wet = feed[k], even = audio[0], odd = audio[1];
            level += step;
            audio[0] = even + level * (0.25f * h1 - even);
            level += step;
            audio[1] = odd + level * (0.015625f * (9.0f * (h1 + h0) - (h2 + wet)) - odd);
            h2 = h1;
            h1 = h0;
            h0 = wet;
        }
        s->history[0] = h0;
        s->history[1] = h1;
        s->history[2] = h2;
    }
}

FROST_POST_CODE static void frost_post_delay_block(frost_post_t *post, const frost_post_delay_voice_t *voice,
                                                   float level, float step)
{
    frost_post_delay_run(voice, &post->delay, post->audio, post->feed, post->taps[0], level, step);
}

FROST_POST_CODE static void frost_post_reverb_block(frost_post_t *post, const frost_post_reverb_voice_t *voice,
                                                    float level, float step)
{
    frost_post_reverb_run(voice, post->reverb.ring, &post->reverb, post->audio, post->feed,
                          post->taps, level, step);
}

/* Returns whether the effect runs in this block, with its wet level and the change per sample. A bypassed effect
 * fades to dry, then stops and has its state zeroed over the next blocks, so turning it on never replays an old tail
 * and a stopped effect costs no more than the clear. */
FROST_POST_INLINE int frost_post_gate(frost_post_gate_t *gate, unsigned on, void *state, unsigned bytes,
                                      float *level, float *step)
{
    unsigned words = bytes / 4, next;
    if (!gate->steps && (!on || gate->cleared < words)) {
        frost_post_word_t *word = (frost_post_word_t *)state + gate->cleared;
        unsigned count = words - gate->cleared;
        if (count > FROST_POST_CLEAR_WORDS)
            count = FROST_POST_CLEAR_WORDS;
        gate->cleared += count;
        while (count--)
            *word++ = 0;
        return 0;
    }
    next = on ? (gate->steps < FROST_POST_FADE_BLOCKS ? gate->steps + 1 : gate->steps) : gate->steps - 1;
    *level = (float)gate->steps * (1.0f / FROST_POST_FADE_BLOCKS);
    *step = ((float)next - (float)gate->steps) * (1.0f / (FROST_POST_FADE_BLOCKS * FROST_POST_FRAMES));
    gate->steps = next;
    gate->cleared = 0;
    return 1;
}

FROST_POST_INLINE int32_t frost_post_to_q31(float sample)
{
#if defined(__arm__) && defined(GP5_FIRMWARE)
    int32_t result;
    __asm__("vcvt.s32.f32 %0, %0, #31\n\tvmov %1, %0" : "+t"(sample), "=r"(result));   /* saturates */
    return result;
#else
    if (sample >= 1.0f)
        return INT32_MAX;
    if (sample < -1.0f)
        return INT32_MIN;
    return (int32_t)(sample * 2147483648.0f);
#endif
}

#endif
