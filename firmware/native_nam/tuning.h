#ifndef FROST_NATIVE_TUNING_H
#define FROST_NATIVE_TUNING_H
#include <stdint.h>
#include "order.h"

/* What the effect settings mean to the DSP's loops at 48 kHz. The controller works these out and puts them in every
 * return frame behind their hash, so a lost frame cannot leave the DSP with old settings. */
typedef struct {
    float gate_threshold;
    float drive_gain, drive_bandwidth, drive_tone, drive_level;
    float eq_low, eq_mid, eq_high;
    float wah_base, wah_reach, wah_release;
    float comp_gain, comp_level;
    float chorus_depth, chorus_turn, chorus_mix;
    float delay_feedback, delay_level;
    float reverb_gain[4], reverb_damp, reverb_mix;
    uint32_t delay_length;                   /* half-rate samples */
    uint32_t order;                          /* of the effects, see order.h */
} frost_tuning_t;

enum {
    FROST_TUNING_AT = 80,                    /* word in the return frame: the hash, then the settings */
    FROST_TUNING_WORDS = sizeof(frost_tuning_t) / 4,
    FROST_DELAY_SHORTEST = 312,              /* 13 ms */
    FROST_DELAY_LONGEST = 19200              /* 800 ms */
};

static inline uint32_t frost_tuning_hash(const uint32_t *words)
{
    uint32_t hash = 0x811C9DC5u;
    for (unsigned i = 0; i < FROST_TUNING_WORDS; ++i)
        hash = (hash ^ words[i]) * 0x01000193u;
    return hash;
}
#endif
