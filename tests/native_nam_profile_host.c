/* Exercises the Frost DSP and controller callbacks with OpenGP5's frame timing. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef FROST_TEST_DSP

/* The firmware runs on separate chips. Give its DSP kernel a separate copy in the host process too. */
#define a2r_mem_bytes test_dsp_mem_bytes
#define a2r_mem_bytes_range test_dsp_mem_bytes_range
#define a2r_bind test_dsp_bind
#define a2r_bind_range test_dsp_bind_range
#define a2r_run test_dsp_run
#define a2r_reset test_dsp_reset
#define a2r_prime test_dsp_prime
#define a2r_process test_dsp_process
#define a2r_crc32 test_dsp_crc32
#define a2r_capture_parse test_dsp_capture_parse
#define a2r_capture_crc_field test_dsp_capture_crc_field
#define GP5_LARGE
#define GP5_LARGE_LAST
#define GP5_CODE_RAM
#define GP5_CYCLE_COUNT() 0u
#include "audio.h"

static int32_t link_in[FROST_NATIVE_LINK], link_out[FROST_NATIVE_LINK];
static const int32_t *gp5_link_in(void) { return link_in; }
static int32_t *gp5_link_out(void) { return link_out; }
static void gp5_reply(const uint8_t *reply, uint32_t size) { (void)reply; (void)size; }
#include "dsp/firmware.h"

void frost_test_dsp_start(void) { fw_init(); }

void frost_test_dsp_block(const int32_t *in, int32_t *left, int32_t *to_controller, const int32_t *from_controller)
{
    int32_t right[A2R_BLOCK];
    fw_link_early(in, link_out);
    /* DSP sends its prior block's words and sees the reply on the next block. */
    memcpy(to_controller, link_out, sizeof(link_out));
    fw_process(in, left, right);
    assert(memcmp(left, right, sizeof(right)) == 0);
    memcpy(link_in, from_controller, sizeof(link_in));
}

#else

#include "audio.h"
#include "native_model.h"
#include "native_cab.h"
#include "kernel/a2r_blob.h"
#include "nds32/native_audio.h"
#include "nds32/storage.h"
#define GP5_CYCLE_COUNT() 0u
#include "dsp/effects.h"

enum { MODE_SAMPLES = 8192, MODES = 5, TOTAL = MODE_SAMPLES * MODES };
/* Four post-effect cases: sound for one second, then two seconds of silence. */
enum { CASES = 4, SOUND = 48000 / 64 * 64, CASE_SAMPLES = 3 * SOUND, SETTLE = SOUND };
static a2r_capture_t capture;
static a2r_state_t whole;
static int32_t model_history[45000], expected_model[TOTAL], dry[TOTAL];
static void (*controller)(const int32_t *, int32_t *);

void frost_test_dsp_start(void);
void frost_test_dsp_block(const int32_t *in, int32_t *left, int32_t *to_controller, const int32_t *from_controller);

void gp5_link_start(void (*callback)(const int32_t *, int32_t *))
{
    controller = callback;
}

/* Four blocks from input to output, checked sample by sample in the first part. */
static unsigned chain_blocks;
static int32_t chain_input[FROST_NATIVE_LINK], chain_replies[2][FROST_NATIVE_LINK];

/* What the computer records: every block the DSP played, one block later, whatever the frame around it was. */
static int32_t recorded[A2R_BLOCK], heard[A2R_BLOCK];
static unsigned records, loudest;
void gp5_usb_audio_record(const int32_t *left, const int32_t *right)
{
    ++records;
    for (unsigned i = 0; i < A2R_BLOCK; ++i) {
        assert(left[i] == right[i]);
        recorded[i] = left[i];
    }
}

static void run_controller(const int32_t *in, int32_t *out, const int32_t *played)
{
    enum { MARK = 0x5A17C0DE };
    unsigned before = records;
    for (unsigned i = FROST_NATIVE_PLAYBACK; i < FROST_NATIVE_LINK; ++i)
        out[i] = MARK;
    controller(in, out);
    for (unsigned i = FROST_NATIVE_PLAYBACK; i < FROST_NATIVE_LINK; ++i)
        assert(out[i] == MARK);              /* the computer's playback goes there */
    assert(records == before + 1);
    for (unsigned i = 0; i < A2R_BLOCK; ++i) {
        assert(recorded[i] == (heard[i] & (int32_t)0xFFFF0000));
        unsigned size = (unsigned)abs(recorded[i] / 65536);
        loudest = size > loudest ? size : loudest;
    }
    memcpy(heard, played, sizeof(heard));
}

static void chain_block(const int32_t *in, int32_t *out, int damaged)
{
    int32_t *returning = chain_replies[chain_blocks & 1u], refused[FROST_NATIVE_LINK];
    if (damaged) {
        memcpy(refused, returning, sizeof(refused));
        --refused[LW_RTAG];
        refused[LW_FLAGS] ^= FROST_NATIVE_ALL;
    }
    frost_test_dsp_block(in, out, chain_input, damaged ? refused : returning);
    run_controller(chain_input, returning, out);
    ++chain_blocks;
}

static double level_db(const float *signal, unsigned from, unsigned to)
{
    double sum = 0;
    for (unsigned i = from; i < to; ++i)
        sum += (double)signal[i] * signal[i];
    return 10 * log10(sum / (to - from) + 1e-30);
}

/* An impulse, a burst of chord and plucked notes, all well inside full scale. */
static int32_t case_input(unsigned i, unsigned impulse)
{
    if (impulse)
        return i == 0 ? 1 << 30 : 0;
    double t = (double)i / FROST_NATIVE_RATE, pluck = exp(-6.0 * fmod(t, 0.25));
    return i >= SOUND ? 0 : (int32_t)(2147483648.0 * 0.1 * pluck * (1 - exp(-400 * fmod(t, 0.25))) *
        (0.4 * sin(2073.5 * t) + 0.35 * sin(3103.0 * t) + 0.25 * sin(6207.0 * t)));
}

static void settle(unsigned mask)
{
    int32_t silence[A2R_BLOCK] = {0}, output[A2R_BLOCK];
    /* Both effects stop and clear first, so every case starts from the same empty state. */
    frost_native_enable(mask & FROST_NATIVE_BOTH);
    for (unsigned i = 0; i < SETTLE; i += A2R_BLOCK) {
        if (i == SETTLE / 2)
            frost_native_enable(mask);
        chain_block(silence, output, 0);
    }
}

static void run_case(unsigned mask, unsigned impulse, float *result)
{
    settle(mask);
    for (unsigned i = 0; i < CASE_SAMPLES; i += A2R_BLOCK) {
        int32_t in[A2R_BLOCK], out[A2R_BLOCK];
        for (unsigned j = 0; j < A2R_BLOCK; ++j)
            in[j] = case_input(i + j, impulse);
        chain_block(in, out, 0);
        for (unsigned j = 0; j < A2R_BLOCK; ++j) {
            assert(out[j] != INT32_MAX && out[j] != INT32_MIN);
            result[i + j] = (float)out[j] / 2147483648.0f;
        }
    }
}

/* The delay written out plainly at double precision, driven by what the DSP receives. */
static void reference_delay(const float *in, float *out)
{
    static double line[7680];
    double tone[2] = {0}, x1 = 0, h[3] = {0};
    const double pole = pow(1 / (1 + 2 * M_PI * 7000 / 44100), 2 * 44100.0 / 48000.0);
    memset(line, 0, sizeof(line));
    for (unsigned i = 0; i < CASE_SAMPLES; i += 2) {
        double *slot = &line[i / 2 % 7680], u = 0.25 * x1 + 0.5 * in[i] + 0.25 * in[i + 1];
        tone[0] += (1 - pole) * (*slot - tone[0]);
        tone[1] += (1 - pole) * (tone[0] - tone[1]);
        *slot = u + 0.291 * tone[1];
        x1 = in[i + 1];
        out[i] = (float)(in[i] + 0.6 * h[1]);
        out[i + 1] = (float)(in[i + 1] + 0.6 * (9 * (h[1] + h[0]) - h[2] - tone[1]) / 16);
        h[2] = h[1];
        h[1] = h[0];
        h[0] = tone[1];
    }
}

static double relative_db(const float *signal, const float *reference, const float *dry)
{
    double error = 0, energy = 0;
    for (unsigned i = 0; i < CASE_SAMPLES; ++i) {
        double delta = (double)signal[i] - reference[i], wet = (double)reference[i] - dry[i];
        error += delta * delta;
        energy += wet * wet;
    }
    return 10 * log10(error / energy + 1e-30);
}

static void write_wav(const char *directory, const char *name, const float *signal)
{
    char path[512];
    uint32_t bytes = CASE_SAMPLES * 4;
    uint32_t header[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00010003, FROST_NATIVE_RATE,
                           FROST_NATIVE_RATE * 4, 0x00200004, 0x61746164, bytes};
    snprintf(path, sizeof(path), "%s/%s.wav", directory, name);
    FILE *file = fopen(path, "wb");
    assert(file && fwrite(header, sizeof(header), 1, file) == 1 && fwrite(signal, bytes, 1, file) == 1);
    fclose(file);
}

static void check_post_effects(const char *directory)
{
    static const char *const names[CASES] = {"nam-cab", "nam-cab-delay", "nam-cab-reverb", "nam-cab-delay-reverb"};
    static const unsigned masks[CASES] = {0, FROST_NATIVE_ECHO, FROST_NATIVE_REVERB,
                                         FROST_NATIVE_ECHO | FROST_NATIVE_REVERB};
    static float impulse[CASES][CASE_SAMPLES], played[CASES][CASE_SAMPLES], reference[CASE_SAMPLES];
    const unsigned latency = FROST_NATIVE_DELAY * A2R_BLOCK, echo = 15360;

    /* NAM and cab bypassed: the impulse reaches the effects unchanged, four blocks late. */
    for (unsigned c = 0; c < CASES; ++c)
        run_case(masks[c], 1, impulse[c]);
    for (unsigned i = 0; i < CASE_SAMPLES; ++i)
        assert(impulse[0][i] == (i == latency ? 0.5f : 0.0f));

    for (unsigned repeat = 1; repeat <= 3; ++repeat) {
        unsigned from = latency + repeat * echo, at = from - 200;
        for (unsigned i = from - 200; i < from + 200; ++i)
            if (fabsf(impulse[1][i]) > fabsf(impulse[1][at]))
                at = i;
        printf("delay repeat %u         %.2f ms after the dry impulse, level %.1f dB\n", repeat,
               1000.0 * (at - latency) / FROST_NATIVE_RATE, 20 * log10(fabsf(impulse[1][at]) / 0.5));
        assert(at >= from && at - from < 5 + 3 * repeat);
    }
    for (unsigned i = latency + 1; i < latency + echo; ++i)
        assert(impulse[1][i] == 0.0f);
    reference_delay(impulse[0], reference);
    double relative = relative_db(impulse[1], reference, impulse[0]);
    printf("delay impulse          %.1f dBc vs double-precision reference\n", relative);
    assert(relative < -45.0);

    unsigned first = latency + 1;
    while (first < CASE_SAMPLES && fabsf(impulse[2][first]) < 1e-4f)
        ++first;
    double early = level_db(impulse[2], latency + 4800, latency + 9600);
    double late = level_db(impulse[2], latency + 28800, latency + 33600);
    double rt60 = 60 / ((early - late) / 0.5);
    printf("reverb impulse         first reflection %.2f ms, decay time (RT60) %.2f s, dry level %.2f dB\n",
           1000.0 * (first - latency) / FROST_NATIVE_RATE, rt60, 20 * log10(impulse[2][latency] / 0.5));
    assert(first - latency > 1000 && first - latency < 1200 && rt60 > 1.1 && rt60 < 1.7);
    assert(fabsf(impulse[2][latency] - 0.3f) < 1e-6f);
    /* The reverb follows the delay: its tail restarts after each repeat. */
    assert(level_db(impulse[3], latency + echo + 2400, latency + echo + 7200) >
           level_db(impulse[2], latency + echo + 2400, latency + echo + 7200) + 6);

    /* The complete chain with music, then silence. */
    puts("Four cases, NAM + cab on      sound      0.1-0.3 s   0.5-0.7 s   1.8-2.0 s after the last note");
    for (unsigned c = 0; c < CASES; ++c) {
        run_case(FROST_NATIVE_BOTH | masks[c], 0, played[c]);
        unsigned end = latency + SOUND;
        float peak = 0;
        for (unsigned i = 0; i < CASE_SAMPLES; ++i) {
            assert(isfinite(played[c][i]));
            peak = fmaxf(peak, fabsf(played[c][i]));
        }
        printf("  %-22s %7.1f dB %9.1f %11.1f %11.1f   peak %.1f dBFS\n", names[c],
               level_db(played[c], latency, end), level_db(played[c], end + 4800, end + 14400),
               level_db(played[c], end + 24000, end + 33600), level_db(played[c], end + 86400, end + 95700),
               20 * log10(peak));
        if (directory)
            write_wav(directory, names[c], played[c]);
    }
    reference_delay(played[0], reference);
    relative = relative_db(played[1], reference, played[0]);
    printf("delay after NAM + cab  %.1f dBc vs reference on the baseline output\n", relative);
    assert(relative < -45.0);
    for (unsigned c = 1; c < CASES; ++c)
        for (unsigned other = 0; other < c; ++other) {
            float most = 0;
            for (unsigned i = 0; i < CASE_SAMPLES; ++i)
                most = fmaxf(most, fabsf(played[c][i] - played[other][i]));
            assert(most > 0.01f);
        }
    unsigned after = latency + SOUND;
    assert(level_db(played[2], after + 4800, after + 14400) > level_db(played[0], after + 4800, after + 14400) + 10);
    assert(level_db(played[2], after + 4800, after + 14400) > level_db(played[2], after + 24000, after + 33600) + 12);

    /* Switching in the middle of a sound: every pair of settings, one second each, against a steady dry input. */
    float previous = 0, jump = 0, steady = 0;
    unsigned order[] = {0, 1, 3, 2, 0, 2, 3, 1, 0, 3, 0};
    for (unsigned step = 0; step < sizeof(order) / sizeof(order[0]); ++step) {
        frost_native_enable(masks[order[step]]);
        for (unsigned i = 0; i < SOUND; i += A2R_BLOCK) {
            int32_t in[A2R_BLOCK], out[A2R_BLOCK];
            for (unsigned j = 0; j < A2R_BLOCK; ++j)
                in[j] = (int32_t)(3e8 * sin(2 * M_PI * 200 * ((step * SOUND + i + j) % 240) / 48000.0));
            chain_block(in, out, 0);
            for (unsigned j = 0; j < A2R_BLOCK; ++j) {
                float sample = (float)out[j] / 2147483648.0f, slope = fabsf(sample - previous);
                previous = sample;
                if (step == 0 && i > 1024)
                    steady = fmaxf(steady, slope);
                if (step)
                    jump = fmaxf(jump, slope);
            }
        }
    }
    printf("switching              largest sample step %.4f, steady tone %.4f\n", jump, steady);
    assert(jump < 2.2f * steady);

    /* A refused return is silence for the effects, its flags are ignored and the tail goes on. */
    settle(FROST_NATIVE_ECHO);
    unsigned tail = 0;
    for (unsigned block = 0; block < 500; ++block) {
        int32_t in[A2R_BLOCK], out[A2R_BLOCK];
        for (unsigned j = 0; j < A2R_BLOCK; ++j)
            in[j] = block < 100 ? case_input(block * A2R_BLOCK + j, 0) : 0;
        chain_block(in, out, block >= 200 && block < 230);
        for (unsigned j = 0; j < A2R_BLOCK; ++j)
            tail += block > 256 && out[j];
    }
    assert(tail > 1000);
    printf("refused returns        delay tail continues through 30 damaged frames with wrong flags\n");

    /* Off again: the baseline comes back bit for bit. */
    run_case(FROST_NATIVE_BOTH, 0, reference);
    assert(!memcmp(reference, played[0], sizeof(reference)));
    puts("both off again         identical to the NAM + cab baseline, bit for bit");
}

/* Your own files: a second capture and cab in storage, switched while the chain plays. */
enum { VARIANT = 3, DAMAGED = 4, OTHER_SHAPE = 5, OWN_CAB = 2 };
static uint32_t variant[sizeof(frost_native_model) / 4];
static uint32_t own_cab[4 + FROST_NATIVE_CAB_TAPS] = {0x31424143u, FROST_NATIVE_CAB_TAPS, FROST_NATIVE_RATE, 0};
static double played_in[1 << 19], played_model[2][1 << 19];
static unsigned played_count;
static a2r_state_t reference_state[2];
static a2r_capture_t reference_capture[2];

static void store(unsigned kind, unsigned slot, unsigned second, uint32_t sequence, const uint32_t *data, unsigned bytes)
{
    uint32_t address = kind == FROST_STORE_CAPTURE ? FROST_STORE_BASE + (2 * (slot - 1) + second) * FROST_STORE_CAPTURE_BANK
                                                   : FROST_STORE_CABS + (2 * (slot - 1) + second) * FROST_STORE_CAB_BANK;
    frost_store_header_t header = {FROST_STORE_MAGIC, sequence, kind | slot << 8 | FROST_STORE_VERSION << 16, bytes,
                                   a2r_crc32((const uint8_t *)data, bytes), "Test", {0}, 0};
    header.check = a2r_crc32((const uint8_t *)&header, sizeof(header) - 4);
    memcpy(test_flash + address, &header, sizeof(header));
    memcpy(test_flash + address + sizeof(header), data, bytes);
}

/* Plays blocks of a steady phrase. Returns the last silent block after the first sounding one, or 0. */
static unsigned play(unsigned blocks, int damage, float *largest_step, int32_t *record)
{
    static int32_t previous;
    unsigned silent = 0;
    for (unsigned block = 0; block < blocks; ++block) {
        int32_t in[A2R_BLOCK], out[A2R_BLOCK], model[A2R_BLOCK], peak = 0;
        for (unsigned j = 0; j < A2R_BLOCK; ++j) {
            in[j] = (int32_t)(1.6e8 * (sin(0.0432 * (played_count + j)) + 0.5 * sin(0.0811 * (played_count + j))));
            played_in[played_count + j] = in[j];
        }
        for (unsigned which = 0; which < 2; ++which) {
            a2r_process(&reference_state[which], in, model);
            for (unsigned j = 0; j < A2R_BLOCK; ++j)
                played_model[which][played_count + j] = model[j];
        }
        chain_block(in, out, damage && block % damage == 3);
        if (block % 7 == 0)
            frost_native_poll();             /* the main loop's 10 ms tick */
        for (unsigned j = 0; j < A2R_BLOCK; ++j) {
            float step = fabsf((float)out[j] - (float)previous) / 2147483648.0f;
            if (largest_step)
                *largest_step = fmaxf(*largest_step, step);
            previous = out[j];
            peak |= out[j];
            if (record)
                record[block * A2R_BLOCK + j] = out[j];
        }
        if (!peak)
            silent = block;
        played_count += A2R_BLOCK;
        assert(played_count < sizeof(played_in) / sizeof(played_in[0]));
    }
    return silent;
}

/* The last blocks against the whole capture in one piece and a plain convolution. */
static void check_sound(const char *name, unsigned which, const float *taps)
{
    static int32_t out[64 * A2R_BLOCK];
    double error = 0, energy = 0;
    play(64, 0, 0, out);
    unsigned from = played_count - 64 * A2R_BLOCK - FROST_NATIVE_DELAY * A2R_BLOCK;
    for (unsigned i = 0; i < 64 * A2R_BLOCK; ++i) {
        double expected = 0;
        for (unsigned j = 0; j < FROST_NATIVE_CAB_TAPS; ++j)
            expected += taps[j] * played_model[which][from + i - j];
        error += (out[i] - expected) * (out[i] - expected);
        energy += expected * expected;
    }
    double relative = 10 * log10(error / energy);
    printf("  %-20s %.2f dBc vs host reference\n", name, relative);
    assert(relative < -65);
}

static void reseal(uint32_t *data)
{
    data[2] = a2r_crc32((const uint8_t *)(data + 3), sizeof(variant) - 12);
}

static void check_files(void)
{
    static int32_t memory[2][45000];
    float steady = 0, step = 0, *own_taps = (float *)(own_cab + 4);
    memset(test_flash, 0xff, TEST_FLASH_BYTES);
    memcpy(variant, frost_native_model, sizeof(variant));
    int16_t *weights = (int16_t *)variant;
    for (unsigned i = 34 + 32; i < 34 + 32 + 54; ++i)
        weights[i] = (int16_t)(weights[i] / 2);  /* the first layer's convolution */
    reseal(variant);
    for (unsigned i = 0; i < FROST_NATIVE_CAB_TAPS; ++i)
        own_taps[i] = 0.08f * expf(-0.02f * (float)i) * (1 + cosf(0.3f * (float)i));
    store(FROST_STORE_CAPTURE, VARIANT, 0, 1, variant, sizeof(variant));
    store(FROST_STORE_CAB, OWN_CAB, 0, 1, own_cab, sizeof(own_cab));
    store(FROST_STORE_CAPTURE, DAMAGED, 0, 1, frost_native_model, sizeof(frost_native_model));
    test_flash[FROST_STORE_BASE + 2 * (DAMAGED - 1) * FROST_STORE_CAPTURE_BANK + 1000] ^= 4;
    variant[17] ^= 5u ^ 6u;                      /* first layer: five taps instead of six, sealed again */
    reseal(variant);
    store(FROST_STORE_CAPTURE, OTHER_SHAPE, 0, 1, variant, sizeof(variant));
    variant[17] ^= 5u ^ 6u;
    reseal(variant);
    frost_store_scan();

    assert(!a2r_capture_parse(&reference_capture[0], frost_native_model, sizeof(frost_native_model)) &&
           !a2r_bind(&reference_state[0], &reference_capture[0].m, memory[0], sizeof(memory[0])) &&
           !a2r_capture_parse(&reference_capture[1], variant, sizeof(variant)) &&
           !a2r_bind(&reference_state[1], &reference_capture[1].m, memory[1], sizeof(memory[1])));

    puts("Files switched while playing");
    frost_native_enable(FROST_NATIVE_BOTH);
    play(400, 0, 0, 0);
    play(100, 0, &steady, 0);
    check_sound("built-in", 0, frost_native_cab);

    frost_native_select(VARIANT, 0);
    unsigned silent = play(300, 0, &step, 0);
    printf("  a new capture is heard %.0f ms after the choice\n", (silent + 1) * 64 / 48.0);
    assert(silent > 100 && silent < 170 && !frost_native_busy() && !frost_native_fault());
    check_sound("own capture", 1, frost_native_cab);
    frost_native_select(VARIANT, OWN_CAB);
    silent = play(200, 0, &step, 0);
    printf("  a new cab is heard %.0f ms after the choice\n", (silent + 1) * 64 / 48.0);
    assert(silent && silent < 40);
    check_sound("own capture and cab", 1, own_taps);
    printf("  largest sample step %.4f across both changes, %.4f in the steady sound\n", step, steady);
    assert(step < 1.5f * steady);

    /* Refused files leave the sound alone. */
    static int32_t before[64 * A2R_BLOCK];
    for (unsigned slot = DAMAGED; slot <= OTHER_SHAPE; ++slot) {
        frost_native_select(slot, OWN_CAB);
        assert(!play(64, 0, 0, before) && frost_native_fault() == 1);
    }
    check_sound("after refused files", 1, own_taps);

    /* Every link frame that the damage hits is refused; the transfer starts over until the checksum fits. */
    frost_native_select(0, 0);
    play(1200, 11, 0, 0);
    play(200, 0, 0, 0);
    assert(!frost_native_busy() && !frost_native_fault());
    check_sound("built-in, bad link", 0, frost_native_cab);

    /* The delay keeps ringing through a switch. */
    frost_native_enable(FROST_NATIVE_BOTH | FROST_NATIVE_ECHO);
    play(400, 0, 0, 0);
    frost_native_select(VARIANT, 0);
    assert(!play(300, 0, 0, 0));
    frost_native_enable(FROST_NATIVE_BOTH);
    play(100, 0, 0, 0);

    /* A file replaced or removed in the slot that plays, and several choices in a row. */
    store(FROST_STORE_CAPTURE, VARIANT, 1, 2, frost_native_model, sizeof(frost_native_model));
    frost_store_scan();
    play(300, 0, 0, 0);
    check_sound("replaced in its slot", 0, frost_native_cab);
    frost_native_select(VARIANT, OWN_CAB);
    play(3, 0, 0, 0);
    frost_native_select(0, 0);
    play(2, 0, 0, 0);
    memset(test_flash + FROST_STORE_BASE, 0xff, FROST_STORE_END - FROST_STORE_BASE);
    frost_store_scan();
    frost_native_select(VARIANT, OWN_CAB);
    play(500, 0, 0, 0);
    assert(!frost_native_busy());
    check_sound("removed: built-in", 0, frost_native_cab);

    /* Started with a saved file: the DSP boots with the built-in capture and is sent the other one. */
    store(FROST_STORE_CAPTURE, VARIANT, 0, 1, variant, sizeof(variant));
    store(FROST_STORE_CAB, OWN_CAB, 0, 1, own_cab, sizeof(own_cab));
    frost_store_scan();
    assert(frost_native_start(VARIANT, OWN_CAB));
    play(300, 0, 0, 0);
    assert(!frost_native_busy() && !frost_native_fault());
    check_sound("saved file at start", 1, own_taps);
    assert(frost_native_start(DAMAGED, 0));
    play(300, 0, 0, 0);
    check_sound("damaged at start", 0, frost_native_cab);
}

static double convolution(unsigned i, const int32_t *signal)
{
    double sample = 0.0;
    for (unsigned j = 0; j < FROST_NATIVE_CAB_TAPS && j <= i; ++j)
        sample += (double)frost_native_cab[j] * signal[i - j];
    return sample;
}

/* All eight stages against the same effects around the whole capture and a plain convolution, in the chain's order. */
static void check_whole_chain(void)
{
    enum { QUIET = 400, BLOCKS = QUIET + 750 };
    static frost_effects_t before, after;
    static int32_t model[BLOCKS * A2R_BLOCK];
    static const char *const names[] = {"gate", "drive", "EQ", "chorus", "wah", "compressor", "all ten stages",
                                        "other settings", "all eight before NAM", "all eight after cab",
                                        "backwards, 4 before", "mixed, 6 before"};
    static const uint32_t orders[] = {0x08FAC688u, 0x00FAC688u, 0x04053977u, 0x06543C7Cu};
    static const uint32_t masks[] = {FROST_NATIVE_GATE, FROST_NATIVE_DRIVE, FROST_NATIVE_EQ, FROST_NATIVE_CHORUS,
                                     FROST_NATIVE_WAH, FROST_NATIVE_COMP, FROST_NATIVE_ALL, FROST_NATIVE_ALL,
                                     FROST_NATIVE_ALL, FROST_NATIVE_ALL, FROST_NATIVE_ALL, FROST_NATIVE_ALL};
    union { frost_tuning_t tuning; uint32_t word[FROST_TUNING_WORDS]; } other = {{
        .gate_threshold = 0.002f, .drive_gain = 20, .drive_bandwidth = 0.7f, .drive_tone = 0.4f, .drive_level = 0.5f,
        .wah_base = 900, .wah_reach = 3, .wah_release = 0.0002f, .comp_gain = 3, .comp_level = 0.6f,
        .eq_low = 1.5f, .eq_mid = 0.7f, .eq_high = 1.1f, .chorus_depth = 100, .chorus_turn = 0.002f, .chorus_mix = 0.5f,
        .delay_feedback = 0.5f, .delay_level = 0.4f, .reverb_gain = {0.8f, 0.79f, 0.78f, 0.77f}, .reverb_damp = 0.3f,
        .reverb_mix = 0.2f, .delay_length = 5000, .order = FROST_ORDER_START}};
    int32_t frame[1 + FROST_TUNING_WORDS];
    for (unsigned c = 0; c < sizeof(masks) / sizeof(masks[0]); ++c) {
        double error = 0, energy = 0, change = 0;
        memset(&before, 0, sizeof(before));
        memset(&after, 0, sizeof(after));
        frost_effects_start(&before);
        frost_effects_start(&after);
        if (c >= 7) {                        /* settled before the sound starts */
            if (c > 7)
                other.tuning.order = orders[c - 8];
            assert(frost_order_valid(other.tuning.order));
            memcpy(frame + 1, other.word, sizeof(other));
            frame[0] = (int32_t)frost_tuning_hash(other.word);
            frost_native_tune(&other.tuning);
            frost_effects_tune(&before, frame);
            frost_effects_tune(&after, frame);
            before.order = after.order = other.tuning.order;
            while (before.gliding)           /* its back half, where settings move, is not used */
                frost_effects_glide(&before);
        }
        frost_native_enable(FROST_NATIVE_BOTH);
        for (unsigned block = 0; block < BLOCKS; ++block) {
            int32_t in[A2R_BLOCK], out[A2R_BLOCK], expected[A2R_BLOCK], plain[A2R_BLOCK];
            if (block == QUIET - 50)
                frost_native_enable(FROST_NATIVE_BOTH | masks[c]);
            for (unsigned j = 0; j < A2R_BLOCK; ++j)
                in[j] = block < QUIET ? 0 : case_input((block - QUIET) * A2R_BLOCK + j, 0);
            chain_block(in, out, 0);
            /* A choice is in the reply to its block, which the DSP reads three blocks later: after that block's input. */
            a2r_process(&whole, frost_effects_front(&before, in, block >= QUIET - 46 ? masks[c] : 0),
                        model + block * A2R_BLOCK);
            for (unsigned j = 0; j < A2R_BLOCK; ++j) {
                unsigned at = block * A2R_BLOCK + j;
                double sum = 0;
                for (unsigned k = 0; k < FROST_NATIVE_CAB_TAPS && k + FROST_NATIVE_DELAY * A2R_BLOCK <= at; ++k)
                    sum += (double)frost_native_cab[k] * model[at - FROST_NATIVE_DELAY * A2R_BLOCK - k];
                expected[j] = plain[j] = (int32_t)sum;
            }
            frost_effects_back(&after, expected, block >= QUIET - 47 ? masks[c] : 0);
            for (unsigned j = 0; block >= QUIET && j < A2R_BLOCK; ++j) {
                error += ((double)out[j] - expected[j]) * ((double)out[j] - expected[j]);
                change += ((double)plain[j] - expected[j]) * ((double)plain[j] - expected[j]);
                energy += (double)expected[j] * expected[j];
            }
        }
        double relative = 10 * log10(error / energy);
        printf("%-22s %.1f dBc vs host reference\n", names[c], relative);
        assert(relative < -65);
        if (frost_order_front(after.order) == FROST_FX)
            assert(change == 0);             /* nothing left behind the cab */
        else
            assert(!(masks[c] & (FROST_NATIVE_EQ | FROST_NATIVE_CHORUS)) || change > 0.01 * energy);
    }
    other.tuning.order = FROST_ORDER_START;  /* the delay rings behind the cab again */
    frost_native_tune(&other.tuning);
    frost_native_enable(FROST_NATIVE_BOTH);
}

static int32_t input_sample(unsigned i)
{
    double t = (double)i / FROST_NATIVE_RATE;
    double pluck = exp(-5.0 * fmod(t, 0.19));
    return (int32_t)(2147483648.0 * 0.12 * pluck *
                     (0.60 * sin(518.36 * t) + 0.25 * sin(922.47 * t) + 0.15 * sin(1232.75 * t)));
}

int main(int argc, char **argv)
{
    const unsigned modes[MODES] = {
        FROST_NATIVE_BOTH, FROST_NATIVE_MODEL, 0, FROST_NATIVE_CAB, FROST_NATIVE_BOTH,
    };
    const char *names[MODES] = {"NAM + cab", "NAM only", "both bypassed", "cab only", "NAM + cab restored"};
    int32_t *input = chain_input, (*replies)[FROST_NATIVE_LINK] = chain_replies, rejected[FROST_NATIVE_LINK];
    double error[MODES] = {0}, energy[MODES] = {0};
    unsigned first_audible_block = 0;
    assert(!a2r_capture_parse(&capture, frost_native_model, sizeof(frost_native_model)));
    assert(!a2r_bind(&whole, &capture.m, model_history, sizeof(model_history)));
    assert(frost_native_start(0, 0) && controller);
    frost_test_dsp_start();

    for (unsigned i = 0; i < TOTAL; i += A2R_BLOCK) {
        unsigned block = i / A2R_BLOCK;
        unsigned mode = i / MODE_SAMPLES;
        int32_t output[A2R_BLOCK], stale[FROST_NATIVE_LINK];
        int32_t *returning = replies[block & 1u];
        if (i % MODE_SAMPLES == 0)
            frost_native_enable(modes[mode]);

        for (unsigned j = 0; j < A2R_BLOCK; ++j)
            dry[i + j] = input_sample(i + j);
        a2r_process(&whole, dry + i, expected_model + i);

        /* Controller returns the response from two exchanges ago, then refills that bank. */
        if (block == 12) {
            memcpy(stale, returning, sizeof(stale));
            --stale[LW_RTAG];
        }
        frost_test_dsp_block(dry + i, output, input, block == 12 ? stale : returning);
        if (block == 13) {
            for (unsigned j = 0; j < A2R_BLOCK; ++j)
                assert(output[j] == 0);
        }
        for (unsigned j = 0; j < A2R_BLOCK; ++j) {
            if (output[j] && !first_audible_block)
                first_audible_block = block + 1;
        }

        if (block == 1) {
            input[LW_DSPCRC] ^= 1;
            controller(input, rejected);     /* a DSP with another capture is sent this one, not sound */
            assert((uint32_t)rejected[0] == FROST_NATIVE_LOAD && rejected[1] == 0 && rejected[2] == 192 &&
                   !frost_native_blocks());
            input[LW_DSPCRC] ^= 1;
            int32_t shifts = input[LW_SHIFTS];
            input[LW_SHIFTS] = (shifts & ~15) | 13;
            controller(input, rejected);
            assert(!rejected[0] && !frost_native_blocks());
            input[LW_SHIFTS] = shifts;
        }
        run_controller(input, returning, output);
        if (block) {
            assert((uint32_t)returning[LW_RTAG] == block && frost_native_blocks() == block);
            controller(input, rejected);
            assert(!rejected[0] && frost_native_blocks() == block);
            if (block > 1) {
                --input[LW_TAG];
                controller(input, rejected);
                assert(!rejected[0] && frost_native_blocks() == block);
            }
        } else {
            assert(!returning[0] && !frost_native_blocks());
        }

        /* Allow both fades and the cabinet history to settle after each edit. */
        if (i % MODE_SAMPLES >= 2048) {
            const int32_t *signal = modes[mode] & FROST_NATIVE_MODEL ? expected_model : dry;
            for (unsigned j = 0; j < A2R_BLOCK; ++j) {
                unsigned sample = i + j - 4 * A2R_BLOCK;
                double expected = modes[mode] & FROST_NATIVE_CAB ? convolution(sample, signal) : signal[sample];
                if (expected > INT32_MAX)
                    expected = INT32_MAX;
                if (expected < INT32_MIN)
                    expected = INT32_MIN;
                double delta = output[j] - expected;
                error[mode] += delta * delta;
                energy[mode] += expected * expected;
            }
        }
    }

    assert(first_audible_block == 5);
    for (unsigned mode = 0; mode < MODES; ++mode) {
        double relative = 10.0 * log10(error[mode] / energy[mode]);
        printf("%-20s %.2f dBc vs host reference\n", names[mode], relative);
        assert(energy[mode] > 0.0 && relative <= -65.0);
    }
    printf("%u blocks at 48 kHz; four-block simulated early link, invalid frames and packing refused\n",
           frost_native_blocks());
    chain_blocks = TOTAL / A2R_BLOCK;
    check_post_effects(argc > 1 ? argv[1] : 0);
    check_whole_chain();
    check_files();
    assert(records > 1000 && loudest > 1000);
    printf("USB recording          %u blocks, each the DSP's sound; the playback words are left alone\n", records);
    return 0;
}

#endif
