/* Frost's 48 kHz native route, built separately from the 44.1 kHz profile. */
#include "../audio.h"
#include "../native_model.h"
#include "kernel/a2r.c"
#include "kernel/a2r_blob.c"
#include "post_effects.h"

_Static_assert(GP5_SAMPLE_RATE == FROST_NATIVE_RATE && GP5_LINK_WORDS == FROST_NATIVE_WORDS,
               "Native audio profile uses the wrong clock or frame");

static a2r_capture_t capture GP5_LARGE;
static a2r_state_t first GP5_LARGE;
static int32_t history[6144] GP5_LARGE;
static uint32_t tag, missing, ready;
static uint32_t bad_header, bad_model, bad_tag, good, reply_age, model_peak, cab_peak;
static int32_t fade;
/* Behind every other buffer, so the NAM history and the platform's own buffers stay where they were measured. */
static struct {
    uint32_t mask;                           /* stages switched on, from the last valid return */
    frost_post_t effects;
} post GP5_LARGE_LAST;

static void fw_init(void)
{
    ready = !a2r_capture_parse(&capture, frost_native_model, sizeof(frost_native_model)) &&
            capture.m.nl == 23 &&
            !a2r_bind_range(&first, &capture.m, 0, A2_SPLIT, history, sizeof(history));
}

static void fw_link_early(const int32_t *in, int32_t *out)
{
    (void)in;
    (void)out;
    ++tag;
}

/* Checks the return and writes the output. From RAM this costs about 1,100 cycles less per block on the pedal than
 * inside the flash audio loop; the whole loop in RAM costs more. */
#if defined(__arm__) && !defined(GP5_HOST)
__attribute__((long_call))
#endif
GP5_CODE_RAM static void frost_native_output(int32_t *left, int32_t *right)
{
    const int32_t *returned = gp5_link_in();
    int valid = 0;
    if ((uint32_t)returned[0] != FROST_NATIVE_RETURN) {
        if (tag > FROST_NATIVE_DELAY)
            ++bad_header;
    } else if (!ready || (uint32_t)returned[LW_CAPCRC] != capture.crc) {
        ++bad_model;
    } else {
        reply_age = tag - (uint32_t)returned[LW_RTAG];
        if (reply_age == FROST_NATIVE_DELAY) {
            valid = 1;
            ++good;
        } else {
            ++bad_tag;
        }
        model_peak = (uint32_t)returned[LW_CTLCYC];
        cab_peak = (uint32_t)returned[LW_CAB];
        if (valid)
            post.mask = (uint32_t)returned[LW_FLAGS];
    }
    if (!valid) {
        if (tag > FROST_NATIVE_DELAY)
            ++missing;
        fade = 0;
    }

    for (unsigned i = 0; i < A2R_BLOCK; ++i) {
        int32_t output = 0;
        if (valid) {
            fade = frost_native_bypass_step(fade, 1u);
            output = fade == FROST_NATIVE_UNITY ? returned[LW_Y + i] :
                     frost_native_mix(0, returned[LW_Y + i], fade);
        }
        left[i] = output;
    }
    /* A refused return is silence at the effects' input, so their tails still ring out. */
    frost_post_process(&post.effects, left, post.mask & FROST_NATIVE_ECHO, post.mask & FROST_NATIVE_REVERB);
    for (unsigned i = 0; i < A2R_BLOCK; ++i)
        right[i] = left[i];
}

static void fw_process(const int32_t *in, int32_t *left, int32_t *right)
{
    if (ready)
        frost_native_send(&first, in, tag, capture.crc, gp5_link_out());
    frost_native_output(left, right);
}

static int fw_command(uint32_t cmd, const uint8_t *payload, uint32_t n)
{
    /* Native profile diagnostics. Platform commands report total load on both cores. */
    (void)payload;
    if (cmd == 0x7F71u && n == 4) {
        /* Post-effects: stages on, fade steps, then worst cycles since the last read (delay, reverb, all). */
        frost_post_t *p = &post.effects;
        uint32_t report[] = {post.mask, p->delay_gate.steps, p->reverb_gate.steps,
                             p->delay_cycles, p->reverb_cycles, p->total_cycles};
        uint8_t answer[4 + sizeof(report)] = {0x71, 0x7f, sizeof(answer), 0};
        for (unsigned i = 0; i < sizeof(report); ++i)
            answer[4 + i] = (uint8_t)(report[i / 4] >> (8 * (i % 4)));
        p->delay_cycles = p->reverb_cycles = p->total_cycles = 0;
        gp5_reply(answer, sizeof(answer));
        return 1;
    }
    if (cmd != 0x7F70u || n != 4)
        return 0;
    uint32_t values[] = {tag, missing, ready, capture.crc, good, bad_header, bad_model, bad_tag,
                         reply_age, model_peak, cab_peak};
    uint8_t reply[4 + sizeof(values)] = {0x70, 0x7f, sizeof(reply), 0};
    for (unsigned i = 0; i < sizeof(values); ++i)
        reply[4 + i] = (uint8_t)(values[i / 4] >> (8 * (i % 4)));
    gp5_reply(reply, sizeof(reply));
    return 1;
}
