#ifndef FROST_NATIVE_CONTROLLER_H
#define FROST_NATIVE_CONTROLLER_H
#include <stdint.h>
#include "../tuning.h"

/* Captures and cabs by storage slot, 0 = built in. */
int frost_native_start(unsigned capture, unsigned cab);
void frost_native_enable(unsigned mask);
void frost_native_tune(const frost_tuning_t *tuning);
void frost_native_select(unsigned capture, unsigned cab);
void frost_native_poll(void);                /* main loop: carries out the selection */
unsigned frost_native_busy(void);
unsigned frost_native_fault(void);           /* the wanted file was refused, the sound before it plays on */
uint32_t frost_native_blocks(void);
uint32_t frost_native_capture_crc(void);
#endif
