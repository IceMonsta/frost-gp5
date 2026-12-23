#ifndef FROST_EFFECT_H
#define FROST_EFFECT_H
#include <stdint.h>
#include "../effects/cabinet_ir/ir.h"
#include "../effects/overdrive/overdrive.h"
#include "../effects/delay/delay.h"
#include "../effects/modulation/modulation.h"
#include "../effects/reverb/reverb.h"
#include "../effects/drives/drives.h"
#include "../effects/dynamics/dynamics.h"
#include "../effects/modulators/modulators.h"
#include "../effects/octave/octave.h"
#include "../effects/drop_tune/drop_tune.h"
#include "../effects/delays/delays.h"
#include "../effects/reverbs/reverbs.h"
#include "../effects/nam/nam.h"
#include "../effects/reverb/storage.h"
#include "../effects/ns1x/ns1x.h"
#include "../effects/multiband/multiband.h"
#include "../effects/highpass/highpass.h"
#include "../effects/lowpass/lowpass.h"
#include "../effects/autowah/autowah.h"
#include "../effects/treble_boost/treble_boost.h"
#include "../effects/extras/extras.h"
#include "../effects/cali_eq/cali_eq.h"
#include "../effects/pingpong/pingpong.h"
#include "../effects/sl100/sl100.h"
#include "../effects/drives2/drives2.h"
#include "../effects/bass/bass.h"
#include "../effects/wah/wah.h"
#include "../effects/shimmer/shimmer.h"
#include "../effects/tape_sat/tape_sat.h"
#include "../effects/freeze/freeze.h"
#include "../effects/reverse/reverse.h"
#include "../effects/dualecho/dualecho.h"
#include "../effects/octavia/octavia.h"
#include "../effects/slicer/slicer.h"
#include "../effects/opto/opto.h"
#include "../effects/lofi/lofi.h"
#include "../effects/verbity2/verbity2.h"
#include "../effects/duckverb/duckverb.h"
#include "../effects/clearcoat/clearcoat.h"
#include "../effects/clipper/clipper.h"
#include "../effects/doubler/doubler.h"
#include "../effects/linesel/linesel.h"
#include "../effects/rainsel/rainsel.h"
#include "../effects/split/split.h"
#include "../effects/bassamp/bassamp.h"
#include "../effects/suboct/suboct.h"
#include "../effects/basswah/basswah.h"
#include "../effects/timmy/timmy.h"
#include "../effects/voice/deess.h"
#include "../effects/voice/exciter.h"
#include "../effects/stutter/stutter.h"
#include "../effects/tapestop/tapestop.h"
#include "../effects/glitch/glitch.h"
#include "../effects/fracture/fracture.h"
#include "../effects/autopan/autopan.h"
#include "../effects/pitchdly/pitchdly.h"
#include "../effects/ricochet/ricochet.h"
#include "../effects/filtramp/filtramp.h"
#include "../effects/havoc/havoc.h"
#include "../effects/bassdrv/bassdrv.h"
#include "../effects/freqout/freqout.h"
#include "../effects/point/point.h"
#include "../effects/gatelope/gatelope.h"
#include "../effects/powersag/powersag.h"
#include "../effects/nasty/nasty.h"
#include "../effects/ensemble/ensemble.h"
#include "../effects/flutter/flutter.h"
#include "../effects/formant/formant.h"
#include "../effects/steps/steps.h"
#include "../effects/synth/synth.h"
#include "../effects/whammy/whammy.h"
#include "../effects/grain/grain.h"
#include "../effects/pad/pad.h"
#include "../effects/harmny/harmny.h"
#include "../effects/basseq/basseq.h"
#include "../effects/antdly/antdly.h"
#include "../effects/hlpf/hlpf.h"
#include "../effects/gain/gain.h"
#include "stereo.h"
#include "../effects/foxx/foxx.h"
#include "../effects/tape/tape.h"
#include "../effects/vintage_fuzz/vintage_fuzz.h"
#include "../effects/acoustic/acoustic.h"
#include "../effects/amp_heads/amp_heads.h"
#include "metadata.h"
#include "library.h"
#define FROST_BYPASS_FADE 128u
enum { FROST_BYPASS_KEEP_HISTORY, FROST_BYPASS_CUT_AND_SUSPEND };
typedef union {
    struct { float envelope, gain; uint32_t open; } gate;
    struct { float low, high_low; } eq;
    FrostOverdrive overdrive;
    FrostIR *ir; /* caller-owned workspace, unique per IR instance */
    /* 32c: the IR block's LOW/HIGH CUT filter state follows the same
     * pointer (first member). Fits the union; no size or layout change. */
    struct { FrostIR *ir; float cut[FROST_IR_CUT_STATE]; } ir_cut;
    FrostDelay *delay; /* separate caller-owned large workspace */
    FrostModulation *modulation;
    FrostChorusState chorus;  /* CHORUS: the same ring pointer first, then INSTR BASS's split (effects/chorus) */
    FrostReverbWorkspace *reverb;
    /* Appended pedal-inspired models. Large histories stay in the exclusive
     * class workspaces; only filters/LFOs/envelopes live per slot. */
    FrostDrive drive;
    FrostDynaComp dynacomp;
    FrostCompPlus compplus;
    FrostGE9 ge9;
    FrostNS2 ns2;
    FrostPhase90 phase90;
    FrostUniVibe univibe;
    FrostTR2 tr2;
    FrostModState mod;
    FrostOctave octave;
    FrostDropTune drop;
    FrostDD3 dd3;
    FrostDM2 dm2;
    FrostReverbActiveModel reverb_model;
    FrostNam nam;
    FrostNS1X ns1x;
    FrostMultiband multiband;
    FrostHlpf hlpf;              /* merged HPF+LPF (type 37) */
    FrostGainBoost gainboost;    /* merged GAIN+BOOST (type 0) */
    FrostAutowah autowah;
    FrostTrebleBoost treble_boost;
    FrostFoxx foxx;
    FrostTape tape;
    FrostVintageFuzz vintage_fuzz;
    FrostAcoustic acoustic;
    FrostAmpHead amphead;
    /* 32l: effects/extras (each within the union's existing size) */
    FrostRotary rotary;
    FrostRingMod ringmod;
    FrostCrusher crusher;
    FrostHarmTrem harmtrem;
    FrostMuff muff;
    FrostSwell swell;
    FrostCaliEq cali_eq;   /* beta.14 */
    FrostPingPong pingpong;   /* beta.14 */
    FrostSl100 sl100;   /* beta.14 */
    FrostDrive2 drive2;   /* effects/drives2 (SD-1, MT-2, HM-2, FZ-2 styles) */
    FrostBass bass;       /* effects/bass */
    FrostWah wah;         /* effects/wah */
    FrostShimmer shimmer; /* effects/shimmer (ring in the delay workspace) */
    FrostTapeSat tapesat;     /* effects/tape_sat */
    FrostFreeze freeze;       /* effects/freeze (rings in the delay workspace) */
    FrostReverse reverse;     /* effects/reverse (ring in the delay workspace) */
    FrostDualEcho dualecho;   /* effects/dualecho (ring in the delay workspace) */
    FrostLofi lofi;           /* effects/lofi (ring in the delay workspace) */
    FrostVerbity2 verbity2;   /* effects/verbity2 (ring in the delay workspace) */
    FrostDuckverb duckverb;   /* effects/duckverb (ring in the delay workspace) */
    FrostClearcoat clearcoat; /* effects/clearcoat (ring in the delay workspace) */
    FrostClipper clipper;     /* effects/clipper */
    FrostDoubler doubler;     /* effects/doubler (ring in the modulation workspace) */
    FrostOctavia octavia;     /* effects/octavia */
    FrostSlicer slicer;       /* effects/slicer */
    FrostOpto opto;           /* effects/opto */
    FrostBassAmp bassamp;     /* effects/bassamp */
    FrostSubOct suboct;       /* effects/suboct */
    FrostBassWah basswah;     /* effects/basswah */
    FrostTimmy timmy;         /* effects/timmy (FrostDrive state) */
    FrostDeess deess;         /* effects/voice */
    FrostExciter exciter;     /* effects/voice */
    FrostStutter stutter;     /* effects/stutter */
    FrostTapeStop tapestop;   /* effects/tapestop */
    FrostGlitch glitch;       /* effects/glitch */
    FrostFracture fracture;   /* effects/fracture */
    FrostAutopan autopan;     /* effects/autopan */
    FrostPitchdly pitchdly;   /* effects/pitchdly (ring in the delay workspace) */
    FrostRicochet ricochet;
    FrostFiltramp filtramp;
    FrostHavoc havoc;
    FrostBassdrv bassdrv;     /* effects/bassdrv */
    FrostFreqout freqout;     /* effects/freqout */
    FrostPoint point;         /* effects/point */
    FrostGatelope gatelope;   /* effects/gatelope */
    FrostPowersag powersag;   /* effects/powersag */
    FrostNasty nasty;      /* effects/nasty (buf first: the modulation ring) */
    FrostEnsemble ensemble;   /* effects/ensemble (buf first: the modulation ring) */
    FrostFlutter flutter;    /* effects/flutter (buf first: the modulation ring) */
    FrostFormant formant;     /* effects/formant */
    FrostAntDelay antdly;     /* effects/antdly (ring first: the delay ring, its tail only) */
    FrostSteps steps;         /* effects/steps */
    FrostSynth synth;         /* effects/synth */
    FrostWhammy whammy;       /* effects/whammy (ring first: the modulation ring) */
    FrostGrain grain;         /* effects/grain (ring first: the delay ring, as TAPE) */
    FrostPad pad;             /* effects/pad (ring first: the delay ring, as TAPE) */
    FrostHarmny harmny;       /* effects/harmny (ring first: the modulation ring) */
    FrostBassEq basseq;       /* effects/basseq */

} FrostEffectState;
#if defined(__arm__)
/* Pinned at 152 bytes (2026-12-16, SHIMMER's state is the largest). Every slot holds one: growing the union by D bytes
 * grows frost_chain by 9 x D in LARGE, which has no room left and moves pinned addresses. An effect's large buffers
 * go in the delay, modulation or reverb workspaces (frost_type_workspace), never in its slot state. */
typedef char FrostEffectStateSize[(sizeof(FrostEffectState)==152u)?1:-1];
#endif
typedef struct {
#if !(defined(__arm__) && defined(GP5_FIRMWARE))
    const char *name;
#endif
    unsigned parameter_count;
    const FrostParameter *parameters; /* exactly parameter_count entries (<= FROST_PARAMETERS) */
#if !(defined(__arm__) && defined(GP5_FIRMWARE))
    unsigned state_bytes, workspace_bytes;
#endif
    void (*reset)(FrostEffectState *state);
    float (*sample)(FrostEffectState *state, float input, const float *parameters);
} FrostEffect;
/* current[FROST_PARAMETERS] is an engine-provided ENGAGE input equal to the
 * slot's enable target, so a kernel (e.g. VB-2 RISE) can react to engagement.
 * It is never a stored/preset parameter. */
typedef struct {
    unsigned type;
    float target[FROST_PARAMETERS], current[FROST_PARAMETERS+1];
    float wet, wet_target;
    FrostEffectState state;
    unsigned bypass_policy, suspended;
} FrostInstance;
#include <stddef.h>
/* 2026-12-20: tail delays read their owner's type, QUALITY and ring through this layout (effects/delay/delay.h). */
typedef char FrostRingOwnerLayout[(offsetof(FrostInstance,target)==4u*FROST_RING_OWNER_TARGET &&
                                   offsetof(FrostInstance,state)==4u*FROST_RING_OWNER_STATE && FROST_PARAMETERS==10u)?1:-1];
extern FrostSplit frost_split;
extern const FrostEffect frost_effects[FROST_EFFECTS];
#ifdef FROST_OVERLAYS
/* 31i: loaded overlay kernel per type (NULL = not loaded); see firmware frost_ovl_load. */
typedef float (*FrostOvlKernel)(void *state,float input,const float *parameters);
extern FrostOvlKernel frost_ovl_kernel[FROST_EFFECT_CAPACITY];
/* 9-slot work: loaded block entry per type (NULL = none), filled with the
 * kernels by frost_ovl_load; a settled slot runs it once per block. */
extern FrostBlockFn frost_ovl_block[FROST_EFFECT_CAPACITY];
/* Per-sample entry for a loaded overlay kernel; input passes if not loaded.
 * Defined late in the unit (firmware) so table wrappers stay tiny tail calls. */
float frost_ovl_call(void *state,float x,const float *p,unsigned type);
#endif
const FrostEffect *frost_effect_find(unsigned type);
/* Stage 2b Cabinet Override (see frost_chain_request_ir_bypass). */
extern unsigned frost_ir_bypass;
void frost_instance_init(FrostInstance *s, unsigned type, FrostIR *ir_workspace);
/* Workspace type must match effect; IR compatibility initializer above stays. */
void frost_instance_init_workspace(FrostInstance *s,unsigned type,void *workspace);
void frost_instance_reset_history(FrostInstance *s);
/* The exclusive class workspace an instance uses, or NULL. */
const void *frost_instance_workspace(const FrostInstance *s);
float frost_instance_sample(FrostInstance *s, float input);
/* Signal admitted between stages: finite and within +/-FROST_SIGNAL_LIMIT. */
#define FROST_SIGNAL_LIMIT 16.0f
static inline int frost_signal_valid(float x)
{union {float f;uint32_t u;} v;v.f=x;
 return (v.u&0x7f800000u)!=0x7f800000u && x<=FROST_SIGNAL_LIMIT && x>=-FROST_SIGNAL_LIMIT;}
/* Block form of frost_instance_sample: identical per-sample arithmetic and
 * state sequence, applied in place to x[0..count). Stops after the first
 * sample whose output is not frost_signal_valid and returns its index;
 * returns count when every output is valid. Empty slots pass through. */
unsigned frost_instance_process(FrostInstance *s, float *x, unsigned count);
#endif
