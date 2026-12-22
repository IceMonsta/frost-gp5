/* Compares the 48 kHz native profile's gate, wah, compressor, drive, EQ and chorus with the stock 44.1 kHz kernels. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "effects/common/frost_dsp.c"
#include "effects/noise_gate/noise_gate.c"
#include "effects/eq/eq.c"
#include "effects/modulation/modulation.c"
#include "effects/drives/drives.c"
#define time_coef dynamics_time_coef
#include "effects/dynamics/dynamics.c"
#undef time_coef
#include "effects/autowah/autowah.c"

#define GP5_CYCLE_COUNT() 0u
#include "firmware/native_nam/dsp/effects.h"

enum { STOCK_RATE = 44100, NATIVE_RATE = 48000, LENGTH = 2 * NATIVE_RATE / 64 * 64 };
enum { GATE, DRIVE, EQ, CHORUS, WAH, COMP, EFFECTS };

/* Any order: the effects one by one, each in a chain of its own, give the same sound. */
static uint32_t random_order(uint32_t *random)
{
    unsigned list[FROST_FX];
    uint32_t order = 0;
    for (unsigned i = 0; i < FROST_FX; ++i) {
        *random = *random * 1664525u + 1013904223u;
        unsigned from = (*random >> 16) % (i + 1);
        list[i] = list[from];
        list[from] = i;
    }
    for (unsigned i = 0; i < FROST_FX; ++i)
        order |= list[i] << 3 * i;
    return order | (*random >> 8) % (FROST_FX + 1) << 24;
}

static void hum(int32_t *samples, unsigned block, double level)
{
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
        samples[i] = (int32_t)(level * sin(2 * M_PI * 220 * (block * 64 + i) / 48000.0));
}

static void through(frost_effects_t *chain, int32_t *samples, uint32_t mask)
{
    memmove(samples, frost_effects_front(chain, samples, mask), FROST_POST_FRAMES * 4);
    frost_effects_back(chain, samples, mask);
}

static void check_orders(void)
{
    static frost_effects_t chain, one[FROST_FX], fresh;
    int32_t samples[FROST_POST_FRAMES], expected[FROST_POST_FRAMES];
    uint32_t random = 7;
    double worst = -200;
    for (unsigned round = 0; round < 40; ++round) {
        uint32_t order = random_order(&random);
        double error = 0, energy = 0;
        assert(frost_order_valid(order));
        memset(&chain, 0, sizeof(chain));
        memset(one, 0, sizeof(one));
        frost_effects_start(&chain);
        chain.order = chain.wanted.order = order;
        for (unsigned i = 0; i < FROST_FX; ++i)
            frost_effects_start(&one[i]);
        for (unsigned block = 0; block < 700; ++block) {
            hum(samples, block, block < 400 ? 1.5e8 : 0);
            memcpy(expected, samples, sizeof(expected));
            const int32_t *front = frost_effects_front(&chain, samples, FROST_NATIVE_ALL);
            for (unsigned place = 0; place < FROST_FX; ++place) {
                unsigned which = frost_order_at(order, place);
                if (place == frost_order_front(order))   /* what the NAM hears */
                    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
                        assert(abs(front[i] - expected[i]) < 100000);
                through(&one[which], expected, one[which].part[which].bit);
            }
            memmove(samples, front, sizeof(samples));
            frost_effects_back(&chain, samples, FROST_NATIVE_ALL);
            for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
                double delta = (double)samples[i] - expected[i];
                error += delta * delta;
                energy += (double)expected[i] * expected[i];
            }
        }
        double relative = 10 * log10(error / energy + 1e-30);
        worst = fmax(worst, relative);
    }
    printf("orders                       40 random ones, at most %.1f dBc from the effects run one by one\n", worst);
    assert(worst < -85);                     /* rounding between the parts, through the delay's 16-bit memory */

    /* A new order while a tone plays: down to silence, then exactly what a fresh start in that order gives. */
    float steady = 0, jump = 0, last = 0;
    memset(&chain, 0, sizeof(chain));
    frost_effects_start(&chain);
    for (unsigned change = 0; change < 60; ++change) {
        uint32_t order = change % 3 == 2 ? chain.order : random_order(&random);
        unsigned silent = 0, moved = order != chain.order;
        chain.wanted.order = order;
        memset(&fresh, 0, sizeof(fresh));
        frost_effects_start(&fresh);
        fresh.order = fresh.wanted.order = order;
        fresh.route = FROST_ROUTE_SWITCH + 1;        /* fades in like the other */
        for (unsigned block = 0; block < 300; ++block) {
            if (change % 5 == 4 && block == 3)       /* asked for another during the fade */
                chain.wanted.order = order = fresh.order = fresh.wanted.order = random_order(&random);
            hum(samples, block, 1.5e8);
            memcpy(expected, samples, sizeof(expected));
            through(&chain, samples, FROST_NATIVE_ALL);
            unsigned quiet = 1;
            for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
                float sample = (float)samples[i] / 2147483648.0f, step = fabsf(sample - last);
                last = sample;
                quiet &= !samples[i];
                if (block > 60)
                    steady = fmaxf(steady, step);
                else if (change)
                    jump = fmaxf(jump, step);
            }
            silent += quiet;
            if (moved && block > FROST_ROUTE_SWITCH) {
                through(&fresh, expected, FROST_NATIVE_ALL);
                assert(!memcmp(samples, expected, sizeof(samples)));
            }
        }
        assert(chain.order == order && !chain.route);
        assert(moved ? silent >= 23 && silent <= 25 : change % 5 == 4 || !silent);
    }
    /* Another order while the new one is still silent: it follows. */
    chain.wanted.order = 0x08FAC688u;
    for (unsigned block = 0; block < 100; ++block) {
        if (block == 20)
            chain.wanted.order = 0x00FAC688u;
        hum(samples, block, 1.5e8);
        through(&chain, samples, FROST_NATIVE_ALL);
    }
    assert(chain.order == 0x00FAC688u && !chain.route);
    printf("changing the order           %d blocks, largest step %.2f times the steady sound's\n", FROST_ROUTE_END,
           jump / steady);
    assert(jump < 1.3f * steady);
}

static float input[LENGTH], stock[LENGTH], native[LENGTH];
static frost_effects_t fx;

/* The defaults in Frost's own units (engine/metadata.h, engine/library.h). */
static const float scream[5] = {50.0f, 50.0f, 50.0f, 0.0f, 0.0f}, chorus[4] = {0.8f, 0.5f, 0.3f, 0.0f},
                   wah[9] = {50, 25, 250, 0, 0, 3, 1, 100, 0}, squash[3] = {50, 50, 0};
static float eq[3] = {0.79432823f, 1.41253754f, 1.25892541f};

static double retuned(double coefficient)
{
    return 1 - pow(1 - coefficient, (double)STOCK_RATE / NATIVE_RATE);
}

static void run_stock(unsigned effect)
{
    static FrostModulation ring;
    FrostDrive drive;
    float envelope = 0, gain = 0, low = 0, high = 0;
    uint32_t open = 0;
    frost_drive_reset(&drive);
    memset(&ring, 0, sizeof(ring));
    if (effect == DRIVE)
        frost_ts_block(&drive, input, stock, LENGTH, scream, 0);
    else if (effect == WAH) {
        FrostAutowah state;
        frost_autowah_reset(&state);
        frost_autowah_block(&state, input, stock, LENGTH, wah, 0);
    } else if (effect == COMP) {
        FrostDynaComp state;
        frost_dynacomp_reset(&state);
        for (unsigned i = 0; i < LENGTH; ++i)
            stock[i] = frost_dynacomp_sample(&state, input[i], squash);
    } else if (effect == CHORUS)
        frost_modulation_block(&ring, input, stock, LENGTH, chorus, 0);
    else
        for (unsigned i = 0; i < LENGTH; ++i)
            stock[i] = effect == GATE ? frost_gate_sample(input[i], 0.001f, &envelope, &gain, &open)
                                      : frost_eq_sample(input[i], eq, &low, &high);
}

typedef struct {
    frost_gate_voice_t gate;
    frost_drive_voice_t drive;
    frost_eq_voice_t eq;
    frost_chorus_voice_t chorus;
    frost_wah_voice_t wah;
    frost_comp_voice_t comp;
} voices_t;

static void run_native(unsigned effect, const voices_t *v)
{
    float echo[FROST_POST_FRAMES];
    memset(&fx, 0, sizeof(fx));
    memcpy(native, input, sizeof(native));
    for (unsigned i = 0; i < LENGTH; i += FROST_POST_FRAMES) {
        if (effect == GATE)
            frost_gate_run(&v->gate, &fx.gate, native + i);
        else if (effect == DRIVE)
            frost_drive_run(&v->drive, &fx.drive, native + i);
        else if (effect == WAH)
            frost_wah_run(&v->wah, &fx.wah, native + i);
        else if (effect == COMP)
            frost_comp_run(&v->comp, &fx.comp, native + i);
        else if (effect == EQ)
            frost_eq_run(&v->eq, &fx.eq, native + i);
        else
            frost_chorus_run(&v->chorus, &fx.chorus, native + i, echo, 1.0f, 0.0f);
    }
}

static double difference_db(unsigned length)
{
    double error = 0, energy = 0;
    for (unsigned i = 0; i < length; ++i) {
        double delta = (double)native[i] - stock[i];
        error += delta * delta;
        energy += (double)stock[i] * stock[i];
    }
    return 10 * log10(error / energy + 1e-30);
}

static void tone(unsigned rate, double hz, double level)
{
    for (unsigned i = 0; i < LENGTH; ++i)
        input[i] = (float)(level * sin(2 * M_PI * hz * i / rate));
}

/* Level of one frequency over the last second, from a Hann window. */
static double level_db(const float *signal, unsigned rate, double hz)
{
    double re = 0, im = 0, total = 0;
    for (unsigned i = 0; i < rate; ++i) {
        double w = 0.5 - 0.5 * cos(2 * M_PI * i / rate), x = signal[LENGTH - rate + i];
        re += w * x * cos(2 * M_PI * hz * i / rate);
        im += w * x * sin(2 * M_PI * hz * i / rate);
        total += w;
    }
    return 20 * log10(2 * sqrt(re * re + im * im) / total + 1e-12);
}

static void near(double got, double wanted)
{
    assert(fabs(got - wanted) < 1e-5 * fabs(wanted));
}

/* Milliseconds until the output has stayed on one side of a share of the input for good. */
static double settles_ms(const float *signal, unsigned rate, unsigned from, float share, int above)
{
    unsigned last = from;
    for (unsigned i = from; i < LENGTH; ++i)
        if ((fabsf(signal[i]) > share * fabsf(input[i])) != above && fabsf(input[i]) > 1e-9f)
            last = i;
    return 1000.0 * (last - from) / rate;
}

static void phrase(unsigned rate)
{
    for (unsigned i = 0; i < LENGTH; ++i) {
        double t = (double)i / rate, pluck = exp(-4 * fmod(t, 0.4)) * (1 - exp(-400 * fmod(t, 0.4)));
        input[i] = (float)(0.4 * pluck * (0.6 * sin(691 * t) + 0.3 * sin(1382 * t) + 0.1 * sin(6912 * t)));
    }
}

int main(void)
{
    const voices_t retune = {frost_gate_voice, frost_drive_voice, frost_eq_voice, frost_chorus_voice,
                             frost_wah_voice, frost_comp_voice};
    FrostTsCoef c;
    ts_coef(&c, scream);
    const voices_t same = {
        {0.001f, 0.022421f, 0.0004534f, 0.011274f, 0.0011331f},
        {c.g, c.a720, c.afc, c.a723, c.a9k, c.a20, c.k, 0.8f * c.lv},
        {0.034994f, 0.29966f, eq[0], eq[1], eq[2]},
        {15 * 44.1f, 5 * 44.1f, 0.8f * 64 / 44100, 0.3f},
        {1 / (1 + 88.2f), 1 / (1 + 11025.0f), 630, 7.5f},
        {4.75f, 1 / (1 + 88.2f), 1 / (1 + 22050.0f), frost_onepole(8000), 0.8f},
    };
    static const char *const names[] = {"gate", "drive", "EQ", "chorus", "wah", "comp"};
    static const double limits[] = {-110, -100, -110, -65, -70, -100};

    /* With the stock tables the block loops are the stock kernels. The chorus is compared over its first 0.2 s: the
     * stock LFO adds up tiny steps in single precision, so the two drift apart slowly. */
    phrase(STOCK_RATE);
    for (unsigned effect = GATE; effect < EFFECTS; ++effect) {
        run_stock(effect);
        run_native(effect, &same);
        if (effect == WAH)
            continue;                        /* its sweep is in hertz: compared below */
        double difference = difference_db(effect == CHORUS ? STOCK_RATE / 5 : LENGTH);
        printf("%-6s stock tables          %.1f dB from the stock kernel\n", names[effect], difference);
        assert(difference < limits[effect]);
    }

    /* The 48 kHz tables follow from the stock ones. */
    const float *from = &same.gate.attack, *to = &retune.gate.attack;
    for (unsigned i = 0; i < 4; ++i)
        assert(fabs(to[i] - retuned(from[i])) < 1e-7);
    from = &same.drive.bass_cut;
    to = &retune.drive.bass_cut;
    for (unsigned i = 0; i < 5; ++i)
        assert(fabs(to[i] - retuned(from[i])) < 1e-6);
    assert(fabs(retune.eq.low_split - retuned(same.eq.low_split)) < 1e-7 &&
           fabs(retune.eq.high_split - retuned(same.eq.high_split)) < 1e-7);
    assert(fabsf(retune.drive.gain - same.drive.gain) < 1e-4f && fabsf(retune.drive.tone - same.drive.tone) < 1e-6f &&
           fabsf(retune.drive.level - same.drive.level) < 1e-6f);

    near(retune.wah.attack, retuned(same.wah.attack));
    near(retune.wah.release, retuned(same.wah.release));
    near(retune.comp.attack, retuned(same.comp.attack));
    near(retune.comp.release, retuned(same.comp.release));
    near(retune.comp.treble_cut, retuned(same.comp.treble_cut));

    /* Wah and compressor: steady tones of every level and pitch, then the shape in time after a pluck. */
    for (unsigned effect = WAH; effect <= COMP; ++effect) {
        double tones = 0, shape = 0;
        for (double level = 0.001; level < 1; level *= 5)
            for (double hz = 100; hz < 5000; hz *= 1.7) {
                double a, b;
                tone(STOCK_RATE, floor(hz), level);
                run_stock(effect);
                a = level_db(stock, STOCK_RATE, floor(hz));
                tone(NATIVE_RATE, floor(hz), level);
                run_native(effect, &retune);
                b = level_db(native, NATIVE_RATE, floor(hz));
                tones = fmax(tones, fabs(a - b));
            }
        double part[2][30];
        for (unsigned at_48 = 0; at_48 < 2; ++at_48) {
            unsigned rate = at_48 ? NATIVE_RATE : STOCK_RATE;
            phrase(rate);
            run_stock(effect);
            run_native(effect, &retune);
            for (unsigned n = 0; n < 30; ++n) {
                double sum = 0;
                for (unsigned i = n * rate / 20; i < (n + 1) * rate / 20; ++i)
                    sum += (at_48 ? native[i] : stock[i]) * (double)(at_48 ? native[i] : stock[i]);
                part[at_48][n] = 10 * log10(sum / rate * 20 + 1e-12);
            }
        }
        for (unsigned n = 0; n < 30; ++n)
            shape = fmax(shape, fabs(part[0][n] - part[1][n]));
        printf("%-6s 48 kHz                tones within %.2f dB, plucks within %.2f dB of stock\n", names[effect], tones, shape);
        assert(tones < 0.3 && shape < 0.3);
    }

    /* EQ: the same response in hertz. */
    double most = 0;
    for (double hz = 50; hz < 8000; hz *= 1.5) {
        double level[2];
        tone(STOCK_RATE, floor(hz), 0.1);
        run_stock(EQ);
        level[0] = level_db(stock, STOCK_RATE, floor(hz));
        tone(NATIVE_RATE, floor(hz), 0.1);
        run_native(EQ, &retune);
        level[1] = level_db(native, NATIVE_RATE, floor(hz));
        most = fmax(most, fabs(level[1] - level[0]));
    }
    printf("EQ 48 kHz                    response within %.2f dB of stock, 50 Hz to 8 kHz\n", most);
    assert(most < 0.3);

    /* Drive: the same harmonics from clean to fully clipped. */
    most = 0;
    for (double level = 0.003; level < 1; level *= 3)
        for (double hz = 110; hz < 1000; hz *= 2) {
            double a[8], b[8];
            tone(STOCK_RATE, hz, level);
            run_stock(DRIVE);
            for (unsigned n = 1; n < 8; n += 2)
                a[n] = level_db(stock, STOCK_RATE, n * hz);
            tone(NATIVE_RATE, hz, level);
            run_native(DRIVE, &retune);
            for (unsigned n = 1; n < 8; n += 2) {
                b[n] = level_db(native, NATIVE_RATE, n * hz);
                if (a[n] > a[1] - 40)
                    most = fmax(most, fabs(b[n] - a[n]));
            }
        }
    printf("drive 48 kHz                 fundamental and harmonics to the 7th within %.2f dB of stock\n", most);
    assert(most < 0.5);

    /* Gate: opens and closes after the same time; hum under the threshold stays out. */
    double opens[2], closes[2];
    for (unsigned at_48 = 0; at_48 < 2; ++at_48) {
        unsigned rate = at_48 ? NATIVE_RATE : STOCK_RATE;
        for (unsigned i = 0; i < LENGTH; ++i)
            input[i] = (i < rate / 2 ? 0.05f : 0.00005f) * (i & 1 ? 1.0f : -1.0f);
        run_stock(GATE);
        run_native(GATE, &retune);
        const float *out = at_48 ? native : stock;
        unsigned length = rate / 2, open = 0;
        while (open < length && fabsf(out[open]) < 0.9f * 0.05f)
            ++open;
        opens[at_48] = 1000.0 * open / rate;
        closes[at_48] = settles_ms(out, rate, length, 0.1f, 0);
    }
    printf("gate 48 kHz                  opens in %.2f ms (stock %.2f), closes in %.1f ms (stock %.1f)\n",
           opens[1], opens[0], closes[1], closes[0]);
    assert(fabs(opens[1] - opens[0]) < 0.1 && fabs(closes[1] - closes[0]) < 1.0 && opens[1] < 10 && closes[1] < 400);

    /* Chorus: an impulse comes back after the same time, and the LFO turns at the same speed. */
    most = 0;
    for (double at = 0.05; at < 1.8; at += 0.1) {
        double echo[2];
        for (unsigned at_48 = 0; at_48 < 2; ++at_48) {
            unsigned rate = at_48 ? NATIVE_RATE : STOCK_RATE, start = (unsigned)(at * rate);
            memset(input, 0, sizeof(input));
            input[start] = 1;
            run_stock(CHORUS);
            run_native(CHORUS, &retune);
            const float *out = at_48 ? native : stock;
            double sum = 0, moment = 0;
            assert(fabsf(out[start] - 0.7f) < 1e-6f);
            for (unsigned i = start + 1; i < LENGTH; ++i) {
                sum += out[i];
                moment += (double)out[i] * (i - start);
            }
            assert(fabs(sum - 0.3) < 0.01);
            echo[at_48] = 1000 * moment / sum / rate;
            assert(echo[at_48] > 9.9 && echo[at_48] < 20.1);
        }
        most = fmax(most, fabs(echo[1] - echo[0]));
    }
    printf("chorus 48 kHz                delay within %.3f ms of stock through the LFO's turn\n", most);
    assert(most < 0.05);

    /* A delay that creeps away from a whole number of samples, as at the LFO's turning points, still moves. */
    static float ramp[FROST_CHORUS_WORDS];
    float taps[FROST_POST_FRAMES];
    for (unsigned i = 0; i < FROST_CHORUS_WORDS; ++i)
        ramp[i] = (float)i;
    for (int way = -1; way <= 1; way += 2)
        for (float slope = 1e-7f; slope < 0.5f; slope *= 3) {
            frost_post_read_moving(ramp, FROST_CHORUS_WORDS, 1000, 816, (float)way * slope, taps, FROST_POST_FRAMES, 1);
            for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
                assert(fabs(taps[i] - (1000.0 + i - 816 - way * (double)slope * i)) < 1e-3);
        }

    /* Everything on: extreme input stays finite, a stop is exact, a restart holds no old sound. */
    int32_t samples[FROST_POST_FRAMES], before[FROST_POST_FRAMES];
    const uint32_t front = FROST_NATIVE_GATE | FROST_NATIVE_WAH | FROST_NATIVE_COMP | FROST_NATIVE_DRIVE;
    uint32_t random = 1;
    unsigned audible = 0;
    memset(&fx, 0, sizeof(fx));
    frost_effects_start(&fx);
    for (unsigned block = 0; block < 4000; ++block) {
        uint32_t mask = block < 1500 || block >= 2500 ? FROST_NATIVE_ALL : FROST_NATIVE_BOTH;
        for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
            random = random * 1664525u + 1013904223u;
            samples[i] = block >= 2000 ? 0 : random >> 31 ? INT32_MAX : INT32_MIN;
        }
        memcpy(before, samples, sizeof(before));
        const int32_t *heard = frost_effects_front(&fx, samples, mask);
        assert(!memcmp(before, samples, sizeof(before)));
        if (block >= 1504 && block < 2500)
            assert(heard == samples);
        if (block >= 2500)
            for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
                audible += heard[i] != 0;
        memcpy(samples, heard, sizeof(before));
        memcpy(before, samples, sizeof(before));
        frost_effects_back(&fx, samples, mask);
        for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
            assert(isfinite(fx.post.audio[i]) && fabsf(fx.post.audio[i]) < 8);
        if (block >= 1504 && block < 2500)
            assert(!memcmp(before, samples, sizeof(before)));
        if (block >= 2500)
            for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
                audible += samples[i] != 0;
    }
    assert(!audible);

    /* Each switch alone on a steady tone: no step larger than the effect itself makes. */
    float worst = 0;
    for (unsigned bit = FROST_NATIVE_GATE; bit <= FROST_NATIVE_COMP; bit <<= 1) {
        float last = 0, steady = 0, jump = 0;
        memset(&fx, 0, sizeof(fx));
        frost_effects_start(&fx);
        for (unsigned block = 0; block < 1200; ++block) {
            unsigned on = block / 150 & 1;
            for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
                samples[i] = (int32_t)(2e8 * sin(2 * M_PI * 220 * (block * 64 + i) / NATIVE_RATE));
            const int32_t *heard = frost_effects_front(&fx, samples, on ? bit & front : 0);
            memmove(samples, heard, sizeof(samples));
            frost_effects_back(&fx, samples, on ? bit & ~front : 0);
            for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
                float sample = (float)samples[i] / 2147483648.0f, step = fabsf(sample - last);
                last = sample;
                if (block % 150 >= 40)
                    steady = fmaxf(steady, step);
                else if (block >= 150)
                    jump = fmaxf(jump, step);
            }
        }
        worst = fmaxf(worst, jump / steady);
    }
    printf("switching                    largest step %.2f times the steady sound's\n", worst);
    assert(worst < 1.3f);
    check_orders();
    puts("bypass                       samples unchanged when stopped, no old sound when switched on");
    return 0;
}
