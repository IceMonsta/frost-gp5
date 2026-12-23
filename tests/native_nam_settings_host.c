/* The native profile's effect settings: values against the stock formulas, screen text, and turning knobs while playing. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "effects/common/frost_dsp.c"
#include "effects/drives/drives.c"

#define GP5_CYCLE_COUNT() 0u
#include "firmware/native_nam/dsp/effects.h"
#include "firmware/native_nam/nds32/settings.c"

static frost_effects_t fx;
static uint8_t value[FROST_SETTINGS];

static void defaults(void)
{
    for (unsigned i = 0; i < FROST_SETTINGS; ++i)
        value[i] = frost_setting[i].initial;
}

static void near_at(int line, double got, double wanted)
{
    if (fabs(got - wanted) > 4e-6 * fabs(wanted) + 1e-7) {
        printf("line %d: %.9g, not %.9g\n", line, got, wanted);
        assert(0);
    }
}
#define near(got, wanted) near_at(__LINE__, got, wanted)

static double retuned(double coefficient, double steps)
{
    return 1 - pow(1 - coefficient, steps * 44100 / 48000);
}

/* The settings as they arrive in a return frame. */
static void send(int damaged)
{
    union { frost_tuning_t tuning; uint32_t word[FROST_TUNING_WORDS]; } set;
    int32_t frame[1 + FROST_TUNING_WORDS];
    frost_tuning_make(value, &set.tuning);
    frame[0] = (int32_t)frost_tuning_hash(set.word);
    memcpy(frame + 1, set.word, sizeof(set));
    if (damaged)
        frame[damaged] ^= 1 << damaged;
    if ((uint32_t)frame[0] != fx.hash)
        frost_effects_tune(&fx, frame);
}

static void check_values(void)
{
    frost_tuning_t t;
    defaults();
    frost_tuning_make(value, &t);
    near(t.gate_threshold, frost_gate_voice.threshold);
    near(t.drive_gain, frost_drive_voice.gain);
    near(t.drive_bandwidth, frost_drive_voice.bandwidth);
    near(t.drive_tone, frost_drive_voice.tone);
    near(t.drive_level, frost_drive_voice.level);
    near(t.wah_base, frost_wah_voice.base);
    near(t.wah_reach, frost_wah_voice.reach);
    assert(fabs(t.wah_release / frost_wah_voice.release - 1) < 1e-3);
    near(t.comp_gain, frost_comp_voice.gain);
    near(t.comp_level, frost_comp_voice.level);
    near(t.eq_low, frost_eq_voice.low);
    near(t.eq_mid, frost_eq_voice.mid);
    near(t.eq_high, frost_eq_voice.high);
    near(t.chorus_depth, frost_chorus_voice.depth);
    near(t.chorus_turn, frost_chorus_voice.turn);
    near(t.chorus_mix, frost_chorus_voice.mix);
    near(t.delay_feedback, frost_post_delay_voice.feedback);
    near(t.delay_level, frost_post_delay_voice.level);
    assert(t.delay_length == frost_post_delay_voice.length);
    for (unsigned i = 0; i < 4; ++i)
        near(t.reverb_gain[i], frost_post_reverb_voice.gain[i]);
    near(t.reverb_damp, frost_post_reverb_voice.damp);
    near(t.reverb_mix, frost_post_reverb_voice.mix);

    for (unsigned at = 0; at <= 100; ++at) {
        for (unsigned i = 0; i < FROST_SETTINGS; ++i)
            value[i] = (uint8_t)(at * frost_setting[i].most / 100);
        frost_tuning_make(value, &t);
        FrostTsCoef c;
        const float scream[5] = {(float)at, (float)at, (float)at, 0, 0};
        ts_coef(&c, scream);
        assert(fabs(t.drive_gain / c.g - 1) < 1e-5);
        assert(fabs(t.drive_bandwidth - retuned(c.afc, 1)) < 1e-5);
        assert(fabs(t.drive_tone - c.k) < 1e-6 && fabs(t.drive_level - 0.8 * c.lv) < 1e-5);
        near(t.gate_threshold, pow(10, (value[FROST_SET_THRESHOLD] - 80) / 20.0));
        near(t.wah_base, 180 + 18.0 * at);
        near(t.wah_reach, 0.15 * at);
        assert(fabs(t.wah_release / retuned(1 / (1 + 44.1 * (10 + 10 * value[FROST_SET_WAH_DECAY])), 1) - 1) < 1e-3);
        near(t.comp_gain, 1 + 15e-4 * at * at);
        near(t.comp_level, 0.8 * c.lv);
        near(t.eq_low, pow(10, (value[FROST_SET_LOW] - 24) / 40.0));
        near(t.eq_mid, pow(10, (value[FROST_SET_MID] - 24) / 40.0));
        near(t.eq_high, pow(10, (value[FROST_SET_HIGH] - 24) / 40.0));
        for (unsigned i = 0; i < 4; ++i)
            near(t.reverb_gain[i], pow(value[FROST_SET_DECAY] / 100.0, frost_post_reverb_voice.line[i] * 44100.0 / (24000 * 1218.5)));
        assert(fabs(t.reverb_damp - retuned(1 - 0.0095 * at, 2)) < 1e-6);
        assert(t.delay_length >= FROST_DELAY_SHORTEST && t.delay_length <= FROST_DELAY_LONGEST);
        assert(t.delay_length == 24u * (15u + 5u * value[FROST_SET_TIME]));
        assert(720 + t.chorus_depth <= 1200);
    }
    puts("settings               defaults and full ranges match the stock formulas");
}

static void text(unsigned setting, unsigned at, const char *wanted)
{
    char got[12];
    memset(got, '#', sizeof(got));
    frost_setting_text(setting, at, got);
    if (strcmp(got, wanted))
        printf("setting %u at %u: \"%.11s\", not \"%s\"\n", setting, at, got, wanted);
    assert(!strcmp(got, wanted));
}

static void check_text(void)
{
    text(FROST_SET_THRESHOLD, 0, "-80 dB");
    text(FROST_SET_THRESHOLD, 60, "-20 dB");
    text(FROST_SET_DRIVE, 0, "0");
    text(FROST_SET_DRIVE, 100, "100");
    text(FROST_SET_LOW, 0, "-12.0 dB");
    text(FROST_SET_LOW, 23, "-0.5 dB");
    text(FROST_SET_LOW, 24, "0.0 dB");
    text(FROST_SET_LOW, 25, "+0.5 dB");
    text(FROST_SET_LOW, 48, "+12.0 dB");
    text(FROST_SET_RATE, 0, "0.05 Hz");
    text(FROST_SET_RATE, 15, "0.80 Hz");
    text(FROST_SET_RATE, 99, "5.00 Hz");
    text(FROST_SET_TIME, 0, "15 ms");
    text(FROST_SET_TIME, 61, "320 ms");
    text(FROST_SET_TIME, 157, "800 ms");
    text(FROST_SET_WAH_DECAY, 24, "250 ms");
    text(FROST_SET_WAH_DECAY, 99, "1000 ms");
    for (unsigned i = 0; i < FROST_SETTINGS; ++i)
        for (unsigned at = 0; at <= frost_setting[i].most; ++at) {
            char got[13];
            got[12] = '#';
            frost_setting_text(i, at, got);
            assert(strlen(got) < 12 && got[12] == '#');
        }
    puts("screen text            signs, decimals and units");
}

static float run(int32_t *samples, uint32_t mask, unsigned block, double level)
{
    static float last;
    float most = 0;
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i)
        samples[i] = (int32_t)(level * 2147483647.0 * sin(2 * M_PI * 220 * (block * 64 + i) / 48000));
    memmove(samples, frost_effects_front(&fx, samples, mask), FROST_POST_FRAMES * 4);
    frost_effects_back(&fx, samples, mask);
    for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
        float sample = (float)samples[i] / 2147483648.0f;
        most = fmaxf(most, fabsf(sample - last));
        last = sample;
    }
    return most;
}

/* Each knob swept from end to end and back in fast steps on a steady tone, heard against the steady sound at
 * every eighth of its range. */
static void check_turning(void)
{
    static const uint32_t stage[FROST_SETTINGS] = {
        FROST_NATIVE_GATE, FROST_NATIVE_DRIVE, FROST_NATIVE_DRIVE, FROST_NATIVE_DRIVE,
        FROST_NATIVE_EQ, FROST_NATIVE_EQ, FROST_NATIVE_EQ,
        FROST_NATIVE_CHORUS, FROST_NATIVE_CHORUS, FROST_NATIVE_CHORUS,
        FROST_NATIVE_ECHO, FROST_NATIVE_ECHO, FROST_NATIVE_ECHO,
        FROST_NATIVE_REVERB, FROST_NATIVE_REVERB, FROST_NATIVE_REVERB,
        FROST_NATIVE_WAH, FROST_NATIVE_WAH, FROST_NATIVE_WAH,
        FROST_NATIVE_COMP, FROST_NATIVE_COMP,
    };
    int32_t samples[FROST_POST_FRAMES];
    float worst = 0;
    unsigned which = 0;
    for (unsigned i = 0; i < FROST_SETTINGS; ++i) {
        float steady = 0, turning = 0;
        unsigned block = 0;
        defaults();
        memset(&fx, 0, sizeof(fx));
        frost_effects_start(&fx);
        for (unsigned part = 0; part <= 8; ++part) {
            value[i] = (uint8_t)(part * frost_setting[i].most / 8);
            send(0);
            for (unsigned n = 0; n < 1600; ++n) {
                float step = run(samples, stage[i], block++, 0.1);
                if (n >= 800)
                    steady = fmaxf(steady, step);
            }
        }
        /* 5 counts every 20 ms */
        for (int at = frost_setting[i].most, way = -5, turns = 0; turns < 4;) {
            at += way;
            if (at <= 0 || at >= frost_setting[i].most) {
                at = at <= 0 ? 0 : frost_setting[i].most;
                way = -way;
                ++turns;
            }
            value[i] = (uint8_t)at;
            send(0);
            for (unsigned n = 0; n < 15; ++n)
                turning = fmaxf(turning, run(samples, stage[i], block++, 0.1));
        }
        if (turning / steady > worst) {
            worst = turning / steady;
            which = i;
        }
    }
    printf("turning a knob         largest step %.2f times the steady sound's (%s)\n", worst, frost_setting[which].name);
    assert(worst < 1.5f);
}

static void check_frames(void)
{
    int32_t samples[FROST_POST_FRAMES];
    memset(&fx, 0, sizeof(fx));
    frost_effects_start(&fx);
    defaults();
    value[FROST_SET_TIME] = 157;
    for (int word = 1; word <= (int)FROST_TUNING_WORDS; ++word)
        send(word);
    assert(!fx.hash && !fx.gliding);
    /* Undamaged, but not an order: an effect twice, or more in front than there are. */
    for (unsigned i = 0; i < 2; ++i) {
        union { frost_tuning_t tuning; uint32_t word[FROST_TUNING_WORDS]; } set;
        int32_t frame[1 + FROST_TUNING_WORDS];
        frost_tuning_make(value, &set.tuning);
        assert(set.tuning.order == FROST_ORDER_START);
        set.tuning.order = i ? 0x09FAC688u : 0x04FAC689u;
        frame[0] = (int32_t)frost_tuning_hash(set.word);
        memcpy(frame + 1, set.word, sizeof(set));
        frost_effects_tune(&fx, frame);
        assert(!fx.hash && fx.wanted.order == FROST_ORDER_START);
    }
    send(0);
    assert(fx.hash && fx.gliding);
    for (unsigned block = 0; block < FROST_GLIDE_BLOCKS; ++block)
        run(samples, 0, block, 0.1);
    assert(!fx.gliding && fx.voice.delay.length == FROST_DELAY_LONGEST);
    printf("return frame           damaged settings are ignored, good ones settle in %d blocks\n", FROST_GLIDE_BLOCKS);
}

/* Any settings with any input: finite, bounded and silent in the end. */
static void check_extremes(void)
{
    int32_t samples[FROST_POST_FRAMES];
    uint32_t random = 1;
    float peak = 0;
    memset(&fx, 0, sizeof(fx));
    frost_effects_start(&fx);
    for (unsigned block = 0; block < 60000; ++block) {
        if (block % 50 == 0 && block < 30000)
            for (unsigned i = 0; i < FROST_SETTINGS; ++i) {
                random = random * 1664525u + 1013904223u;
                unsigned pick = random >> 24;
                value[i] = pick < 80 ? 0 : pick < 160 ? frost_setting[i].most : (uint8_t)(pick % (frost_setting[i].most + 1u));
            }
        if (block == 30000)
            for (unsigned i = 0; i < FROST_SETTINGS; ++i)
                value[i] = i == FROST_SET_THRESHOLD ? 0 : frost_setting[i].most;
        if (block == 36000)                  /* F.BACK 100 repeats for minutes, like DIGI */
            value[FROST_SET_FEEDBACK] = 30;
        send(0);
        for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
            random = random * 1664525u + 1013904223u;
            samples[i] = block >= 34000 ? 0 : random >> 31 ? INT32_MAX : INT32_MIN;
        }
        memmove(samples, frost_effects_front(&fx, samples, FROST_NATIVE_ALL), sizeof(samples));
        frost_effects_back(&fx, samples, FROST_NATIVE_ALL);
        for (unsigned i = 0; i < FROST_POST_FRAMES; ++i) {
            assert(isfinite(fx.post.audio[i]));
            peak = fmaxf(peak, fabsf(fx.post.audio[i]));
            if (block > 59900)
                assert(abs(samples[i]) < 2147);          /* -120 dBFS */
        }
    }
    printf("extreme settings       finite, peak %.1f before the output limit, silent once F.BACK is turned down\n", peak);
    assert(peak < 200);
}

int main(void)
{
    check_values();
    check_text();
    check_frames();
    check_turning();
    check_extremes();
    return 0;
}
