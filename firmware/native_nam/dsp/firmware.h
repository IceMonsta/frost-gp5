/* Frost's 48 kHz native route, built separately from the 44.1 kHz profile. */
#include "../audio.h"
#include "../native_model.h"
#include "kernel/a2r.c"
#include "kernel/a2r_blob.c"
#include "effects.h"

_Static_assert(GP5_SAMPLE_RATE == FROST_NATIVE_RATE && GP5_LINK_WORDS == FROST_NATIVE_WORDS,
               "Native audio profile uses the wrong clock or frame");
_Static_assert(GP5_LINK_TOTAL == FROST_NATIVE_LINK && GP5_USB_PLAY_AT == FROST_NATIVE_PLAYBACK,
               "USB audio is not where this profile leaves room for it");

static a2r_capture_t capture GP5_LARGE;
static a2r_state_t first GP5_LARGE;
static int32_t history[6144] GP5_LARGE;
static uint32_t tag, missing, ready;
static uint32_t bad_header, bad_model, bad_tag, good, reply_age, model_peak, cab_peak;
static int32_t fade;
/* Behind every other buffer, so the NAM history and the platform's own buffers stay where they were measured. */
static struct {
    uint32_t mask;                           /* stages switched on, from the last valid return */
    frost_effects_t effects;
    uint32_t file[FROST_NATIVE_CAPTURE_WORDS];   /* a capture arriving from the controller */
    uint32_t next, crc;                          /* words received so far, and the checksum they belong to */
    uint32_t loads, pieces, held, refused, load_cycles;
    uint32_t parsed;                             /* a checked capture waits for its model */
} post GP5_LARGE_LAST;

static int frost_native_parse(const uint32_t *file, uint32_t bytes)
{
    return !a2r_capture_parse(&capture, file, bytes) && capture.m.nl == FROST_NATIVE_LAYERS;
}

static int frost_native_bind(void)
{
    return !a2r_bind_range(&first, &capture.m, 0, A2_SPLIT, history, sizeof(history));
}

static void fw_init(void)
{
    frost_effects_start(&post.effects);
    ready = frost_native_parse(frost_native_model, sizeof(frost_native_model)) && frost_native_bind();
}

static void frost_native_loaded(int good, uint32_t start)
{
    if (!good)
        ++post.refused;
    start = GP5_CYCLE_COUNT() - start;
    if (start > post.load_cycles)
        post.load_cycles = start;
}

/* The block after the one that checked a complete capture, whatever the link brings: both in one block would be the
 * DSP's highest load. */
static __attribute__((noinline)) void frost_native_install(void)
{
    uint32_t start = GP5_CYCLE_COUNT();
    post.parsed = 0;
    ready = frost_native_bind();
    post.loads += ready;
    frost_native_loaded(ready != 0, start);
}

/* One piece of a capture. The controller repeats the file until this side reports its checksum, so a lost piece only
 * costs another round. The block that stores a piece does not run the model. */
static __attribute__((noinline)) int frost_native_receive(const int32_t *frame)
{
    uint32_t offset = (uint32_t)frame[1], words = (uint32_t)frame[2], total = (uint32_t)frame[3];
    uint32_t crc = (uint32_t)frame[4], start = GP5_CYCLE_COUNT();
    if (!words || (ready && crc == capture.crc))
        return 0;
    if (words > FROST_NATIVE_PIECE_WORDS || total > FROST_NATIVE_CAPTURE_WORDS || offset >= total ||
        words > total - offset) {
        ++post.refused;
        return 0;
    }
    if (!offset) {
        post.next = 0;
        post.crc = crc;
    }
    if (offset != post.next || crc != post.crc)
        return 0;
    for (uint32_t i = 0; i < words; ++i)
        post.file[offset + i] = (uint32_t)frame[FROST_NATIVE_PIECE + i];
    post.next += words;
    ++post.pieces;
    if (post.next == total) {
        post.next = 0;
        /* The old model is gone from here on: sound returns only with a complete, checked capture. */
        ready = 0;
        post.parsed = frost_native_parse(post.file, total * 4) && capture.crc == crc;
        frost_native_loaded(post.parsed != 0, start);
    }
    return 1;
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
    int valid = 0, waiting = (uint32_t)returned[0] == FROST_NATIVE_LOAD;
    if (waiting) {
        ++post.held;
    } else if ((uint32_t)returned[0] != FROST_NATIVE_RETURN) {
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
        if (valid) {
            post.mask = (uint32_t)returned[LW_FLAGS];
            if ((uint32_t)returned[FROST_TUNING_AT] != post.effects.hash)
                frost_effects_tune(&post.effects, returned + FROST_TUNING_AT);
        }
    }
    if (!valid) {
        if (tag > FROST_NATIVE_DELAY && !waiting)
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
    frost_effects_back(&post.effects, left, post.mask);
    for (unsigned i = 0; i < A2R_BLOCK; ++i)
        right[i] = left[i];
    frost_native_pack_record(left, gp5_link_out());
}

static void fw_process(const int32_t *in, int32_t *left, int32_t *right)
{
    const int32_t *returned = gp5_link_in();
    int stored = 1;
    if (post.parsed)
        frost_native_install();
    else
        stored = (uint32_t)returned[0] == FROST_NATIVE_LOAD && frost_native_receive(returned);
    if (ready && !stored) {
        frost_native_send(&first, frost_effects_front(&post.effects, in, post.mask), tag, capture.crc, gp5_link_out());
    } else {
        int32_t *out = gp5_link_out();
        out[LW_DSPCRC] = ready ? (int32_t)capture.crc : 0;
        out[LW_TAG] = (int32_t)tag;
        out[0] = (int32_t)FROST_NATIVE_HELD;
    }
    frost_native_output(left, right);
}

static int fw_command(uint32_t cmd, const uint8_t *payload, uint32_t n)
{
    /* Native profile diagnostics. Platform commands report total load on both cores. */
    (void)payload;
    if (cmd == 0x7F71u && n == 4) {
        /* Stages on, delay and reverb fade steps, then worst cycles since the last read (delay, reverb, all after the
         * cab). */
        frost_post_t *p = &post.effects.post;
        uint32_t report[] = {post.mask, p->delay_gate.steps, p->reverb_gate.steps,
                             p->delay_cycles, p->reverb_cycles, p->total_cycles};
        uint8_t answer[4 + sizeof(report)] = {0x71, 0x7f, sizeof(answer), 0};
        for (unsigned i = 0; i < sizeof(report); ++i)
            answer[4 + i] = (uint8_t)(report[i / 4] >> (8 * (i % 4)));
        p->delay_cycles = p->reverb_cycles = p->total_cycles = 0;
        gp5_reply(answer, sizeof(answer));
        return 1;
    }
    if (cmd == 0x7F72u && n == 4) {
        /* Capture loading: captures bound, pieces stored, blocks held silent, refusals, worst cycles of a check or bind. */
        uint32_t report[] = {post.loads, post.pieces, post.held, post.refused, post.load_cycles};
        uint8_t answer[4 + sizeof(report)] = {0x72, 0x7f, sizeof(answer), 0};
        for (unsigned i = 0; i < sizeof(report); ++i)
            answer[4 + i] = (uint8_t)(report[i / 4] >> (8 * (i % 4)));
        gp5_reply(answer, sizeof(answer));
        return 1;
    }
    if (cmd == 0x7F73u && n == 4) {
        /* Gate, drive, EQ, chorus, wah, compressor: fade steps, then worst cycles since the last read, then those of all before the NAM. */
        frost_effects_t *p = &post.effects;
        uint32_t report[2 * FROST_INSERTS + 1];
        uint8_t answer[4 + sizeof(report)] = {0x73, 0x7f, sizeof(answer), 0};
        for (unsigned i = 0; i < FROST_INSERTS; ++i) {
            report[i] = p->fade[i].steps;
            report[FROST_INSERTS + i] = p->cycles[i];
            p->cycles[i] = 0;
        }
        report[2 * FROST_INSERTS] = p->front_cycles;
        p->front_cycles = 0;
        for (unsigned i = 0; i < sizeof(report); ++i)
            answer[4 + i] = (uint8_t)(report[i / 4] >> (8 * (i % 4)));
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
