/* Exercises the Frost DSP and controller callbacks with OpenGP5's frame timing. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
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

static int32_t link_in[FROST_NATIVE_WORDS], link_out[FROST_NATIVE_WORDS];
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

enum { MODE_SAMPLES = 8192, MODES = 5, TOTAL = MODE_SAMPLES * MODES };
/* Four post-effect cases: sound for one second, then two seconds of silence. */
enum { CASES = 4, SOUND = 48000 / 64 * 64, CASE_SAMPLES = 3 * SOUND, SETTLE = SOUND };
static a2r_capture_t capture;
static a2r_state_t whole;
static int32_t model_history[45000], expected_model[TOTAL], dry[TOTAL];
static void (*controller)(const int32_t *, int32_t *);

int frost_native_start(void);
void frost_native_enable(unsigned mask);
uint32_t frost_native_blocks(void);
void frost_test_dsp_start(void);
void frost_test_dsp_block(const int32_t *in, int32_t *left, int32_t *to_controller, const int32_t *from_controller);

void gp5_link_start(void (*callback)(const int32_t *, int32_t *))
{
    controller = callback;
}

/* Four blocks from input to output, checked sample by sample in the first part. */
static unsigned chain_blocks;
static int32_t chain_input[FROST_NATIVE_WORDS], chain_replies[2][FROST_NATIVE_WORDS];

static void chain_block(const int32_t *in, int32_t *out, int damaged)
{
    int32_t *returning = chain_replies[chain_blocks & 1u], refused[FROST_NATIVE_WORDS];
    if (damaged) {
        memcpy(refused, returning, sizeof(refused));
        --refused[LW_RTAG];
        refused[LW_FLAGS] ^= FROST_NATIVE_ALL;
    }
    frost_test_dsp_block(in, out, chain_input, damaged ? refused : returning);
    controller(chain_input, returning);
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

static double convolution(unsigned i, const int32_t *signal)
{
    double sample = 0.0;
    for (unsigned j = 0; j < FROST_NATIVE_CAB_TAPS && j <= i; ++j)
        sample += (double)frost_native_cab[j] * signal[i - j];
    return sample;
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
    int32_t *input = chain_input, (*replies)[FROST_NATIVE_WORDS] = chain_replies, rejected[FROST_NATIVE_WORDS];
    double error[MODES] = {0}, energy[MODES] = {0};
    unsigned first_audible_block = 0;
    assert(!a2r_capture_parse(&capture, frost_native_model, sizeof(frost_native_model)));
    assert(!a2r_bind(&whole, &capture.m, model_history, sizeof(model_history)));
    assert(frost_native_start() && controller);
    frost_test_dsp_start();

    for (unsigned i = 0; i < TOTAL; i += A2R_BLOCK) {
        unsigned block = i / A2R_BLOCK;
        unsigned mode = i / MODE_SAMPLES;
        int32_t output[A2R_BLOCK], stale[FROST_NATIVE_WORDS];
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
            controller(input, rejected);
            assert(!rejected[0] && !frost_native_blocks());
            input[LW_DSPCRC] ^= 1;
            int32_t shifts = input[LW_SHIFTS];
            input[LW_SHIFTS] = (shifts & ~15) | 13;
            controller(input, rejected);
            assert(!rejected[0] && !frost_native_blocks());
            input[LW_SHIFTS] = shifts;
        }
        controller(input, returning);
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
    return 0;
}

#endif
