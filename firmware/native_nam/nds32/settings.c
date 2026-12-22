#include "settings.h"

/* Ranges follow the stock effects (engine/metadata.h, engine/library.h). The gate and EQ are shown in dB. */
const frost_setting_t frost_setting[FROST_SETTINGS] = {
    {"THRESH", " dB", -80, 1, 60, 20, 0},
    {"DRIVE", "", 0, 1, 100, 50, 0},
    {"TONE", "", 0, 1, 100, 50, 0},
    {"LEVEL", "", 0, 1, 100, 50, 0},
    {"LOW", " dB", -1200, 50, 48, 20, 1},
    {"MID", " dB", -1200, 50, 48, 30, 1},
    {"HIGH", " dB", -1200, 50, 48, 28, 1},
    {"RATE", " Hz", 5, 5, 99, 15, 2},
    {"DEPTH", "", 0, 1, 100, 50, 0},
    {"MIX", "", 0, 1, 100, 30, 0},
    {"TIME", " ms", 15, 5, 157, 61, 0},
    {"F.BACK", "", 0, 1, 100, 30, 0},
    {"E.LEVEL", "", 0, 1, 100, 50, 0},
    {"DECAY", "", 0, 1, 95, 90, 0},
    {"DAMP", "", 0, 1, 100, 50, 0},
    {"MIX", "", 0, 1, 100, 40, 0},
    {"SENS", "", 0, 1, 100, 50, 0},
    {"MANUAL", "", 0, 1, 100, 25, 0},
    {"DECAY", " ms", 10, 10, 99, 24, 0},
    {"SENS", "", 0, 1, 100, 50, 0},
    {"OUTPUT", "", 0, 1, 100, 50, 0},
};

static int shown(unsigned setting, unsigned value)
{
    const frost_setting_t *s = &frost_setting[setting];
    return s->low + s->step * (int)(value > s->most ? s->most : value);
}

void frost_setting_text(unsigned setting, unsigned value, char text[12])
{
    const frost_setting_t *s = &frost_setting[setting];
    int number = shown(setting, value), size = number < 0 ? -number : number;
    char digit[8];
    unsigned digits = 0, least = s->decimals ? 3 : 1;
    while (size || digits < least) {
        digit[digits++] = (char)('0' + size % 10);
        size /= 10;
    }
    if (number < 0)
        *text++ = '-';
    else if (number && s->low < 0)
        *text++ = '+';
    while (digits) {
        --digits;
        if (s->decimals != 1 || digits)      /* one decimal: hundredths without the last digit */
            *text++ = digit[digits];
        if (s->decimals && digits == 2)
            *text++ = '.';
    }
    for (const char *unit = s->unit; *unit;)
        *text++ = *unit++;
    *text = 0;
}

/* Base 2 power and logarithm, to a few units in the seventh digit. */
static float power2(float x)
{
    union { float f; uint32_t u; } scale;
    int whole = (int)(x < 0 ? x - 0.5f : x + 0.5f);
    float t = (x - (float)whole) * 0.69314718f;
    if (whole < -126)
        return 0;
    scale.u = (uint32_t)(whole + 127) << 23;
    return scale.f * (1 + t * (1 + t * (1 / 2.0f + t * (1 / 6.0f + t * (1 / 24.0f + t * (1 / 120.0f + t / 720))))));
}

static float log2_of(float x)
{
    union { float f; uint32_t u; } bits = {x};
    int exponent = (int)(bits.u >> 23) - 127;
    bits.u = (bits.u & 0x007fffffu) | 0x3f800000u;
    float r = (bits.f - 1.41421356f) / (bits.f + 1.41421356f), r2 = r * r;
    return (float)exponent + 0.5f + 2.88539008f * r * (1 + r2 * (1 / 3.0f + r2 * (1 / 5.0f + r2 / 7)));
}

static float power(float base, float exponent)
{
    return base < 1e-6f ? 0 : power2(log2_of(base) * exponent);
}

static float decibels(int hundredths)
{
    return power2((float)hundredths * 0.0016609640f);
}

void frost_tuning_make(const uint8_t *values, frost_tuning_t *tuning)
{
    /* Stock comb decay per second over each 24 kHz line: line * 44100 / (24000 * 1218.5). */
    static const float line[4] = {0.82487690f, 0.95154904f, 1.0571092f, 1.1204452f};
    int v[FROST_SETTINGS];
    for (unsigned i = 0; i < FROST_SETTINGS; ++i)
        v[i] = shown(i, values[i]);

    tuning->gate_threshold = decibels(100 * v[FROST_SET_THRESHOLD]);

    tuning->wah_base = 180 + 18 * (float)v[FROST_SET_MANUAL];
    tuning->wah_reach = 0.15f * (float)v[FROST_SET_WAH_SENS];
    tuning->wah_release = 1 / (1 + 48 * (float)v[FROST_SET_WAH_DECAY]);

    float amount = 0.01f * (float)v[FROST_SET_COMP_SENS], output = 0.02f * (float)v[FROST_SET_OUTPUT];
    tuning->comp_gain = 1 + 15 * amount * amount;
    tuning->comp_level = 0.8f * output * output;

    /* SCREAM: the 500k DRIVE pot has a square taper. More drive also lowers the clipping amplifier's bandwidth. */
    float turn = 0.01f * (float)v[FROST_SET_DRIVE], ohms = 51e3f + 500e3f * turn * turn;
    float hertz = 1 / (6.2831853f * ohms * 51e-12f), corner = 6.2831853f / 44100;
    corner *= hertz > 16000 ? 16000 : hertz;
    tuning->drive_gain = ohms * (1 / 4.7e3f);
    tuning->drive_bandwidth = 1 - power(1 / (1 + corner), 44100 / 48000.0f);
    tuning->drive_tone = 0.12f + 0.01f * (float)v[FROST_SET_TONE];
    turn = 0.02f * (float)v[FROST_SET_LEVEL];
    tuning->drive_level = 0.8f * turn * turn;

    tuning->eq_low = decibels(v[FROST_SET_LOW]);
    tuning->eq_mid = decibels(v[FROST_SET_MID]);
    tuning->eq_high = decibels(v[FROST_SET_HIGH]);

    tuning->chorus_turn = 0.01f * (float)v[FROST_SET_RATE] * (64 / 48000.0f);
    tuning->chorus_depth = 4.8f * (float)v[FROST_SET_DEPTH];
    tuning->chorus_mix = 0.01f * (float)v[FROST_SET_CHORUS_MIX];

    tuning->order = FROST_ORDER_START;
    tuning->delay_length = (uint32_t)v[FROST_SET_TIME] * 24;
    tuning->delay_feedback = 0.0097f * (float)v[FROST_SET_FEEDBACK];
    tuning->delay_level = 0.012f * (float)v[FROST_SET_ECHO];

    for (unsigned i = 0; i < 4; ++i)
        tuning->reverb_gain[i] = power(0.01f * (float)v[FROST_SET_DECAY], line[i]);
    tuning->reverb_damp = 1 - power(0.0095f * (float)v[FROST_SET_DAMP], 2 * 44100 / 48000.0f);
    tuning->reverb_mix = 0.01f * (float)v[FROST_SET_REVERB_MIX];
}
