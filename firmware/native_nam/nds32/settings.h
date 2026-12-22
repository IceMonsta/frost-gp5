#ifndef FROST_NATIVE_SETTINGS_H
#define FROST_NATIVE_SETTINGS_H
#include <stdint.h>
#include "../tuning.h"

/* Saved choices hold one byte per setting in this order. Append new ones; never move or rescale these. */
enum {
    FROST_SET_THRESHOLD,
    FROST_SET_DRIVE, FROST_SET_TONE, FROST_SET_LEVEL,
    FROST_SET_LOW, FROST_SET_MID, FROST_SET_HIGH,
    FROST_SET_RATE, FROST_SET_DEPTH, FROST_SET_CHORUS_MIX,
    FROST_SET_TIME, FROST_SET_FEEDBACK, FROST_SET_ECHO,
    FROST_SET_DECAY, FROST_SET_DAMP, FROST_SET_REVERB_MIX,
    FROST_SET_WAH_SENS, FROST_SET_MANUAL, FROST_SET_WAH_DECAY,
    FROST_SET_COMP_SENS, FROST_SET_OUTPUT,
    FROST_SETTINGS
};

typedef struct {
    const char *name, *unit;
    int16_t low, step;                       /* shown value of 0, and per count; hundredths when decimals is 2 */
    uint8_t most, initial, decimals;
} frost_setting_t;

extern const frost_setting_t frost_setting[FROST_SETTINGS];

void frost_setting_text(unsigned setting, unsigned value, char text[12]);
void frost_tuning_make(const uint8_t *values, frost_tuning_t *tuning);
#endif
