#ifndef FROST_NAM_BLOCK_H
#define FROST_NAM_BLOCK_H
/* The NAM block (effect type 33): plays a NAM A2 Lite capture and one cab, both on the controller.
 * Controls (library units): MODEL 0..55 (0 = none, else a stored capture), GAIN -12..+12 dB input,
 * LEVEL 0..100 (50 = unity), BASS / MIDDLE / TREBLE -12..+12 dB (the bands of the EQ block). MODEL is the controller's:
 * the DSP only sends the input and plays the reply. CAB VOL, LOW CUT and HIGH CUT belong to the cab that a full preset
 * of before the separate IR block keeps inside its NAM (firmware/controller/preset_store.h); else they do nothing.
 *
 * An IR block right after the NAM shares its trip to the controller, which plays the cabinet too: a cabinet is linear, so
 * this block's LEVEL and tone may follow it. While the NAM is off, the controller plays the NAM's input through the cabinet
 * and the IR block takes frost_nam_pair instead of the chain's sound. */
#include <stdint.h>
#include "../modulation/modulation.h"
#include "../common/block.h"
#include "../cabinet_ir/ir.h"
#define FROST_NAM_CONTROLS 9u
typedef struct { FrostModulation *ring;float tone[2],cut[FROST_IR_CUT_STATE],wet; } FrostNam;
/* p: parameters at the end of the block, then (p[FROST_PARAMETERS]) whether the block is on. p_start (0 = none): parameters at its start; GAIN and LEVEL then ramp. */
void frost_nam_reset(FrostNam *s);
float frost_nam_sample(FrostNam *s,float x,const float *p);
void frost_nam_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start);
/* Block entry usable by the engine (the loaded overlay copy on target). */
extern FrostBlockFn frost_nam_block_kernel;
/* The link (firmware/dsp/nam_link.h): sends 64 samples, plays the reply; returns whether the NAM's own cab is in the sound. */
extern unsigned (*frost_nam_fn)(const float *x,float *y,unsigned on);
/* What an IR block right after the NAM hears: from (0 = the chain's sound). */
typedef struct { float mix[64];const float *from;uint32_t spare[40]; } FrostNamPair;
extern FrostNamPair frost_nam_pair;
#endif
