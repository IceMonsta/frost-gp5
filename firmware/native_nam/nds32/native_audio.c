#if defined(__NDS32__)
#pragma GCC optimize("O2")       /* Match NAM-Loader's measured controller kernel build. */
#endif
#include "gp5_firmware.h"
#include "../audio.h"
#include "native_audio.h"
#include "storage.h"
#include "../native_model.h"
#include "../native_cab.h"
#include "kernel/a2r.c"
#include "kernel/a2r_blob.c"
#define CABQ_MAX_TAPS 512
#include "cab/cabq.h"

_Static_assert(GP5_SAMPLE_RATE == FROST_NATIVE_RATE && GP5_LINK_WORDS == FROST_NATIVE_WORDS,
               "Native audio profile uses the wrong clock or frame");
_Static_assert(GP5_LINK_TOTAL == FROST_NATIVE_LINK && GP5_USB_PLAY_AT == FROST_NATIVE_PLAYBACK,
               "USB audio is not where this profile leaves room for it");
_Static_assert(sizeof(frost_native_cab) / sizeof(float) == FROST_NATIVE_CAB_TAPS,
               "Cabinet has the wrong tap count");

enum { PLAYING, FADING, FADING_CAB, LOADING, LOADING_CAB };

static a2r_capture_t capture, incoming;
static a2r_state_t last;
static cabq_t cab;
/* Layers A2_SPLIT.. of the fixed A2-Lite shape. */
static int32_t history[40144];
static volatile uint32_t enabled = FROST_NATIVE_START, valid_blocks;
static uint32_t last_tag;
static unsigned received;
static int32_t nam_mix = FROST_NATIVE_UNITY, cab_mix = FROST_NATIVE_UNITY;
static uint32_t model_peak, cab_peak;

/* The main loop owns the capture and cab only in the LOADING states; the link's handler owns them otherwise. */
static volatile unsigned stage, warm, synced, sent_blocks;
static int32_t level = FROST_NATIVE_UNITY;
static uint32_t file[FROST_NATIVE_CAPTURE_WORDS];
static const uint32_t *source;
static uint32_t offset;
static float taps[FROST_NATIVE_CAB_TAPS];
/* Hash and words as they go into a frame. The main loop fills the set that is not in use, then swaps. */
static uint32_t tuning[2][1 + FROST_TUNING_WORDS];
static volatile unsigned tuning_used;
static unsigned want[FROST_STORE_KINDS];
/* Contents by checksum, 0 = built in: a replaced file loads again, an emptied slot falls back. */
static uint32_t playing[FROST_STORE_KINDS], refused[FROST_STORE_KINDS];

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

static void hold(int32_t *out)
{
    out[2] = 0;
    out[0] = (int32_t)FROST_NATIVE_LOAD;
}

static void send_piece(int32_t *out)
{
    uint32_t total = capture.length / 4, words = total - offset;
    if (words > FROST_NATIVE_PIECE_WORDS)
        words = FROST_NATIVE_PIECE_WORDS;
    out[1] = (int32_t)offset;
    out[2] = (int32_t)words;
    out[3] = (int32_t)total;
    out[4] = (int32_t)capture.crc;
    for (uint32_t i = 0; i < words; ++i)
        out[FROST_NATIVE_PIECE + i] = (int32_t)source[offset + i];
    offset = offset + words == total ? 0 : offset + words;
    out[0] = (int32_t)FROST_NATIVE_LOAD;
}

static void process_frame(const int32_t *in, int32_t *out)
{
    static int32_t dry[A2R_BLOCK], model[A2R_BLOCK], wet[A2R_BLOCK];
    /* First, whatever else the frame holds: the computer records what the DSP played, silence included. */
    frost_native_unpack_record(in, wet);
    gp5_usb_audio_record(wet, wet);
    uint32_t tag = (uint32_t)in[LW_TAG];
    unsigned now = stage, held = (uint32_t)in[0] == FROST_NATIVE_HELD;
    out[0] = 0;
    if (!held && (uint32_t)in[0] != FROST_NATIVE_SEND)
        return;
    if (now == LOADING) {
        hold(out);
        return;
    }
    if ((uint32_t)in[LW_DSPCRC] != capture.crc) {
        if (!synced)
            ++sent_blocks;
        send_piece(out);
        return;
    }
    if (held) {
        hold(out);
        return;
    }
    if (!frost_native_valid_shifts((uint32_t)in[LW_SHIFTS]) || (received && (int32_t)(tag - last_tag) <= 0))
        return;

    synced = 1;
    last_tag = tag;
    received = 1;
    uint32_t start = GP5_CYCLE_COUNT();
    frost_native_finish(&last, in, dry, model);
    if (now == LOADING_CAB) {
        ++valid_blocks;
        hold(out);
        return;
    }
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
    ++valid_blocks;

    if (now != PLAYING) {                    /* down to silence, then the main loop loads */
        for (unsigned i = 0; i < A2R_BLOCK; ++i) {
            level = frost_native_bypass_step(level, 0);
            out[LW_Y + i] = frost_native_mix(0, out[LW_Y + i], level);
        }
        if (!level)
            stage = now == FADING ? LOADING : LOADING_CAB;
    } else if (warm) {                       /* history fills with the guitar first; the DSP fades in after it */
        --warm;
        hold(out);
        return;
    }
    out[LW_CAPCRC] = (int32_t)capture.crc;
    out[LW_FLAGS] = (int32_t)mask;           /* the DSP runs the effects */
    const uint32_t *settings = tuning[tuning_used];
    for (unsigned i = 0; i < 1 + FROST_TUNING_WORDS; ++i)
        out[FROST_TUNING_AT + i] = (int32_t)settings[i];
    out[LW_RTAG] = (int32_t)tag;
    out[LW_CAB] = (int32_t)cab_peak;
    out[LW_CTLCYC] = (int32_t)model_peak;
    out[0] = (int32_t)FROST_NATIVE_RETURN;
}

static int is_finite(float value)
{
    union { float f; uint32_t u; } bits = {value};
    return (bits.u & 0x7f800000u) != 0x7f800000u;
}

/* Only the shape the profile was measured with: the same layers, so the same load and memory. */
static int bind_capture(const uint32_t *data, unsigned bytes, a2r_capture_t *into, a2r_state_t *state)
{
    static const uint16_t dilation[FROST_NATIVE_LAYERS] = {
        1, 3, 7, 17, 41, 101, 239, 1, 3, 7, 17, 41, 101, 239, 1, 13, 1, 3, 7, 17, 41, 101, 239,
    };
    if (a2r_capture_parse(into, data, bytes) || into->length != bytes || !into->crc ||
        into->m.nl != FROST_NATIVE_LAYERS || into->m.kh != 16 || !is_finite(into->m.hb) || !is_finite(into->m.hs) ||
        into->m.eh < 0 || into->m.ehw < 0 || into->m.eh + into->m.ehw > 62)
        return 0;
    for (unsigned i = 0; i < FROST_NATIVE_LAYERS; ++i) {
        const a2r_layer_def_t *layer = &into->layers[i];
        int head = layer->ez - into->m.eh, residual = layer->er - into->m.X;
        if (layer->K != (i == 14 || i == 15 ? 15 : 6) || layer->D != dilation[i] ||
            head < 0 || head > 30 || residual < -30 || residual > 30)
            return 0;
    }
    return !state || !a2r_bind_range(state, &into->m, A2_SPLIT, FROST_NATIVE_LAYERS, history, sizeof(history));
}

static int read_cab(unsigned slot)
{
    static uint32_t data[FROST_CAB_BYTES / 4];
    float sum = 0;
    if (frost_store_read(FROST_STORE_CAB, slot, data) != FROST_CAB_BYTES || data[0] != 0x31424143u ||
        data[1] != FROST_NATIVE_CAB_TAPS || data[2] != FROST_NATIVE_RATE)
        return 0;
    for (unsigned i = 0; i < FROST_NATIVE_CAB_TAPS; ++i) {
        union { uint32_t u; float f; } value = {data[4 + i]};
        if (!is_finite(value.f))
            return 0;
        taps[i] = value.f;
        sum += value.f < 0 ? -value.f : value.f;
    }
    return sum > 0 && sum <= 32;
}

static uint32_t wanted(unsigned kind)
{
    return frost_store_crc(kind, want[kind]);
}

/* Reads and checks what is wanted while the old sound plays. */
static int stage_capture(void)
{
    uint32_t crc = wanted(FROST_STORE_CAPTURE);
    unsigned bytes = crc ? frost_store_read(FROST_STORE_CAPTURE, want[FROST_STORE_CAPTURE], file) : 0;
    return !crc || (bytes && bind_capture(file, bytes, &incoming, 0));
}

static int stage_cab(void)
{
    if (wanted(FROST_STORE_CAB))
        return read_cab(want[FROST_STORE_CAB]);
    for (unsigned i = 0; i < FROST_NATIVE_CAB_TAPS; ++i)
        taps[i] = frost_native_cab[i];
    return 1;
}

/* The handler leaves the capture alone here. The file was checked before, or is the built-in one. */
static int load_capture(uint32_t crc)
{
    source = crc ? file : frost_native_model;
    offset = 0;
    synced = sent_blocks = 0;
    playing[FROST_STORE_CAPTURE] = crc;
    return bind_capture(source, crc ? incoming.length : sizeof(frost_native_model), &capture, &last);
}

int frost_native_start(unsigned capture_slot, unsigned cab_slot)
{
    want[FROST_STORE_CAPTURE] = capture_slot;
    want[FROST_STORE_CAB] = cab_slot;
    for (unsigned kind = 0; kind < FROST_STORE_KINDS; ++kind) {
        if (kind == FROST_STORE_CAPTURE ? stage_capture() : stage_cab()) {
            playing[kind] = wanted(kind);
            continue;
        }
        refused[kind] = wanted(kind);
        want[kind] = 0;
        if (kind == FROST_STORE_CAB)
            stage_cab();
    }
    if (!load_capture(wanted(FROST_STORE_CAPTURE)))
        return 0;
    warm = playing[FROST_STORE_CAPTURE] ? FROST_NATIVE_WARM : 0;
    cabq_tables();
    cab.variant = 1;                         /* upstream's radix-4 cabinet FFT */
    cabq_set(&cab, taps, FROST_NATIVE_CAB_TAPS);
    gp5_link_start(process_frame);
    return 1;
}

void frost_native_select(unsigned capture_slot, unsigned cab_slot)
{
    if (want[FROST_STORE_CAPTURE] != capture_slot)
        refused[FROST_STORE_CAPTURE] = 0;
    if (want[FROST_STORE_CAB] != cab_slot)
        refused[FROST_STORE_CAB] = 0;
    want[FROST_STORE_CAPTURE] = capture_slot;
    want[FROST_STORE_CAB] = cab_slot;
}

static unsigned differs(unsigned kind)
{
    uint32_t crc = wanted(kind);
    return crc != playing[kind] && (!crc || crc != refused[kind]);
}

void frost_native_poll(void)
{
    static unsigned changing;                /* kinds staged for the load in progress */
    static uint32_t staged[FROST_STORE_KINDS];
    unsigned now = stage;
    if (now == LOADING || now == LOADING_CAB) {
        int32_t blocks = 0;
        if (changing & 2u) {
            cabq_set(&cab, taps, FROST_NATIVE_CAB_TAPS);
            playing[FROST_STORE_CAB] = staged[FROST_STORE_CAB];
            blocks = FROST_NATIVE_CAB_TAPS / A2R_BLOCK;
        }
        if (changing & 1u) {
            load_capture(staged[FROST_STORE_CAPTURE]);
            blocks = FROST_NATIVE_WARM;
        }
        warm = (unsigned)blocks;
        level = FROST_NATIVE_UNITY;
        __sync_synchronize();
        stage = PLAYING;
        return;
    }
    if (now != PLAYING)
        return;
    if (!synced && sent_blocks > 1500 && playing[FROST_STORE_CAPTURE]) {
        /* The DSP never took the capture: two seconds of repeats. Back to the one it was built with. */
        refused[FROST_STORE_CAPTURE] = playing[FROST_STORE_CAPTURE];
        want[FROST_STORE_CAPTURE] = 0;
        staged[FROST_STORE_CAPTURE] = 0;
        changing = 1;
        stage = LOADING;
        return;
    }
    if (!synced || warm)
        return;
    changing = 0;
    for (unsigned kind = 0; kind < FROST_STORE_KINDS; ++kind) {
        if (!differs(kind))
            continue;
        staged[kind] = wanted(kind);
        unsigned good = (unsigned)(kind == FROST_STORE_CAPTURE ? stage_capture() : stage_cab());
        changing |= good << kind;
        refused[kind] = good ? 0 : staged[kind];
    }
    if (changing)
        stage = changing & 1u ? FADING : FADING_CAB;
}

unsigned frost_native_busy(void)
{
    return stage != PLAYING || warm || !synced;
}

unsigned frost_native_fault(void)
{
    unsigned faults = 0;
    for (unsigned kind = 0; kind < FROST_STORE_KINDS; ++kind)
        faults |= (unsigned)(refused[kind] != 0) << kind;
    return faults;
}

void frost_native_enable(unsigned mask)
{
    enabled = mask & FROST_NATIVE_ALL;
}

void frost_native_tune(const frost_tuning_t *wanted)
{
    union { frost_tuning_t tuning; uint32_t word[FROST_TUNING_WORDS]; } set = {*wanted};
    unsigned next = !tuning_used;
    for (unsigned i = 0; i < FROST_TUNING_WORDS; ++i)
        tuning[next][1 + i] = set.word[i];
    tuning[next][0] = frost_tuning_hash(set.word);
    __sync_synchronize();
    tuning_used = next;
}

uint32_t frost_native_blocks(void)
{
    return valid_blocks;
}

uint32_t frost_native_capture_crc(void)
{
    return capture.crc;
}
