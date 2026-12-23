/* Host verification for the pinned NAM-Loader kernels used by the Frost baseline. */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "cab/cabq.h"
#include "kernel/a2r_blob.h"
#include "pack24.h"
#include "split.h"

enum { SAMPLE_RATE = 48000, SAMPLES = SAMPLE_RATE, CAB_TAPS = 512, LINK_WORDS = 264 };
_Static_assert(A2R_BLOCK == 64, "unexpected upstream block size");
_Static_assert(LW_YD + A2R_BLOCK * 3 / 4 <= LINK_WORDS, "packed output exceeds frame");

static a2r_capture_t capture;
static a2r_state_t whole, first, last;
static cabq_t cab;
static int32_t nam_output[SAMPLES], cab_output[SAMPLES];
static const double q31 = 2147483648.0;

static size_t load_file(const char *path, void *data, size_t capacity)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        perror(path);
        exit(1);
    }
    size_t count = fread(data, 1, capacity, file);
    int extra = fgetc(file);
    if (ferror(file) || extra != EOF) {
        fprintf(stderr, "Cannot read fixture within expected size: %s\n", path);
        fclose(file);
        exit(1);
    }
    fclose(file);
    return count;
}

static void bind_range(a2r_state_t *state, int l0, int l1)
{
    int bytes = a2r_mem_bytes_range(&capture.m, l0, l1);
    if (bytes <= 0) {
        fprintf(stderr, "Invalid model range %d–%d\n", l0, l1);
        exit(1);
    }
    void *memory = calloc(1, (size_t)bytes);
    if (!memory || a2r_bind_range(state, &capture.m, l0, l1, memory, bytes)) {
        fprintf(stderr, "Cannot bind layers %d–%d\n", l0, l1);
        exit(1);
    }
}

static int32_t sum_shares(int32_t main_share, int32_t dsp_share)
{
    int64_t sum = (int64_t)main_share + dsp_share;
    if (sum > INT32_MAX)
        return INT32_MAX;
    if (sum < INT32_MIN)
        return INT32_MIN;
    return (int32_t)sum;
}

static unsigned exchange(int32_t *words, int32_t *samples, int count, int groups)
{
    unsigned shifts[A2R_C];
    unsigned header = 0;
    for (int group = 0; group < groups; ++group) {
        shifts[group] = p24_shift(samples, count, group, groups);
        header |= shifts[group] << (4 * group);
    }
    p24_pack(samples, count, shifts, groups, words);
    return header;
}

static void split_model(const int32_t *input, int32_t *output)
{
    int32_t wire[LINK_WORDS] = {0};
    int32_t u[A2R_BLOCK], residual[A2R_BLOCK * A2R_C], dsp_share[A2R_BLOCK];
    for (int i = 0; i < A2R_BLOCK; ++i)
        u[i] = input[i];
    a2r_run(&first, input, NULL, residual, dsp_share, 0);
    unsigned su = exchange(wire + LW_U, u, A2R_BLOCK, 1);
    unsigned sx = exchange(wire + LW_X, residual, A2R_BLOCK * A2R_C, A2R_C);
    unsigned sy = exchange(wire + LW_YD, dsp_share, A2R_BLOCK, 1);
    wire[LW_SHIFTS] = (int32_t)(su | sx << 4 | sy << 16);
    unsigned header = (uint32_t)wire[LW_SHIFTS];
    su = header & 15;
    unsigned channel_shifts[A2R_C] = {(header >> 4) & 15, (header >> 8) & 15, (header >> 12) & 15};
    sy = (header >> 16) & 15;
    p24_unpack(wire + LW_U, A2R_BLOCK, &su, 1, u);
    p24_unpack(wire + LW_X, A2R_BLOCK * A2R_C, channel_shifts, A2R_C, residual);
    p24_unpack(wire + LW_YD, A2R_BLOCK, &sy, 1, dsp_share);
    a2r_run(&last, u, residual, NULL, output, 1);
    for (int i = 0; i < A2R_BLOCK; ++i)
        output[i] = sum_shares(output[i], dsp_share[i]);
}

static int32_t stimulus(int i)
{
    double t = (double)i / SAMPLE_RATE;
    if (i >= SAMPLE_RATE * 3 / 4)
        return 0;
    double envelope = exp(-5.0 * fmod(t, 0.25));
    double level = t < 0.5 ? 0.08 : 0.16;
    return (int32_t)(q31 * level * envelope *
        (0.50 * sin(518.362787842 * t) + 0.30 * sin(690.66985218 * t) +
         0.20 * sin(1036.725575685 * t)));
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s capture.a2r cabinet.cab\n", argv[0]);
        return 2;
    }
    uint32_t model[(NAM_SLOT_BYTES + 3) / 4];
    size_t model_size = load_file(argv[1], model, sizeof(model));
    if (a2r_capture_parse(&capture, model, (unsigned)model_size) || capture.m.nl != 23) {
        fprintf(stderr, "Expected a valid 23-layer A2-Lite fixture\n");
        return 1;
    }
    struct {
        uint32_t magic, taps, rate, reserved;
        float h[CAB_TAPS];
    } ir;
    if (load_file(argv[2], &ir, sizeof(ir)) != sizeof(ir) || ir.magic != 0x31424143u ||
        ir.taps != CAB_TAPS || ir.rate != SAMPLE_RATE) {
        fprintf(stderr, "Expected a 512-tap 48 kHz CAB1 fixture\n");
        return 1;
    }
    bind_range(&whole, 0, capture.m.nl);
    bind_range(&first, 0, A2_SPLIT);
    bind_range(&last, A2_SPLIT, capture.m.nl);
    cabq_tables();
    cab.variant = 1;
    cabq_set(&cab, ir.h, CAB_TAPS);

    double model_energy = 0.0, model_error = 0.0;
    for (int offset = 0; offset < SAMPLES; offset += A2R_BLOCK) {
        int32_t input[A2R_BLOCK], reference[A2R_BLOCK];
        for (int i = 0; i < A2R_BLOCK; ++i)
            input[i] = stimulus(offset + i);
        a2r_process(&whole, input, reference);
        split_model(input, nam_output + offset);
        cabq_run(&cab, nam_output + offset, cab_output + offset);
        for (int i = 0; i < A2R_BLOCK; ++i) {
            double expected = reference[i] / q31;
            double error = expected - nam_output[offset + i] / q31;
            model_energy += expected * expected;
            model_error += error * error;
        }
    }

    double cab_energy = 0.0, cab_error = 0.0, cab_change = 0.0;
    unsigned clipped = 0;
    for (int i = 0; i < SAMPLES; ++i) {
        double expected = 0.0;
        for (int tap = 0; tap < CAB_TAPS && tap <= i; ++tap)
            expected += ir.h[tap] * (nam_output[i - tap] / q31);
        double actual = cab_output[i] / q31;
        double error = expected - actual;
        double change = actual - nam_output[i] / q31;
        cab_energy += expected * expected;
        cab_error += error * error;
        cab_change += change * change;
        clipped += cab_output[i] == INT32_MAX || cab_output[i] == INT32_MIN;
    }

    double model_dbc = 10.0 * log10(model_error / model_energy);
    double cab_dbc = 10.0 * log10(cab_error / cab_energy);
    printf("%u samples at %u Hz, %d + %d layers, %u cabinet taps\n",
           SAMPLES, SAMPLE_RATE, A2_SPLIT, capture.m.nl - A2_SPLIT, ir.taps);
    printf("Packed split vs whole model: %.2f dBc\n", model_dbc);
    printf("Partitioned cab vs direct convolution: %.2f dBc\n", cab_dbc);
    printf("Cab change vs NAM alone: %.2f dBc, clipped samples: %u\n",
           10.0 * log10(cab_change / model_energy), clipped);
    return !(model_energy > 0.0 && cab_energy > 0.0 && cab_change > model_energy * 1e-4 &&
             model_dbc <= -65.0 && cab_dbc <= -65.0 && clipped == 0);
}
