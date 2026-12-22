/* The DSP's part of the 48 kHz native chain: gate, wah, compressor and drive before the NAM, then EQ, chorus, delay and reverb after
 * the cab. A stopped effect costs nothing; with all of a part stopped its samples stay untouched, bit for bit. */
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
} frost_effects_t;

enum { FROST_GLIDE_BLOCKS = 160 };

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
}

/* New settings from a return frame: hash and words. A damaged set is ignored; the next frame brings it again. */
FROST_POST_CODE static void frost_effects_tune(frost_effects_t *fx, const int32_t *frame)
{
    union { uint32_t word[FROST_TUNING_WORDS]; frost_tuning_t tuning; } set;
    for (unsigned i = 0; i < FROST_TUNING_WORDS; ++i)
        set.word[i] = (uint32_t)frame[1 + i];
    if (frost_tuning_hash(set.word) != (uint32_t)frame[0] || set.tuning.delay_length < FROST_DELAY_SHORTEST ||
        set.tuning.delay_length > FROST_DELAY_LONGEST)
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
FROST_POST_INLINE void frost_effects_insert(frost_effects_t *fx, unsigned which,
                                            void (*block)(frost_effects_t *, float *), float level, float step)
{
    float *audio = fx->post.audio, *dry = fx->dry;
    uint32_t start = GP5_CYCLE_COUNT();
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
    frost_effects_worst(&fx->cycles[which], start);
}

/* What the NAM hears: the pedal's input, or a copy with the effects before it applied. */
FROST_EFFECTS_FAR FROST_POST_CODE static const int32_t *frost_effects_front(frost_effects_t *fx, const int32_t *input,
                                                                            uint32_t mask)
{
    float gate_level = 0.0f, gate_step = 0.0f, drive_level = 0.0f, drive_step = 0.0f;
    float wah_level = 0.0f, wah_step = 0.0f, comp_level = 0.0f, comp_step = 0.0f;
    uint32_t start = GP5_CYCLE_COUNT();
    int gate = frost_post_gate(&fx->fade[FROST_INSERT_GATE], mask & FROST_NATIVE_GATE, &fx->gate, sizeof(fx->gate),
                               &gate_level, &gate_step);
    int wah = frost_post_gate(&fx->fade[FROST_INSERT_WAH], mask & FROST_NATIVE_WAH, &fx->wah, sizeof(fx->wah),
                              &wah_level, &wah_step);
    int comp = frost_post_gate(&fx->fade[FROST_INSERT_COMP], mask & FROST_NATIVE_COMP, &fx->comp, sizeof(fx->comp),
                               &comp_level, &comp_step);
    int drive = frost_post_gate(&fx->fade[FROST_INSERT_DRIVE], mask & FROST_NATIVE_DRIVE, &fx->drive,
                                sizeof(fx->drive), &drive_level, &drive_step);
    if (gate || wah || comp || drive) {
        frost_effects_load(fx->post.audio, input);
        if (gate)
            frost_effects_insert(fx, FROST_INSERT_GATE, frost_gate_block, gate_level, gate_step);
        if (wah)
            frost_effects_insert(fx, FROST_INSERT_WAH, frost_wah_block, wah_level, wah_step);
        if (comp)
            frost_effects_insert(fx, FROST_INSERT_COMP, frost_comp_block, comp_level, comp_step);
        if (drive)
            frost_effects_insert(fx, FROST_INSERT_DRIVE, frost_drive_block, drive_level, drive_step);
        frost_effects_store(fx->input, fx->post.audio);
        input = fx->input;
    }
    frost_effects_worst(&fx->front_cycles, start);
    return input;
}

/* The cab's output, one block in place. */
FROST_EFFECTS_FAR FROST_POST_CODE static void frost_effects_back(frost_effects_t *fx, int32_t *samples, uint32_t mask)
{
    frost_post_t *post = &fx->post;
    float eq_level = 0.0f, eq_step = 0.0f, chorus_level = 0.0f, chorus_step = 0.0f;
    float delay_level = 0.0f, delay_step = 0.0f, reverb_level = 0.0f, reverb_step = 0.0f;
    uint32_t start = GP5_CYCLE_COUNT();
    if (fx->gliding)
        frost_effects_glide(fx);
    int eq = frost_post_gate(&fx->fade[FROST_INSERT_EQ], mask & FROST_NATIVE_EQ, &fx->eq, sizeof(fx->eq),
                             &eq_level, &eq_step);
    int chorus = frost_post_gate(&fx->fade[FROST_INSERT_CHORUS], mask & FROST_NATIVE_CHORUS, &fx->chorus,
                                 sizeof(fx->chorus), &chorus_level, &chorus_step);
    int delay = frost_post_gate(&post->delay_gate, mask & FROST_NATIVE_ECHO, &post->delay, sizeof(post->delay),
                                &delay_level, &delay_step);
    int reverb = frost_post_gate(&post->reverb_gate, mask & FROST_NATIVE_REVERB, &post->reverb, sizeof(post->reverb),
                                 &reverb_level, &reverb_step);
    if (eq || chorus || delay || reverb) {
        frost_effects_load(post->audio, samples);
        if (eq)
            frost_effects_insert(fx, FROST_INSERT_EQ, frost_eq_block, eq_level, eq_step);
        if (chorus) {
            uint32_t from = GP5_CYCLE_COUNT();
            frost_chorus_block(fx, chorus_level, chorus_step);
            frost_effects_worst(&fx->cycles[FROST_INSERT_CHORUS], from);
        }
        if (delay) {
            uint32_t from = GP5_CYCLE_COUNT();
            frost_post_delay_block(post, &fx->voice.delay, delay_level, delay_step);
            frost_effects_worst(&post->delay_cycles, from);
        }
        if (reverb) {
            uint32_t from = GP5_CYCLE_COUNT();
            frost_post_reverb_block(post, &fx->voice.reverb, reverb_level, reverb_step);
            frost_effects_worst(&post->reverb_cycles, from);
        }
        frost_effects_store(samples, post->audio);
    }
    frost_effects_worst(&post->total_cycles, start);
}

_Static_assert(sizeof(frost_wah_state_t) % 4 == 0 && sizeof(frost_comp_state_t) % 4 == 0 &&
               sizeof(frost_gate_state_t) % 4 == 0 && sizeof(frost_drive_state_t) % 4 == 0 &&
               sizeof(frost_eq_state_t) % 4 == 0 && sizeof(frost_chorus_state_t) % 4 == 0,
               "Effect states are cleared as words");
#endif
