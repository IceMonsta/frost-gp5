/* Compares the 48 kHz native profile's delay and reverb with the stock 44.1 kHz DIGI and REVERB STD kernels. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "effects/common/frost_dsp.c"
#include "effects/reverb/reverb.c"
#include "effects/reverb/reverb16.c"
#include "effects/delays/delays.c"

#define GP5_CYCLE_COUNT() 0u
#include "firmware/native_nam/dsp/effects.h"

const unsigned *frost_ring_owner;

enum { STOCK_RATE = 44100, NATIVE_RATE = 48000, SECONDS = 3, LENGTH = SECONDS * NATIVE_RATE };

static float input[LENGTH], stock[LENGTH], native[LENGTH];
static FrostDelay stock_ring;
static FrostReverb16 stock_tank;
static frost_effects_t fx;
#define post fx.post

/* 60 ms of 80 partials spread over 200 Hz to 6 kHz: the same broadband sound at either rate. */
static void burst(unsigned rate)
{
    memset(input, 0, sizeof(input));
    for (unsigned i = 0; i < rate * 6 / 100; ++i) {
        double t = (double)i / rate, sum = 0;
        for (unsigned n = 0; n < 80; ++n)
            sum += sin(2 * M_PI * 200 * pow(30.0, n / 79.0) * t + 2.4 * n * n);
        input[i] = (float)(0.05 * sin(M_PI * t / 0.06) * sum);
    }
}

static void run_stock(unsigned reverb, float mix)
{
    static float parameters[16][4];
    const float digi[6] = {50.0f, 30.0f, 320.0f, 0.0f, 0.0f, 0.0f};
    FrostDD3 delay;
    memset(&delay, 0, sizeof(delay));
    memset(&stock_ring, 0, sizeof(stock_ring));
    memset(&stock_tank, 0, sizeof(stock_tank));
    delay.ring = &stock_ring;
    frost_dd3_reset(&delay);
    frost_reverb16_reset(&stock_tank);
    for (unsigned i = 0; i < 16; ++i) {
        parameters[i][0] = 0.9f;
        parameters[i][1] = 0.5f;
        parameters[i][2] = mix;
        parameters[i][3] = 0.0f;
    }
    for (unsigned i = 0; i + 64 <= LENGTH; i += 64) {
        if (!reverb)
            frost_dd3_block(&delay, input + i, stock + i, 64, digi, 0);
        else
            for (unsigned j = 0; j < 64; j += 16)
                frost_reverb16_block(&stock_tank, input + i + j, stock + i + j, 16, (const float (*)[4])parameters);
    }
}

static void run_native(unsigned reverb, const frost_post_delay_voice_t *delay, const frost_post_reverb_voice_t *tank)
{
    memset(&post, 0, sizeof(post));
    memcpy(native, input, sizeof(native));
    for (unsigned i = 0; i + 64 <= LENGTH; i += 64) {
        if (!reverb)
            frost_post_delay_run(delay, &post.delay, native + i, post.feed, post.taps[0], 1.0f, 0.0f);
        else
            frost_post_reverb_run(tank, post.reverb.ring, &post.reverb, native + i, post.feed, post.taps, 1.0f, 0.0f);
    }
}

static double difference_db(void)
{
    double error = 0, energy = 0;
    for (unsigned i = 0; i < LENGTH; ++i) {
        double wet = (double)stock[i] - input[i], delta = (double)native[i] - stock[i];
        error += delta * delta;
        energy += wet * wet;
    }
    return 10 * log10(error / energy + 1e-30);
}

static double window_db(const float *signal, unsigned rate, double from, double to)
{
    double sum = 0;
    unsigned a = (unsigned)(from * rate), b = (unsigned)(to * rate);
    for (unsigned i = a; i < b; ++i)
        sum += (double)signal[i] * signal[i];
    return 10 * log10(sum / (b - a) + 1e-30);
}

static double arrival_ms(const float *signal, unsigned rate, float threshold)
{
    for (unsigned i = 0; i < LENGTH; ++i)
        if (fabsf(signal[i] - input[i]) > threshold)
            return 1000.0 * i / rate;
    return -1;
}

int main(void)
{
    frost_post_delay_voice_t digi = {7056, FROST_DR_POLE(frost_onepole(7000.0f)), 0.97f * 30.0f * 0.01f, 0.6f};
    frost_post_reverb_voice_t std = {{503, 577, 647, 683}, {73, 107}, 0, 0, 0, {0}, 0.0001088035f, 6.0f, 5.0f, 1.0f};
    frost_post_reverb_voice_t wet = frost_post_reverb_voice;
    float full[8] = {-1.0f}, half[8] = {-1.0f};
    double stock_drop, native_drop, difference;

    /* With the stock tables the restructured kernels are the stock kernels. */
    std.send = frost_reverb_half_coeff(180.0f);
    std.bass = frost_reverb_bass_half_coeff();
    std.damp = 1.0f - (1.0f - 0.525f) * (1.0f - 0.525f);
    frost_reverb_comb_gains(full, 0.9f);
    frost_reverb_half_gains(half, 0.9f, full + 1);
    memcpy(std.gain, half + 1, sizeof(std.gain));
    burst(STOCK_RATE);
    run_stock(0, 0);
    run_native(0, &digi, 0);
    difference = difference_db();
    printf("delay kernel, stock tables     %.1f dB from DIGI\n", difference);
    assert(difference < -60.0);              /* both keep their repeats in 16 bits, rounded differently */
    run_stock(1, 1.0f);
    run_native(1, 0, &std);
    difference = difference_db();
    printf("reverb kernel, stock tables    %.1f dB from REVERB STD\n", difference);
    assert(difference < -70.0);

    /* The 48 kHz tables follow from the stock ones. */
    const double ratio = 22050.0 / 24000.0;
    const unsigned lengths[4] = {547, 631, 701, 743};
    assert(fabs(frost_post_delay_voice.tone - (1 - pow(1 - digi.tone, ratio))) < 1e-6);
    assert(fabs(wet.send - (1 - pow(1 - std.send, ratio))) < 1e-6);
    assert(fabs(wet.damp - (1 - pow(1 - std.damp, ratio))) < 1e-6);
    assert(fabs(wet.bass - (1 - pow(1 - std.bass, ratio))) < 1e-4);
    for (unsigned i = 0; i < 4; ++i) {
        assert(wet.line[i] == lengths[i] && fabs(lengths[i] / 24000.0 - std.line[i] / 22050.0) < 0.2e-3);
        assert(fabs(wet.gain[i] - pow(0.9, lengths[i] * 44100.0 / (24000.0 * 1218.5))) < 1e-6);
    }

    /* Same sound in seconds: echo spacing, first reflection, level and decay. */
    wet.mix = 1.0f;
    burst(STOCK_RATE);
    run_stock(0, 0);
    double stock_echo = arrival_ms(stock, STOCK_RATE, 1e-3f);
    double stock_level = window_db(stock, STOCK_RATE, 0.32, 0.39);
    run_stock(1, 1.0f);
    double tail = window_db(stock, STOCK_RATE, 0.1, 0.3);
    stock_drop = (window_db(stock, STOCK_RATE, 0.2, 0.4) - window_db(stock, STOCK_RATE, 0.7, 0.9)) / 0.5;
    burst(NATIVE_RATE);
    run_native(0, &frost_post_delay_voice, 0);
    double native_echo = arrival_ms(native, NATIVE_RATE, 1e-3f);
    double native_level = window_db(native, NATIVE_RATE, 0.32, 0.39);
    printf("first echo                     %.2f ms, DIGI %.2f ms; level %+.2f dB\n", native_echo, stock_echo,
           native_level - stock_level);
    assert(fabs(native_echo - stock_echo) < 0.1 && fabs(native_level - stock_level) < 0.3);
    run_native(1, 0, &wet);
    native_drop = (window_db(native, NATIVE_RATE, 0.2, 0.4) - window_db(native, NATIVE_RATE, 0.7, 0.9)) / 0.5;
    tail = window_db(native, NATIVE_RATE, 0.1, 0.3) - tail;
    printf("reverb decay                   %.1f dB/s, REVERB STD %.1f dB/s; tail level %+.2f dB\n", native_drop,
           stock_drop, tail);
    assert(fabs(native_drop / stock_drop - 1) < 0.1 && fabs(tail) < 2.0);

    /* Full-scale input at the worst alignment stays finite and inside the storage range, then decays to zero output samples. */
    memset(&post, 0, sizeof(post));
    uint32_t random = 1;
    float peak = 0, last = 1;
    for (unsigned block = 0; block < 30000; ++block) {
        for (unsigned i = 0; i < 64; ++i) {
            random = random * 1664525u + 1013904223u;
            post.audio[i] = block >= 3000 ? 0.0f : block < 1500 ? ((block * 64 + i) / 73 & 1 ? 1.0f : -1.0f)
                                                               : (random >> 31 ? 1.0f : -1.0f);
        }
        frost_post_delay_block(&post, &frost_post_delay_voice, 1.0f, 0.0f);
        frost_post_reverb_block(&post, &frost_post_reverb_voice, 1.0f, 0.0f);
        last = 0;
        for (unsigned i = 0; i < 64; ++i) {
            assert(isfinite(post.audio[i]));
            peak = fmaxf(peak, fabsf(post.audio[i]));
            last = fmaxf(last, fabsf(post.audio[i]));
        }
    }
    printf("full-scale input               peak %.2f before the output limit; residue after 36 s of silence %.1e (output step 4.7e-10)\n",
           peak, last);
    assert(peak < 4.0f && last < 4.6e-10f);

    /* The gate: fade in, fade out, untouched when stopped, and empty when switched on again. */
    int32_t samples[64];
    memset(&fx, 0, sizeof(fx));
    frost_effects_start(&fx);
    unsigned audible = 0;
    for (unsigned block = 0; block < 1200; ++block) {
        unsigned on = block < 400 || block >= 600;
        for (unsigned i = 0; i < 64; ++i)
            samples[i] = block < 500 ? (int32_t)(5e8 * sin(0.05 * (block * 64 + i))) : 0;
        int32_t before[64];
        memcpy(before, samples, sizeof(before));
        frost_effects_back(&fx, samples, on ? FROST_NATIVE_ECHO | FROST_NATIVE_REVERB : 0);
        if (block >= 404 && block < 600)
            assert(!memcmp(before, samples, sizeof(before)));
        if (block >= 600)
            for (unsigned i = 0; i < 64; ++i)
                audible += samples[i] != 0;
    }
    assert(!audible);
    printf("bypass                         dry bits unchanged when stopped; no old tail when switched on\n");
    return 0;
}
