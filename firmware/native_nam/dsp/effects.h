/* The DSP's part of the 48 kHz native chain: eight effects in any order, each before the NAM or after the cab. A stopped
 * effect costs nothing; with all of a part stopped its samples stay untouched, bit for bit. */
#ifndef FROST_NATIVE_EFFECTS_H
#define FROST_NATIVE_EFFECTS_H

#include "../stages.h"
#include "insert_effects.h"

enum { FROST_INSERT_GATE, FROST_INSERT_DRIVE, FROST_INSERT_EQ, FROST_INSERT_CHORUS, FROST_INSERT_WAH,
       FROST_INSERT_COMP, FROST_INSERTS };

typedef struct {
    frost_post_t post;                       /* first: the delay and reverb stay where they were measured */
    frost_post_gate_t fade[FROST_INSERTS];
    uint32_t cycles[FROST_INSERTS], front_cycles;   /* worst block since the last read */
    int32_t input[FROST_POST_FRAMES];
    float dry[FROST_POST_FRAMES];
    frost_gate_state_t gate;
    frost_wah_state_t wah;
    frost_comp_state_t comp;
    frost_drive_state_t drive;
    frost_eq_state_t eq;
    frost_chorus_state_t chorus;
    struct {
        frost_gate_voice_t gate;
        frost_wah_voice_t wah;
        frost_comp_voice_t comp;
        frost_drive_voice_t drive;
        frost_eq_voice_t eq;
        frost_chorus_voice_t chorus;
        frost_post_delay_voice_t delay;
        frost_post_reverb_voice_t reverb;
    } voice;                                 /* the settings now playing */
    frost_tuning_t wanted;
    uint32_t hash;                           /* of wanted */
    unsigned gliding;                        /* blocks until the settings have settled */
    uint32_t order;                          /* now playing */
    unsigned route;                          /* a change of order: blocks into it, 0 = none */
    struct {                                 /* by number in order.h */
        uint32_t bit, bytes, *cycles;
        frost_post_gate_t *fade;
        void *state;
    } part[FROST_FX];
} frost_effects_t;

enum { FROST_GLIDE_BLOCKS = 160 };
/* A new order: the NAM's input and the output fade to silence, what is in the link plays out unheard, and the effects take
 * their new places cleared, as if switched on. The NAM's input returns at once, the output only after the delay's memory
 * is clear and the gate and compressor have settled: their start would be a bump. */
enum { FROST_ROUTE_FADE = 4, FROST_ROUTE_SWITCH = 8, FROST_ROUTE_HEARD = 28,
       FROST_ROUTE_END = FROST_ROUTE_HEARD + FROST_ROUTE_FADE };

/* From flash, without a linker stub on yet another cache line. */
#if defined(__arm__) && defined(GP5_FIRMWARE)
#define FROST_EFFECTS_FAR __attribute__((long_call))
#else
#define FROST_EFFECTS_FAR
#endif

/* On a cleared state. */
static void frost_effects_start(frost_effects_t *fx)
{
    fx->voice.gate = frost_gate_voice;
    fx->voice.wah = frost_wah_voice;
    fx->voice.comp = frost_comp_voice;
    fx->voice.drive = frost_drive_voice;
    fx->voice.eq = frost_eq_voice;
    fx->voice.chorus = frost_chorus_voice;
    fx->voice.delay = frost_post_delay_voice;
    fx->voice.reverb = frost_post_reverb_voice;
    fx->order = fx->wanted.order = FROST_ORDER_START;
#define FROST_PART(which, mask, gate, worst, memory) do { \
        fx->part[which].bit = (mask); \
        fx->part[which].fade = &(gate); \
        fx->part[which].cycles = &(worst); \
        fx->part[which].state = &(memory); \
        fx->part[which].bytes = sizeof(memory); \
    } while (0)
    FROST_PART(FROST_FX_GATE, FROST_NATIVE_GATE, fx->fade[FROST_INSERT_GATE], fx->cycles[FROST_INSERT_GATE], fx->gate);
    FROST_PART(FROST_FX_WAH, FROST_NATIVE_WAH, fx->fade[FROST_INSERT_WAH], fx->cycles[FROST_INSERT_WAH], fx->wah);
    FROST_PART(FROST_FX_COMP, FROST_NATIVE_COMP, fx->fade[FROST_INSERT_COMP], fx->cycles[FROST_INSERT_COMP], fx->comp);
    FROST_PART(FROST_FX_DRIVE, FROST_NATIVE_DRIVE, fx->fade[FROST_INSERT_DRIVE], fx->cycles[FROST_INSERT_DRIVE],
               fx->drive);
    FROST_PART(FROST_FX_EQ, FROST_NATIVE_EQ, fx->fade[FROST_INSERT_EQ], fx->cycles[FROST_INSERT_EQ], fx->eq);
    FROST_PART(FROST_FX_CHORUS, FROST_NATIVE_CHORUS, fx->fade[FROST_INSERT_CHORUS], fx->cycles[FROST_INSERT_CHORUS],
               fx->chorus);
    FROST_PART(FROST_FX_ECHO, FROST_NATIVE_ECHO, fx->post.delay_gate, fx->post.delay_cycles, fx->post.delay);
    FROST_PART(FROST_FX_REVERB, FROST_NATIVE_REVERB, fx->post.reverb_gate, fx->post.reverb_cycles, fx->post.reverb);
#undef FROST_PART
}

/* New settings from a return frame: hash and words. A damaged set is ignored; the next frame brings it again. */
FROST_POST_CODE static void frost_effects_tune(frost_effects_t *fx, const int32_t *frame)
{
    union { uint32_t word[FROST_TUNING_WORDS]; frost_tuning_t tuning; } set;
    for (unsigned i = 0; i < FROST_TUNING_WORDS; ++i)
        set.word[i] = (uint32_t)frame[1 + i];
    if (frost_tuning_hash(set.word) != (uint32_t)frame[0] || set.tuning.delay_length < FROST_DELAY_SHORTEST ||
        set.tuning.delay_length > FROST_DELAY_LONGEST || !frost_order_valid(set.tuning.order))
        return;
    fx->wanted = set.tuning;
    fx->hash = (uint32_t)frame[0];
    fx->gliding = FROST_GLIDE_BLOCKS;
}

/* Settings move a sixteenth of the way in each block: a quickly turned knob makes no steps to hear. */
FROST_POST_CODE static void frost_effects_glide(frost_effects_t *fx)
{
    const frost_tuning_t *to = &fx->wanted;
    const float share = --fx->gliding ? 0.0625f : 1.0f;
#define FROST_GLIDE(now, target) ((now) = share == 1.0f ? (target) : (now) + share * ((target) - (now)))
    FROST_GLIDE(fx->voice.gate.threshold, to->gate_threshold);
    FROST_GLIDE(fx->voice.wah.base, to->wah_base);
    FROST_GLIDE(fx->voice.wah.reach, to->wah_reach);
    FROST_GLIDE(fx->voice.wah.release, to->wah_release);
    FROST_GLIDE(fx->voice.comp.gain, to->comp_gain);
    FROST_GLIDE(fx->voice.comp.level, to->comp_level);
    FROST_GLIDE(fx->voice.drive.gain, to->drive_gain);
    FROST_GLIDE(fx->voice.drive.bandwidth, to->drive_bandwidth);
    FROST_GLIDE(fx->voice.drive.tone, to->drive_tone);
    FROST_GLIDE(fx->voice.drive.level, to->drive_level);
    FROST_GLIDE(fx->voice.eq.low, to->eq_low);
    FROST_GLIDE(fx->voice.eq.mid, to->eq_mid);
    FROST_GLIDE(fx->voice.eq.high, to->eq_high);
    FROST_GLIDE(fx->voice.chorus.depth, to->chorus_depth);
    FROST_GLIDE(fx->voice.chorus.turn, to->chorus_turn);
    FROST_GLIDE(fx->voice.chorus.mix, to->chorus_mix);
    FROST_GLIDE(fx->voice.delay.feedback, to->delay_feedback);
    FROST_GLIDE(fx->voice.delay.level, to->delay_level);
    for (unsigned i = 0; i < 4; ++i)
        FROST_GLIDE(fx->voice.reverb.gain[i], to->reverb_gain[i]);
    FROST_GLIDE(fx->voice.reverb.damp, to->reverb_damp);
    FROST_GLIDE(fx->voice.reverb.mix, to->reverb_mix);
#undef FROST_GLIDE
    fx->voice.delay.length = to->delay_length;
}

FROST_POST_INLINE void frost_effects_worst(uint32_t *worst, uint32_t start)
{
    uint32_t now = GP5_CYCLE_COUNT() - start;
    if (now > *worst)
        *worst = now;
}

FROST_POST_INLINE void frost_effects_load(float *audio, const int32_t *samples)
{
    FROST_POST_UNROLL
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
        audio[i] = (float)samples[i] * (1.0f / 2147483648.0f);
}

FROST_POST_INLINE void frost_effects_store(int32_t *samples, const float *audio)
{
    FROST_POST_UNROLL
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
        samples[i] = frost_post_to_q31(audio[i]);
}

FROST_POST_CODE static void frost_gate_block(frost_effects_t *fx, float *audio)
{
    frost_gate_run(&fx->voice.gate, &fx->gate, audio);
}

FROST_POST_CODE static void frost_wah_block(frost_effects_t *fx, float *audio)
{
    frost_wah_run(&fx->voice.wah, &fx->wah, audio);
}

FROST_POST_CODE static void frost_comp_block(frost_effects_t *fx, float *audio)
{
    frost_comp_run(&fx->voice.comp, &fx->comp, audio);
}

FROST_POST_CODE static void frost_drive_block(frost_effects_t *fx, float *audio)
{
    frost_drive_run(&fx->voice.drive, &fx->drive, audio);
}

FROST_POST_CODE static void frost_eq_block(frost_effects_t *fx, float *audio)
{
    frost_eq_run(&fx->voice.eq, &fx->eq, audio);
}

FROST_POST_CODE static void frost_chorus_block(frost_effects_t *fx, float level, float step)
{
    frost_chorus_run(&fx->voice.chorus, &fx->chorus, fx->post.audio, fx->dry, level, step);
}

/* An effect that replaces the signal, crossfaded with it while it is switched. */
FROST_POST_INLINE void frost_effects_insert(frost_effects_t *fx, void (*block)(frost_effects_t *, float *),
                                            float level, float step)
{
    float *audio = fx->post.audio, *dry = fx->dry;
    unsigned fading = level < 1.0f || step != 0.0f;
    if (fading)
        for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
            dry[i] = audio[i];
    block(fx, audio);
    if (fading)
        for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
            level += step;
            audio[i] = dry[i] + level * (audio[i] - dry[i]);
        }
}

FROST_POST_INLINE void frost_effects_play(frost_effects_t *fx, unsigned which, float level, float step)
{
    switch (which) {
    case FROST_FX_GATE: frost_effects_insert(fx, frost_gate_block, level, step); break;
    case FROST_FX_WAH: frost_effects_insert(fx, frost_wah_block, level, step); break;
    case FROST_FX_COMP: frost_effects_insert(fx, frost_comp_block, level, step); break;
    case FROST_FX_DRIVE: frost_effects_insert(fx, frost_drive_block, level, step); break;
    case FROST_FX_EQ: frost_effects_insert(fx, frost_eq_block, level, step); break;
    case FROST_FX_CHORUS: frost_chorus_block(fx, level, step); break;
    case FROST_FX_ECHO: frost_post_delay_block(&fx->post, &fx->voice.delay, level, step); break;
    default: frost_post_reverb_block(&fx->post, &fx->voice.reverb, level, step); break;
    }
}

/* The effects from place first to before end; heard: the block after which a new order fades in. Returns 0 with out untouched when there was nothing to do. */
FROST_POST_CODE static int frost_effects_pass(frost_effects_t *fx, const int32_t *in, int32_t *out, unsigned first,
                                              unsigned end, uint32_t mask, unsigned heard)
{
    float *audio = fx->post.audio;
    int loaded = 0;
    for (; first < end; ++first) {
        unsigned which = frost_order_at(fx->order, first);
        float level = 0.0f, step = 0.0f;
        if (!frost_post_gate(fx->part[which].fade, mask & fx->part[which].bit, fx->part[which].state,
                             fx->part[which].bytes, &level, &step))
            continue;
        if (!loaded)
            frost_effects_load(audio, in);
        loaded = 1;
        uint32_t start = GP5_CYCLE_COUNT();
        frost_effects_play(fx, which, level, step);
        frost_effects_worst(fx->part[which].cycles, start);
    }
    if (fx->route && fx->route <= heard + FROST_ROUTE_FADE) {
        const float share = 1.0f / (FROST_ROUTE_FADE * FROST_POST_FRAMES);
        float level = 0.0f, step = 0.0f;
        if (fx->route <= FROST_ROUTE_FADE) {
            level = 1.0f - (float)(fx->route - 1) * (1.0f / FROST_ROUTE_FADE);
            step = -share;
        } else if (fx->route > heard) {
            level = (float)(fx->route - heard - 1) * (1.0f / FROST_ROUTE_FADE);
            step = share;
        }
        if (!loaded)
            frost_effects_load(audio, in);
        loaded = 1;
        for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
            level += step;
            audio[i] *= level;
        }
    }
    if (loaded)
        frost_effects_store(out, audio);
    return loaded;
}

/* The latest order asked for, also when it changed again during the fade. */
FROST_POST_CODE static void frost_effects_route(frost_effects_t *fx)
{
    if (!fx->route) {
        fx->route = fx->wanted.order != fx->order;
        return;
    }
    if (fx->route == FROST_ROUTE_SWITCH) {
        fx->order = fx->wanted.order;
        for (unsigned i = 0; i < FROST_FX; ++i)
            fx->part[i].fade->steps = fx->part[i].fade->cleared = 0;
    }
    fx->route = fx->route == FROST_ROUTE_END ? 0 : fx->route + 1;
}

/* What the NAM hears: the pedal's input, or a copy with the effects before it applied. */
FROST_EFFECTS_FAR FROST_POST_CODE static const int32_t *frost_effects_front(frost_effects_t *fx, const int32_t *input,
                                                                            uint32_t mask)
{
    uint32_t start = GP5_CYCLE_COUNT();
    if (frost_effects_pass(fx, input, fx->input, 0, frost_order_front(fx->order), mask,
                           FROST_ROUTE_SWITCH))
        input = fx->input;
    frost_effects_worst(&fx->front_cycles, start);
    return input;
}

/* The cab's output, one block in place. After the front in every block: a new order starts between two blocks. */
FROST_EFFECTS_FAR FROST_POST_CODE static void frost_effects_back(frost_effects_t *fx, int32_t *samples, uint32_t mask)
{
    uint32_t start = GP5_CYCLE_COUNT();
    if (fx->gliding)
        frost_effects_glide(fx);
    frost_effects_pass(fx, samples, samples, frost_order_front(fx->order), FROST_FX, mask, FROST_ROUTE_HEARD);
    if (fx->route || fx->wanted.order != fx->order)
        frost_effects_route(fx);
    frost_effects_worst(&fx->post.total_cycles, start);
}

_Static_assert(sizeof(frost_wah_state_t) % 4 == 0 && sizeof(frost_comp_state_t) % 4 == 0 &&
               sizeof(frost_gate_state_t) % 4 == 0 && sizeof(frost_drive_state_t) % 4 == 0 &&
               sizeof(frost_eq_state_t) % 4 == 0 && sizeof(frost_chorus_state_t) % 4 == 0,
               "Effect states are cleared as words");
#endif
