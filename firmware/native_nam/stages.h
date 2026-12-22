#ifndef FROST_NATIVE_STAGES_H
#define FROST_NATIVE_STAGES_H

/* Switchable stages. Saved choices hold this mask, so a bit keeps its meaning; new stages take the next free one.
 * The controller runs MODEL and CAB. The DSP runs the others, told by the return's LW_FLAGS word.
 * Sound passes GATE, WAH, COMP, DRIVE, MODEL, CAB, EQ, CHORUS, ECHO, REVERB. */
enum {
    FROST_NATIVE_MODEL = 1,
    FROST_NATIVE_CAB = 2,
    FROST_NATIVE_BOTH = 3,
    FROST_NATIVE_ECHO = 4,
    FROST_NATIVE_REVERB = 8,
    FROST_NATIVE_GATE = 16,
    FROST_NATIVE_DRIVE = 32,
    FROST_NATIVE_EQ = 64,
    FROST_NATIVE_CHORUS = 128,
    FROST_NATIVE_WAH = 256,
    FROST_NATIVE_COMP = 512,
    FROST_NATIVE_ALL = 1023,
    FROST_NATIVE_START = FROST_NATIVE_BOTH   /* until choices are saved: all effects off */
};
#endif
