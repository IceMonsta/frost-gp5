#ifndef FROST_NATIVE_NAM_AUDIO_H
#define FROST_NATIVE_NAM_AUDIO_H

#include <stdint.h>
#include "kernel/a2r.h"
#include "pack20.h"
#include "split.h"
#include "stages.h"
#include "tuning.h"

enum {
    FROST_NATIVE_RATE = 48000,
    FROST_NATIVE_WORDS = 208,
    /* USB audio's words behind them. To the DSP: the platform's 64 stereo frames of playback. From the DSP: the
     * finished sound, which is the same on both sides, so two 16-bit samples a word. */
    FROST_NATIVE_PLAYBACK = 200,
    FROST_NATIVE_RECORD = 208,
    FROST_NATIVE_LINK = 264,
    FROST_NATIVE_VECTOR_WORDS = 40,
    FROST_NATIVE_INPUT = 6,
    FROST_NATIVE_RESIDUAL = FROST_NATIVE_INPUT + FROST_NATIVE_VECTOR_WORDS,
    FROST_NATIVE_PARTIAL = FROST_NATIVE_RESIDUAL + 3 * FROST_NATIVE_VECTOR_WORDS,
    FROST_NATIVE_CAB_TAPS = 512,
    /* OpenGP5's three-block return plus one to queue the DSP's result for the early exchange. */
    FROST_NATIVE_DELAY = 4,
    FROST_NATIVE_LAYERS = 23,
    FROST_NATIVE_PIECE = 5,                  /* first capture word in a load frame */
    FROST_NATIVE_PIECE_WORDS = 192,
    FROST_NATIVE_CAPTURE_WORDS = 1152,
    /* Blocks a new capture runs unheard: its receptive field of 6,346 samples, then the cabinet's 512. */
    FROST_NATIVE_WARM = 108,
    FROST_NATIVE_UNITY = 65536
};

#define FROST_NATIVE_SEND UINT32_C(0x334E5246)
#define FROST_NATIVE_RETURN UINT32_C(0x344E5246)
/* Controller to DSP instead of a return: no sound yet. [1] word offset, [2] words (0 = just wait), [3] words in all,
 * [4] capture checksum, then the words. The DSP answers a stored piece with a frame that has no model output. */
#define FROST_NATIVE_LOAD UINT32_C(0x354E5246)
#define FROST_NATIVE_HELD UINT32_C(0x364E5246)

_Static_assert(A2R_BLOCK == 64 && A2R_C == 3, "Unexpected native model block shape");
_Static_assert(FROST_NATIVE_PARTIAL + FROST_NATIVE_VECTOR_WORDS <= FROST_NATIVE_WORDS,
               "Native frame overflow");
_Static_assert(FROST_TUNING_AT > LW_CAB && FROST_TUNING_AT + 1 + FROST_TUNING_WORDS <= FROST_NATIVE_WORDS,
               "Return frame overflow");
_Static_assert(FROST_NATIVE_PIECE + FROST_NATIVE_PIECE_WORDS <= FROST_NATIVE_PLAYBACK, "Load frame overflow");
_Static_assert(FROST_TUNING_AT + 1 + FROST_TUNING_WORDS <= FROST_NATIVE_PLAYBACK, "Return frame reaches playback");
_Static_assert(FROST_NATIVE_RECORD >= FROST_NATIVE_WORDS && FROST_NATIVE_RECORD + A2R_BLOCK / 2 <= FROST_NATIVE_LINK,
               "Recording does not fit the link");

static inline void frost_native_pack_record(const int32_t *sound, int32_t *wire)
{
    for (unsigned i = 0; i < A2R_BLOCK / 2; ++i)
        wire[FROST_NATIVE_RECORD + i] = (int32_t)((uint32_t)sound[2 * i] >> 16 |
                                                  ((uint32_t)sound[2 * i + 1] & 0xFFFF0000u));
}

static inline void frost_native_unpack_record(const int32_t *wire, int32_t *sound)
{
    for (unsigned i = 0; i < A2R_BLOCK / 2; ++i) {
        uint32_t pair = (uint32_t)wire[FROST_NATIVE_RECORD + i];
        sound[2 * i] = (int32_t)(pair << 16);
        sound[2 * i + 1] = (int32_t)(pair & 0xFFFF0000u);
    }
}

static inline int32_t frost_native_clip(int64_t sample)
{
    if (sample > INT32_MAX)
        return INT32_MAX;
    if (sample < INT32_MIN)
        return INT32_MIN;
    return (int32_t)sample;
}

static inline int32_t frost_native_mix(int32_t dry, int32_t wet, int32_t gain)
{
    return (int32_t)(dry + ((((int64_t)wet - dry) * gain) >> 16));
}

static inline int32_t frost_native_bypass_step(int32_t gain, unsigned enabled)
{
    /* 256 samples between dry and wet, with both stages' histories kept live. */
    return enabled ? (gain < FROST_NATIVE_UNITY ? gain + 256 : gain)
                   : (gain > 0 ? gain - 256 : gain);
}

static inline void frost_native_send(a2r_state_t *first, const int32_t *input,
                                     uint32_t tag, uint32_t model_crc, int32_t *wire)
{
    static int32_t residual[A2R_BLOCK * A2R_C], partial[A2R_BLOCK];
    a2r_run(first, input, 0, residual, partial, 0);
    unsigned su = frost_native_shift20(input, 1);
    unsigned sy = frost_native_shift20(partial, 1);
    unsigned shifts = su | sy << 16;
    frost_native_pack20(input, 1, su, wire + FROST_NATIVE_INPUT);
    frost_native_pack20(partial, 1, sy, wire + FROST_NATIVE_PARTIAL);
    for (unsigned ch = 0; ch < A2R_C; ++ch) {
        unsigned sx = frost_native_shift20(residual + ch, A2R_C);
        shifts |= sx << (4 + 4 * ch);
        frost_native_pack20(residual + ch, A2R_C, sx,
                            wire + FROST_NATIVE_RESIDUAL + ch * FROST_NATIVE_VECTOR_WORDS);
    }
    wire[LW_DSPCRC] = (int32_t)model_crc;
    wire[LW_SHIFTS] = (int32_t)shifts;
    wire[LW_TAG] = (int32_t)tag;
    wire[0] = (int32_t)FROST_NATIVE_SEND;
}

static inline void frost_native_finish(a2r_state_t *last, const int32_t *wire,
                                       int32_t *dry, int32_t *model)
{
    static int32_t residual[A2R_BLOCK * A2R_C], partial[A2R_BLOCK];
    unsigned shifts = (uint32_t)wire[LW_SHIFTS];
    frost_native_unpack20(wire + FROST_NATIVE_INPUT, shifts & 15u, 1, dry);
    frost_native_unpack20(wire + FROST_NATIVE_PARTIAL, (shifts >> 16) & 15u, 1, partial);
    for (unsigned ch = 0; ch < A2R_C; ++ch)
        frost_native_unpack20(wire + FROST_NATIVE_RESIDUAL + ch * FROST_NATIVE_VECTOR_WORDS,
                              (shifts >> (4 + 4 * ch)) & 15u, A2R_C, residual + ch);
    a2r_run(last, dry, residual, 0, model, 1);
    for (unsigned i = 0; i < A2R_BLOCK; ++i)
        model[i] = frost_native_clip((int64_t)model[i] + partial[i]);
}

static inline int frost_native_valid_shifts(uint32_t shifts)
{
    /* Signed 32-bit samples need at most twelve shifts to fit signed 20-bit. */
    if (shifts >> 20)
        return 0;
    for (unsigned group = 0; group < 5; ++group, shifts >>= 4) {
        if ((shifts & 15u) > 12u)
            return 0;
    }
    return 1;
}

#endif
