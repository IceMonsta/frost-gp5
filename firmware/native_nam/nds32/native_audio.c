#if defined(__NDS32__)
#pragma GCC optimize("O2")       /* Match NAM-Loader's measured controller kernel build. */
#endif
#include "gp5_firmware.h"
#include "../audio.h"
#include "../native_model.h"
#include "../native_cab.h"
#include "kernel/a2r.c"
#include "kernel/a2r_blob.c"
#define CABQ_MAX_TAPS 512
#include "cab/cabq.h"

_Static_assert(GP5_SAMPLE_RATE == FROST_NATIVE_RATE && GP5_LINK_WORDS == FROST_NATIVE_WORDS,
               "Native audio profile uses the wrong clock or frame");
_Static_assert(sizeof(frost_native_cab) / sizeof(float) == FROST_NATIVE_CAB_TAPS,
               "Cabinet has the wrong tap count");

static a2r_capture_t capture;
static a2r_state_t last;
static cabq_t cab;
static int32_t history[34000];
static volatile uint32_t enabled = FROST_NATIVE_START, valid_blocks;
static uint32_t ready, last_tag;
static unsigned received;
static int32_t nam_mix = FROST_NATIVE_UNITY, cab_mix = FROST_NATIVE_UNITY;
static uint32_t model_peak, cab_peak;

static const int32_t *mix_block(const int32_t *dry, int32_t *wet, int32_t *mix, unsigned on)
{
    if (*mix == (on ? FROST_NATIVE_UNITY : 0))
        return on ? wet : dry;
    for (unsigned i = 0; i < A2R_BLOCK; ++i) {
        *mix = frost_native_bypass_step(*mix, on);
        wet[i] = frost_native_mix(dry[i], wet[i], *mix);
    }
    return wet;
}

static void process_frame(const int32_t *in, int32_t *out)
{
    static int32_t dry[A2R_BLOCK], model[A2R_BLOCK], wet[A2R_BLOCK];
    uint32_t tag = (uint32_t)in[LW_TAG];
    out[0] = 0;
    if (!ready || (uint32_t)in[0] != FROST_NATIVE_SEND || (uint32_t)in[LW_DSPCRC] != capture.crc ||
        !frost_native_valid_shifts((uint32_t)in[LW_SHIFTS]) ||
        (received && (int32_t)(tag - last_tag) <= 0))
        return;

    last_tag = tag;
    received = 1;
    uint32_t start = GP5_CYCLE_COUNT();
    frost_native_finish(&last, in, dry, model);
    uint32_t mask = enabled;
    const int32_t *cab_input = mix_block(dry, model, &nam_mix, mask & FROST_NATIVE_MODEL);
    uint32_t cab_start = GP5_CYCLE_COUNT();
    uint32_t model_cycles = cab_start - start;
    unsigned cab_on = mask & FROST_NATIVE_CAB;
    int32_t *cab_output = cab_on && cab_mix == FROST_NATIVE_UNITY ? out + LW_Y : wet;
    cabq_run(&cab, cab_input, cab_output);
    const int32_t *audio = mix_block(cab_input, cab_output, &cab_mix, cab_on);
    if (audio != out + LW_Y)
        for (unsigned i = 0; i < A2R_BLOCK; ++i)
            out[LW_Y + i] = audio[i];
    uint32_t cab_cycles = GP5_CYCLE_COUNT() - cab_start;
    if (model_cycles > model_peak)
        model_peak = model_cycles;
    if (cab_cycles > cab_peak)
        cab_peak = cab_cycles;

    out[LW_CAPCRC] = (int32_t)capture.crc;
    out[LW_FLAGS] = (int32_t)mask;           /* the DSP runs the delay and reverb */
    out[LW_RTAG] = (int32_t)tag;
    out[LW_CAB] = (int32_t)cab_peak;
    out[LW_CTLCYC] = (int32_t)model_peak;
    out[0] = (int32_t)FROST_NATIVE_RETURN;
    ++valid_blocks;
}

int frost_native_start(void)
{
    ready = !a2r_capture_parse(&capture, frost_native_model, sizeof(frost_native_model)) &&
            capture.m.nl == 23 &&
            !a2r_bind_range(&last, &capture.m, A2_SPLIT, capture.m.nl, history, sizeof(history));
    if (!ready)
        return 0;
    cabq_tables();
    cab.variant = 1;                         /* upstream's radix-4 cabinet FFT */
    cabq_set(&cab, frost_native_cab, FROST_NATIVE_CAB_TAPS);
    gp5_link_start(process_frame);
    return 1;
}

void frost_native_enable(unsigned mask)
{
    enabled = mask & FROST_NATIVE_ALL;
}

uint32_t frost_native_blocks(void)
{
    return valid_blocks;
}
