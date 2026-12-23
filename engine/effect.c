#include <stddef.h>
#include "effect.h"
#include "hot_code.h"
#include "../effects/gain/gain.h"
#include "../effects/noise_gate/noise_gate.h"
#include "../effects/eq/eq.h"
#include "../effects/chorus/chorus.h"
#include "../effects/flanger/flanger.h"

static void gain_reset(FrostEffectState *s) { frost_gainboost_reset(&s->gainboost); }
static void gate_reset(FrostEffectState *s)
{ s->gate.envelope=s->gate.gain=0.0f;s->gate.open=0; }
static void eq_reset(FrostEffectState *s)
{ s->eq.low=s->eq.high_low=0.0f; }
static void ir_reset(FrostEffectState *s)
{ unsigned i,taps=frost_ir_history_taps(s->ir->taps);for(i=0;i<taps;++i)s->ir->history[i]=0.0f; }
FROST_HOT static float gain_sample(FrostEffectState *s,float x,const float *p)
{return frost_gainboost_sample(&s->gainboost,x,p);}
FROST_HOT static float gate_sample(FrostEffectState *s,float x,const float *p)
{ return frost_gate_sample(x,p[0],&s->gate.envelope,&s->gate.gain,&s->gate.open); }
FROST_HOT static float eq_sample(FrostEffectState *s,float x,const float *p)
{ return frost_eq_sample(x,p,&s->eq.low,&s->eq.high_low); }
FROST_HOT FROST_COLD static float ir_sample(FrostEffectState *s,float x,const float *p)
{ return frost_ir_sample(s->ir,x)*p[0]; }
static void overdrive_reset(FrostEffectState *s)
{ frost_overdrive_reset(&s->overdrive); }
FROST_HOT FROST_LARGE_ONLY static float overdrive_sample(FrostEffectState *s,float x,const float *p)
{ return frost_overdrive_sample(&s->overdrive,x,p); }
/* Boot-region callback (memory rule: its size must not change). frost_delay_reset, written so
 * the base is one add of a modified immediate: with the ring's position under 64 KB
 * (half-rate delays, 2026-12-01) GCC otherwise picks a movw sequence 12 bytes longer.
 * Same stores, same order: position, valid, distance; the release build pads to the old 24 bytes. */
typedef char frost_delay_reset_shape[(offsetof(FrostDelay,position)==FROST_DELAY_RESET_BASE+0x90u &&
    offsetof(FrostDelay,valid)==FROST_DELAY_RESET_BASE+0x94u && offsetof(FrostDelay,distance)==FROST_DELAY_RESET_BASE+0x98u)?1:-1];
static void delay_reset(FrostEffectState *s)
{
    char *b=(char *)s->delay+FROST_DELAY_RESET_BASE;
    __asm__("" : "+r"(b));
    *(unsigned *)(void *)(b+0x90u)=0;*(unsigned *)(void *)(b+0x94u)=0;*(float *)(void *)(b+0x98u)=0.0f;
#if defined(__arm__) && defined(GP5_FIRMWARE)
    __asm__ volatile("nop.w");   /* the old body was 24 bytes; this one is 20 without it */
#endif
}
FROST_HOT FROST_LARGE_ONLY static float delay_sample(FrostEffectState *s,float x,const float *p)
{return frost_delay_sample(s->delay,x,p);}
static void modulation_reset(FrostEffectState *s){frost_modulation_reset(s->modulation);}
/* frost_chorus_block reads the FrostModulation pointer at the start of the state (FrostChorusState.ring). */
typedef char frost_chorus_block_state[offsetof(FrostEffectState,modulation)==0 && offsetof(FrostEffectState,chorus.ring)==0?1:-1];
FROST_HOT FROST_LARGE_ONLY static float chorus_sample(FrostEffectState *s,float x,const float *p)
{return frost_chorus_slot_sample(s,x,p);}
FROST_HOT FROST_LARGE_ONLY static float flanger_sample(FrostEffectState *s,float x,const float *p)
{return frost_flanger_sample(s->modulation,x,p);}
static void reverb_reset(FrostEffectState *s){frost_active_reverb_reset(s->reverb);}
FROST_HOT static float reverb_sample(FrostEffectState *s,float x,const float *p)
{return frost_active_reverb_sample(s->reverb,x,p);}

/* ---- appended pedal-inspired models ---- */
#define FROST_WRAP(name,member,kernel,resetfn) static void name##_reset(FrostEffectState *s){resetfn(&s->member);} FROST_HOT static float name##_sample(FrostEffectState *s,float x,const float *p){return kernel(&s->member,x,p);}
#ifdef FROST_OVERLAYS
/* 31i: overlay kernels are reached through the loaded-copy table; a type whose
 * module is not loaded passes its input (the route admission sizes the pool so
 * every chain fits; see frost_ovl_load). */
/* 32l: in LARGE on the pedal (VARS is full); the overlay pool gave up 256 bytes for it. */
#if defined(GP5_LARGE) && defined(__arm__) && defined(GP5_FIRMWARE)
FrostOvlKernel frost_ovl_kernel[FROST_EFFECT_CAPACITY] GP5_LARGE;
FrostBlockFn frost_ovl_block[FROST_EFFECT_CAPACITY] GP5_LARGE;
#else
FrostOvlKernel frost_ovl_kernel[FROST_EFFECT_CAPACITY];
FrostBlockFn frost_ovl_block[FROST_EFFECT_CAPACITY];
#endif
#define FROST_WRAP_OVL(name,member,kernel,resetfn,type) static void name##_reset(FrostEffectState *s){resetfn(&s->member);} FROST_HOT FROST_LARGE_ONLY static float name##_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->member,x,p,type);}
#else
#define FROST_WRAP_OVL(name,member,kernel,resetfn,type) FROST_WRAP(name,member,kernel,resetfn)
#endif
FROST_WRAP_OVL(ts,drive,frost_ts_sample,frost_drive_reset,FROST_TS)
FROST_WRAP_OVL(bd2,drive,frost_bd2_sample,frost_drive_reset,FROST_BD2)
FROST_WRAP_OVL(klon,drive,frost_klon_sample,frost_drive_reset,FROST_KLON)
FROST_WRAP_OVL(bluesbreaker,drive,frost_bluesbreaker_sample,frost_drive_reset,FROST_BLUESBREAKER)
FROST_WRAP_OVL(ocd,drive,frost_ocd_sample,frost_drive_reset,FROST_OCD)
FROST_WRAP(ds1,drive,frost_ds1_sample,frost_drive_reset)
FROST_WRAP_OVL(rat,drive,frost_rat_sample,frost_drive_reset,FROST_RAT)
FROST_WRAP_OVL(distplus,drive,frost_distplus_sample,frost_drive_reset,FROST_DISTPLUS)
FROST_WRAP_OVL(dd3,dd3,frost_dd3_sample,frost_dd3_reset,FROST_DD3)
FROST_WRAP_OVL(dm2,dm2,frost_dm2_sample,frost_dm2_reset,FROST_DM2)
FROST_WRAP(rv6,reverb_model,frost_active_rv6_sample,frost_active_rv6_reset)
FROST_WRAP(spring,reverb_model,frost_active_spring_sample,frost_active_spring_reset)
FROST_WRAP_OVL(phase90,phase90,frost_phase90_sample,frost_phase90_reset,FROST_PHASE90)
FROST_WRAP(ce2,mod,frost_ce2_sample,frost_modstate_reset)
FROST_WRAP_OVL(mistress,mod,frost_mistress_sample,frost_modstate_reset,FROST_MISTRESS)
FROST_WRAP_OVL(m117,mod,frost_m117_sample,frost_modstate_reset,FROST_M117)
FROST_WRAP_OVL(univibe,univibe,frost_univibe_sample,frost_univibe_reset,FROST_UNIVIBE)
FROST_WRAP_OVL(vb2,mod,frost_vb2_sample,frost_modstate_reset,FROST_VB2)
FROST_WRAP_OVL(tr2,tr2,frost_tr2_sample,frost_tr2_reset,FROST_TR2)
FROST_WRAP_OVL(pog,octave,frost_octave_sample,frost_octave_reset,FROST_POG)
FROST_WRAP_OVL(drop,drop,frost_drop_sample,frost_drop_reset,FROST_DROP)
FROST_WRAP_OVL(dynacomp,dynacomp,frost_dynacomp_sample,frost_dynacomp_reset,FROST_DYNACOMP)
FROST_WRAP_OVL(compplus,compplus,frost_compplus_sample,frost_compplus_reset,FROST_COMPPLUS)
FROST_WRAP_OVL(ge9,ge9,frost_ge9_sample,frost_ge9_reset,FROST_GE9)
FROST_WRAP_OVL(ns2,ns2,frost_ns2_sample,frost_ns2_reset,FROST_NS2)
/* NAM. External wrappers (never static: boot-region rule).
 * Settled blocks use the block entry (no latency) via block_settled below. */
FROST_GAP_OR() void frost_nam_state_reset(FrostEffectState *s);
FROST_GAP_OR() void frost_nam_state_reset(FrostEffectState *s){frost_nam_reset(&s->nam);}
FROST_HOT FROST_LARGE_ONLY float frost_nam_state_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_HOT FROST_LARGE_ONLY float frost_nam_state_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->nam,x,p,FROST_NAM);}
#else
FROST_HOT FROST_LARGE_ONLY float frost_nam_state_sample(FrostEffectState *s,float x,const float *p){return frost_nam_sample(&s->nam,x,p);}
#endif
FROST_XCODE void frost_new_ns1x_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_ns1x_reset(FrostEffectState *s){frost_ns1x_reset(&s->ns1x);}
FROST_LARGE_ONLY float frost_new_ns1x_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_ns1x_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->ns1x,x,p,FROST_NS1X);
#else
return frost_ns1x_sample(&s->ns1x,x,p);
#endif
}
FROST_XCODE void frost_new_multiband_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_multiband_reset(FrostEffectState *s){frost_multiband_reset(&s->multiband);}
FROST_LARGE_ONLY float frost_new_multiband_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_multiband_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->multiband,x,p,FROST_MULTIBAND);
#else
return frost_multiband_sample(&s->multiband,x,p);
#endif
}
FROST_XCODE void frost_new_hlpf_reset(FrostEffectState *s);   /* merged HPF+LPF */
FROST_XCODE void frost_new_hlpf_reset(FrostEffectState *s){frost_hlpf_reset(&s->hlpf);}
FROST_LARGE_ONLY float frost_new_hlpf_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_hlpf_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->hlpf,x,p,FROST_HLPF);
#else
return frost_hlpf_sample(&s->hlpf,x,p);
#endif
}
FROST_XCODE void frost_new_lowpass_reset(FrostEffectState *s);   /* deprecated: merged into HLPF, passthrough */
FROST_XCODE void frost_new_lowpass_reset(FrostEffectState *s){(void)s;}
FROST_XCODE float frost_new_lowpass_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_new_lowpass_sample(FrostEffectState *s,float x,const float *p){(void)s;(void)p;return x;}
FROST_XCODE void frost_new_autowah_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_autowah_reset(FrostEffectState *s){frost_autowah_reset(&s->autowah);}
FROST_LARGE_ONLY float frost_new_autowah_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_autowah_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->autowah,x,p,FROST_AUTOWAH);
#else
return frost_autowah_sample(&s->autowah,x,p);
#endif
}
FROST_XCODE void frost_new_treble_boost_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_treble_boost_reset(FrostEffectState *s){frost_treble_boost_reset(&s->treble_boost);}
FROST_LARGE_ONLY float frost_new_treble_boost_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_treble_boost_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->treble_boost,x,p,FROST_TREBLE_BOOST);
#else
return frost_treble_boost_sample(&s->treble_boost,x,p);
#endif
}
/* 32l: effects/extras. Wrappers run from dsp-data flash (no LARGE/VARS cost); the block
 * and settled paths call the loaded overlay copy directly. */
FROST_XCODE void frost_x_rotary_reset(FrostEffectState *s);
FROST_XCODE void frost_x_rotary_reset(FrostEffectState *s){frost_rotary_reset(&s->rotary);}
FROST_XCODE float frost_x_rotary_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_rotary_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->rotary,x,p,FROST_ROTARY);
#else
return frost_rotary_sample(&s->rotary,x,p);
#endif
}
FROST_XCODE void frost_x_ringmod_reset(FrostEffectState *s);
FROST_XCODE void frost_x_ringmod_reset(FrostEffectState *s){frost_ringmod_reset(&s->ringmod);}
FROST_XCODE float frost_x_ringmod_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_ringmod_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->ringmod,x,p,FROST_RINGMOD);
#else
return frost_ringmod_sample(&s->ringmod,x,p);
#endif
}
FROST_XCODE void frost_x_crusher_reset(FrostEffectState *s);
FROST_XCODE void frost_x_crusher_reset(FrostEffectState *s){frost_crusher_reset(&s->crusher);}
FROST_XCODE float frost_x_crusher_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_crusher_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->crusher,x,p,FROST_CRUSHER);
#else
return frost_crusher_sample(&s->crusher,x,p);
#endif
}
FROST_XCODE void frost_x_harmtrem_reset(FrostEffectState *s);
FROST_XCODE void frost_x_harmtrem_reset(FrostEffectState *s){frost_harmtrem_reset(&s->harmtrem);}
FROST_XCODE float frost_x_harmtrem_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_harmtrem_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->harmtrem,x,p,FROST_HARMTREM);
#else
return frost_harmtrem_sample(&s->harmtrem,x,p);
#endif
}
FROST_XCODE void frost_x_muff_reset(FrostEffectState *s);
FROST_XCODE void frost_x_muff_reset(FrostEffectState *s){frost_muff_reset(&s->muff);}
FROST_XCODE float frost_x_muff_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_muff_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->muff,x,p,FROST_MUFF);
#else
return frost_muff_sample(&s->muff,x,p);
#endif
}
FROST_XCODE void frost_x_boost_reset(FrostEffectState *s);   /* deprecated: merged into GAIN, passthrough */
FROST_XCODE void frost_x_boost_reset(FrostEffectState *s){(void)s;}
FROST_XCODE float frost_x_boost_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_boost_sample(FrostEffectState *s,float x,const float *p){(void)s;(void)p;return x;}
FROST_XCODE void frost_x_swell_reset(FrostEffectState *s);
FROST_XCODE void frost_x_swell_reset(FrostEffectState *s){frost_swell_reset(&s->swell);}
FROST_XCODE float frost_x_swell_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_swell_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->swell,x,p,FROST_SWELL);
#else
return frost_swell_sample(&s->swell,x,p);
#endif
}
/* beta.14 stereo side signal (engine/stereo.h). */
#if defined(__arm__) && defined(GP5_FIRMWARE)
float *frost_side;                       /* set by fw_process every block */
#else
static float frost_side_host[FROST_SIDE_BLOCK];
float *frost_side=frost_side_host;
#endif
unsigned frost_side_pos,frost_side_used,frost_stereo_output,frost_side_route_ok=1u,frost_side_slot=255u;   /* >= FROST_SLOTS: no stereo block */
/* beta.14: SL-100 lead head, own overlay module (the seven amp heads stay as they are). */
FROST_XCODE void frost_x_sl100_reset(FrostEffectState *s);
FROST_XCODE void frost_x_sl100_reset(FrostEffectState *s){frost_sl100_reset(&s->sl100);}
FROST_XCODE float frost_x_sl100_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_sl100_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->sl100,x,p,FROST_SL100);
#else
return frost_sl100_sample(&s->sl100,x,p);
#endif
}
/* effects/drives2: SD-1, MT-2, HM-2, FZ-2 styles; one overlay module each,
 * shared per-slot state (FrostDrive2), same wrapper pattern as the extras. */
#ifdef FROST_OVERLAYS
#define FROST_DRIVE2_WRAP(name,kernel,type) FROST_XCODE void frost_x_##name##_reset(FrostEffectState *s);FROST_XCODE void frost_x_##name##_reset(FrostEffectState *s){frost_drive2_reset(&s->drive2);} FROST_XCODE float frost_x_##name##_sample(FrostEffectState *s,float x,const float *p);FROST_XCODE float frost_x_##name##_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->drive2,x,p,type);}
#else
#define FROST_DRIVE2_WRAP(name,kernel,type) FROST_XCODE void frost_x_##name##_reset(FrostEffectState *s);FROST_XCODE void frost_x_##name##_reset(FrostEffectState *s){frost_drive2_reset(&s->drive2);} FROST_XCODE float frost_x_##name##_sample(FrostEffectState *s,float x,const float *p);FROST_XCODE float frost_x_##name##_sample(FrostEffectState *s,float x,const float *p){return kernel(&s->drive2,x,p);}
#endif
FROST_DRIVE2_WRAP(sd1,frost_sd1_sample,FROST_SD1)
FROST_DRIVE2_WRAP(mt2,frost_mt2_sample,FROST_MT2)
FROST_DRIVE2_WRAP(hm2,frost_hm2_sample,FROST_HM2)
FROST_DRIVE2_WRAP(fz2,frost_fz2_sample,FROST_FZ2)
#undef FROST_DRIVE2_WRAP
/* effects/bass: its own overlay module, the drives2 wrapper pattern. */
FROST_XCODE void frost_x_bass_reset(FrostEffectState *s);
FROST_XCODE void frost_x_bass_reset(FrostEffectState *s){frost_bass_reset(&s->bass);}
FROST_XCODE float frost_x_bass_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_bass_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->bass,x,p,FROST_BASS);}
#else
FROST_XCODE float frost_x_bass_sample(FrostEffectState *s,float x,const float *p){return frost_bass_sample(&s->bass,x,p);}
#endif
/* effects/wah: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_wah_reset(FrostEffectState *s);
FROST_XCODE void frost_x_wah_reset(FrostEffectState *s){frost_wah_reset(&s->wah);}
FROST_XCODE float frost_x_wah_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_wah_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->wah,x,p,FROST_WAH);}
#else
FROST_XCODE float frost_x_wah_sample(FrostEffectState *s,float x,const float *p){return frost_wah_sample(&s->wah,x,p);}
#endif
/* effects/shimmer: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_shimmer_reset(FrostEffectState *s);
FROST_XCODE void frost_x_shimmer_reset(FrostEffectState *s){frost_shimmer_reset(&s->shimmer);}
FROST_XCODE float frost_x_shimmer_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_shimmer_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->shimmer,x,p,FROST_SHIMMER);}
#else
FROST_XCODE float frost_x_shimmer_sample(FrostEffectState *s,float x,const float *p){return frost_shimmer_sample(&s->shimmer,x,p);}
#endif
/* effects/tape_sat: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_tapesat_reset(FrostEffectState *s);
FROST_XCODE void frost_x_tapesat_reset(FrostEffectState *s){frost_tapesat_reset(&s->tapesat);}
FROST_XCODE float frost_x_tapesat_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_tapesat_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->tapesat,x,p,FROST_TAPESAT);}
#else
FROST_XCODE float frost_x_tapesat_sample(FrostEffectState *s,float x,const float *p){return frost_tapesat_sample(&s->tapesat,x,p);}
#endif
/* effects/freeze: its own overlay module, the same wrapper pattern; the rings are the delay workspace. */
FROST_XCODE void frost_x_freeze_reset(FrostEffectState *s);
FROST_XCODE void frost_x_freeze_reset(FrostEffectState *s){frost_freeze_reset(&s->freeze);}
FROST_XCODE float frost_x_freeze_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_freeze_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->freeze,x,p,FROST_FREEZE);}
#else
FROST_XCODE float frost_x_freeze_sample(FrostEffectState *s,float x,const float *p){return frost_freeze_sample(&s->freeze,x,p);}
#endif
/* effects/reverse: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_reverse_reset(FrostEffectState *s);
FROST_XCODE void frost_x_reverse_reset(FrostEffectState *s){frost_reverse_reset(&s->reverse);}
FROST_XCODE float frost_x_reverse_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_reverse_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->reverse,x,p,FROST_REVERSE);}
#else
FROST_XCODE float frost_x_reverse_sample(FrostEffectState *s,float x,const float *p){return frost_reverse_sample(&s->reverse,x,p);}
#endif
/* effects/dualecho: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_dualecho_reset(FrostEffectState *s);
FROST_XCODE void frost_x_dualecho_reset(FrostEffectState *s){frost_dualecho_reset(&s->dualecho);}
FROST_XCODE float frost_x_dualecho_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_dualecho_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->dualecho,x,p,FROST_DUALECHO);}
#else
FROST_XCODE float frost_x_dualecho_sample(FrostEffectState *s,float x,const float *p){return frost_dualecho_sample(&s->dualecho,x,p);}
#endif
/* effects/octavia: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_octavia_reset(FrostEffectState *s);
FROST_XCODE void frost_x_octavia_reset(FrostEffectState *s){frost_octavia_reset(&s->octavia);}
FROST_XCODE float frost_x_octavia_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_octavia_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->octavia,x,p,FROST_OCTAVIA);}
#else
FROST_XCODE float frost_x_octavia_sample(FrostEffectState *s,float x,const float *p){return frost_octavia_sample(&s->octavia,x,p);}
#endif
/* effects/slicer: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_slicer_reset(FrostEffectState *s);
FROST_XCODE void frost_x_slicer_reset(FrostEffectState *s){frost_slicer_reset(&s->slicer);}
FROST_XCODE float frost_x_slicer_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_slicer_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->slicer,x,p,FROST_SLICER);}
#else
FROST_XCODE float frost_x_slicer_sample(FrostEffectState *s,float x,const float *p){return frost_slicer_sample(&s->slicer,x,p);}
#endif
/* effects/opto: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_opto_reset(FrostEffectState *s);
FROST_XCODE void frost_x_opto_reset(FrostEffectState *s){frost_opto_reset(&s->opto);}
FROST_XCODE float frost_x_opto_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_opto_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->opto,x,p,FROST_OPTO);}
#else
FROST_XCODE float frost_x_opto_sample(FrostEffectState *s,float x,const float *p){return frost_opto_sample(&s->opto,x,p);}
#endif
/* effects/bassamp: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_bassamp_reset(FrostEffectState *s);
FROST_XCODE void frost_x_bassamp_reset(FrostEffectState *s){frost_bassamp_reset(&s->bassamp);}
FROST_XCODE float frost_x_bassamp_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_bassamp_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->bassamp,x,p,FROST_BASSAMP);}
#else
FROST_XCODE float frost_x_bassamp_sample(FrostEffectState *s,float x,const float *p){return frost_bassamp_sample(&s->bassamp,x,p);}
#endif
/* effects/suboct: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_suboct_reset(FrostEffectState *s);
FROST_XCODE void frost_x_suboct_reset(FrostEffectState *s){frost_suboct_reset(&s->suboct);}
FROST_XCODE float frost_x_suboct_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_suboct_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->suboct,x,p,FROST_SUBOCT);}
#else
FROST_XCODE float frost_x_suboct_sample(FrostEffectState *s,float x,const float *p){return frost_suboct_sample(&s->suboct,x,p);}
#endif
/* effects/basswah: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_basswah_reset(FrostEffectState *s);
FROST_XCODE void frost_x_basswah_reset(FrostEffectState *s){frost_basswah_reset(&s->basswah);}
FROST_XCODE float frost_x_basswah_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_basswah_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->basswah,x,p,FROST_BASSWAH);}
#else
FROST_XCODE float frost_x_basswah_sample(FrostEffectState *s,float x,const float *p){return frost_basswah_sample(&s->basswah,x,p);}
#endif
/* effects/timmy: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_timmy_reset(FrostEffectState *s);
FROST_XCODE void frost_x_timmy_reset(FrostEffectState *s){frost_timmy_reset(&s->timmy);}
FROST_XCODE float frost_x_timmy_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_timmy_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->timmy,x,p,FROST_TIMMY);}
#else
FROST_XCODE float frost_x_timmy_sample(FrostEffectState *s,float x,const float *p){return frost_timmy_sample(&s->timmy,x,p);}
#endif
/* effects/voice: DEESS and EXCITER, each with its own overlay module since 2026-12-17 (they shared one before), the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_deess_reset(FrostEffectState *s);
FROST_XCODE void frost_x_deess_reset(FrostEffectState *s){frost_deess_reset(&s->deess);}
FROST_XCODE float frost_x_deess_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_deess_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->deess,x,p,FROST_DEESS);}
#else
FROST_XCODE float frost_x_deess_sample(FrostEffectState *s,float x,const float *p){return frost_deess_sample(&s->deess,x,p);}
#endif
FROST_XCODE void frost_x_exciter_reset(FrostEffectState *s);
FROST_XCODE void frost_x_exciter_reset(FrostEffectState *s){frost_exciter_reset(&s->exciter);}
FROST_XCODE float frost_x_exciter_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_exciter_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->exciter,x,p,FROST_EXCITER);}
#else
FROST_XCODE float frost_x_exciter_sample(FrostEffectState *s,float x,const float *p){return frost_exciter_sample(&s->exciter,x,p);}
#endif
/* effects/stutter: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_stutter_reset(FrostEffectState *s);
FROST_XCODE void frost_x_stutter_reset(FrostEffectState *s){frost_stutter_reset(&s->stutter);}
FROST_XCODE float frost_x_stutter_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_stutter_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->stutter,x,p,FROST_STUTTER);}
#else
FROST_XCODE float frost_x_stutter_sample(FrostEffectState *s,float x,const float *p){return frost_stutter_sample(&s->stutter,x,p);}
#endif
/* effects/tapestop: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_tapestop_reset(FrostEffectState *s);
FROST_XCODE void frost_x_tapestop_reset(FrostEffectState *s){frost_tapestop_reset(&s->tapestop);}
FROST_XCODE float frost_x_tapestop_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_tapestop_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->tapestop,x,p,FROST_TAPESTOP);}
#else
FROST_XCODE float frost_x_tapestop_sample(FrostEffectState *s,float x,const float *p){return frost_tapestop_sample(&s->tapestop,x,p);}
#endif
/* effects/glitch: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_glitch_reset(FrostEffectState *s);
FROST_XCODE void frost_x_glitch_reset(FrostEffectState *s){frost_glitch_reset(&s->glitch);}
FROST_XCODE float frost_x_glitch_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_glitch_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->glitch,x,p,FROST_GLITCH);}
#else
FROST_XCODE float frost_x_glitch_sample(FrostEffectState *s,float x,const float *p){return frost_glitch_sample(&s->glitch,x,p);}
#endif
/* effects/fracture and effects/autopan (Airwindows ports): each its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_fracture_reset(FrostEffectState *s);
FROST_XCODE void frost_x_fracture_reset(FrostEffectState *s){frost_fracture_reset(&s->fracture);}
FROST_XCODE float frost_x_fracture_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_fracture_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->fracture,x,p,FROST_FRACTURE);}
#else
FROST_XCODE float frost_x_fracture_sample(FrostEffectState *s,float x,const float *p){return frost_fracture_sample(&s->fracture,x,p);}
#endif
FROST_XCODE void frost_x_autopan_reset(FrostEffectState *s);
FROST_XCODE void frost_x_autopan_reset(FrostEffectState *s){frost_autopan_reset(&s->autopan);}
FROST_XCODE float frost_x_autopan_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_autopan_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->autopan,x,p,FROST_AUTOPAN);}
#else
FROST_XCODE float frost_x_autopan_sample(FrostEffectState *s,float x,const float *p){return frost_autopan_sample(&s->autopan,x,p);}
#endif
/* effects/pitchdly (Airwindows PitchDelay port): its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_pitchdly_reset(FrostEffectState *s);
FROST_XCODE void frost_x_pitchdly_reset(FrostEffectState *s){frost_pitchdly_reset(&s->pitchdly);}
FROST_XCODE float frost_x_pitchdly_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_pitchdly_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->pitchdly,x,p,FROST_PITCHDLY);}
#else
FROST_XCODE float frost_x_pitchdly_sample(FrostEffectState *s,float x,const float *p){return frost_pitchdly_sample(&s->pitchdly,x,p);}
#endif
/* effects/ricochet: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_ricochet_reset(FrostEffectState *s);
FROST_XCODE void frost_x_ricochet_reset(FrostEffectState *s){frost_ricochet_reset(&s->ricochet);}
FROST_XCODE float frost_x_ricochet_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_ricochet_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->ricochet,x,p,FROST_RICOCHET);}
#else
FROST_XCODE float frost_x_ricochet_sample(FrostEffectState *s,float x,const float *p){return frost_ricochet_sample(&s->ricochet,x,p);}
#endif
/* effects/filtramp: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_filtramp_reset(FrostEffectState *s);
FROST_XCODE void frost_x_filtramp_reset(FrostEffectState *s){frost_filtramp_reset(&s->filtramp);}
FROST_XCODE float frost_x_filtramp_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_filtramp_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->filtramp,x,p,FROST_FILTRAMP);}
#else
FROST_XCODE float frost_x_filtramp_sample(FrostEffectState *s,float x,const float *p){return frost_filtramp_sample(&s->filtramp,x,p);}
#endif
/* effects/havoc: its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_havoc_reset(FrostEffectState *s);
FROST_XCODE void frost_x_havoc_reset(FrostEffectState *s){frost_havoc_reset(&s->havoc);}
FROST_XCODE float frost_x_havoc_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_havoc_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->havoc,x,p,FROST_HAVOC);}
#else
FROST_XCODE float frost_x_havoc_sample(FrostEffectState *s,float x,const float *p){return frost_havoc_sample(&s->havoc,x,p);}
#endif
/* effects/freqout: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_freqout_reset(FrostEffectState *s);
FROST_XCODE void frost_x_freqout_reset(FrostEffectState *s){frost_freqout_reset(&s->freqout);}
FROST_XCODE float frost_x_freqout_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_freqout_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->freqout,x,p,FROST_FREQOUT);}
#else
FROST_XCODE float frost_x_freqout_sample(FrostEffectState *s,float x,const float *p){return frost_freqout_sample(&s->freqout,x,p);}
#endif
/* effects/point (Airwindows port): its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_point_reset(FrostEffectState *s);
FROST_XCODE void frost_x_point_reset(FrostEffectState *s){frost_point_reset(&s->point);}
FROST_XCODE float frost_x_point_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_point_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->point,x,p,FROST_POINT);}
#else
FROST_XCODE float frost_x_point_sample(FrostEffectState *s,float x,const float *p){return frost_point_sample(&s->point,x,p);}
#endif
/* effects/gatelope (Airwindows port): its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_gatelope_reset(FrostEffectState *s);
FROST_XCODE void frost_x_gatelope_reset(FrostEffectState *s){frost_gatelope_reset(&s->gatelope);}
FROST_XCODE float frost_x_gatelope_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_gatelope_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->gatelope,x,p,FROST_GATELOPE);}
#else
FROST_XCODE float frost_x_gatelope_sample(FrostEffectState *s,float x,const float *p){return frost_gatelope_sample(&s->gatelope,x,p);}
#endif
/* effects/powersag (Airwindows port): its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_powersag_reset(FrostEffectState *s);
FROST_XCODE void frost_x_powersag_reset(FrostEffectState *s){frost_powersag_reset(&s->powersag);}
FROST_XCODE float frost_x_powersag_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_powersag_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->powersag,x,p,FROST_POWERSAG);}
#else
FROST_XCODE float frost_x_powersag_sample(FrostEffectState *s,float x,const float *p){return frost_powersag_sample(&s->powersag,x,p);}
#endif
/* effects/bassdrv (Airwindows BassDrive port): its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_bassdrv_reset(FrostEffectState *s);
FROST_XCODE void frost_x_bassdrv_reset(FrostEffectState *s){frost_bassdrv_reset(&s->bassdrv);}
FROST_XCODE float frost_x_bassdrv_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_bassdrv_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->bassdrv,x,p,FROST_BASSDRV);}
#else
FROST_XCODE float frost_x_bassdrv_sample(FrostEffectState *s,float x,const float *p){return frost_bassdrv_sample(&s->bassdrv,x,p);}
#endif
/* effects/nasty (Airwindows port): its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_nasty_reset(FrostEffectState *s);
FROST_XCODE void frost_x_nasty_reset(FrostEffectState *s){frost_nasty_reset(&s->nasty);}
FROST_XCODE float frost_x_nasty_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_nasty_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->nasty,x,p,FROST_NASTY);}
#else
FROST_XCODE float frost_x_nasty_sample(FrostEffectState *s,float x,const float *p){return frost_nasty_sample(&s->nasty,x,p);}
#endif
/* effects/ensemble (Airwindows port): its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_ensemble_reset(FrostEffectState *s);
FROST_XCODE void frost_x_ensemble_reset(FrostEffectState *s){frost_ensemble_reset(&s->ensemble);}
FROST_XCODE float frost_x_ensemble_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_ensemble_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->ensemble,x,p,FROST_ENSEMBLE);}
#else
FROST_XCODE float frost_x_ensemble_sample(FrostEffectState *s,float x,const float *p){return frost_ensemble_sample(&s->ensemble,x,p);}
#endif
/* effects/flutter (Airwindows port): its own overlay module, the same wrapper pattern. */
FROST_XCODE void frost_x_flutter_reset(FrostEffectState *s);
FROST_XCODE void frost_x_flutter_reset(FrostEffectState *s){frost_flutter_reset(&s->flutter);}
FROST_XCODE float frost_x_flutter_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_flutter_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->flutter,x,p,FROST_FLUTTER);}
#else
FROST_XCODE float frost_x_flutter_sample(FrostEffectState *s,float x,const float *p){return frost_flutter_sample(&s->flutter,x,p);}
#endif
/* effects/formant: its own overlay module (2026-12-16; it lived in FILTRAMP's until the module table grew), the same wrapper pattern. */
FROST_XCODE void frost_x_formant_reset(FrostEffectState *s);
FROST_XCODE void frost_x_formant_reset(FrostEffectState *s){frost_formant_reset(&s->formant);}
FROST_XCODE float frost_x_formant_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_formant_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->formant,x,p,FROST_FORMANT);}
#else
FROST_XCODE float frost_x_formant_sample(FrostEffectState *s,float x,const float *p){return frost_formant_sample(&s->formant,x,p);}
#endif
/* effects/antdly (ANT DELAY): its own overlay module, the same wrapper pattern; the ring is the delay workspace's tail. */
FROST_XCODE void frost_x_antdly_reset(FrostEffectState *s);
FROST_XCODE void frost_x_antdly_reset(FrostEffectState *s){frost_antdly_reset(&s->antdly);}
FROST_XCODE float frost_x_antdly_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_antdly_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->antdly,x,p,FROST_ANTDLY);}
#else
FROST_XCODE float frost_x_antdly_sample(FrostEffectState *s,float x,const float *p){return frost_antdly_sample(&s->antdly,x,p);}
#endif
/* effects/steps: its own overlay module, the same wrapper pattern; no workspace. */
FROST_XCODE void frost_x_steps_reset(FrostEffectState *s);
FROST_XCODE void frost_x_steps_reset(FrostEffectState *s){frost_steps_reset(&s->steps);}
FROST_XCODE float frost_x_steps_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_steps_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->steps,x,p,FROST_STEPS);}
#else
FROST_XCODE float frost_x_steps_sample(FrostEffectState *s,float x,const float *p){return frost_steps_sample(&s->steps,x,p);}
#endif
/* effects/synth: its own overlay module, the same wrapper pattern; no workspace. */
FROST_XCODE void frost_x_synth_reset(FrostEffectState *s);
FROST_XCODE void frost_x_synth_reset(FrostEffectState *s){frost_synth_reset(&s->synth);}
FROST_XCODE float frost_x_synth_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_synth_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->synth,x,p,FROST_SYNTH);}
#else
FROST_XCODE float frost_x_synth_sample(FrostEffectState *s,float x,const float *p){return frost_synth_sample(&s->synth,x,p);}
#endif
/* effects/whammy: its own overlay module, the same wrapper pattern; the history is the modulation workspace. */
FROST_XCODE void frost_x_whammy_reset(FrostEffectState *s);
FROST_XCODE void frost_x_whammy_reset(FrostEffectState *s){frost_whammy_reset(&s->whammy);}
FROST_XCODE float frost_x_whammy_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_whammy_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->whammy,x,p,FROST_WHAMMY);}
#else
FROST_XCODE float frost_x_whammy_sample(FrostEffectState *s,float x,const float *p){return frost_whammy_sample(&s->whammy,x,p);}
#endif
/* effects/grain: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_grain_reset(FrostEffectState *s);
FROST_XCODE void frost_x_grain_reset(FrostEffectState *s){frost_grain_reset(&s->grain);}
FROST_XCODE float frost_x_grain_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_grain_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->grain,x,p,FROST_GRAIN);}
#else
FROST_XCODE float frost_x_grain_sample(FrostEffectState *s,float x,const float *p){return frost_grain_sample(&s->grain,x,p);}
#endif
/* effects/pad: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_pad_reset(FrostEffectState *s);
FROST_XCODE void frost_x_pad_reset(FrostEffectState *s){frost_pad_reset(&s->pad);}
FROST_XCODE float frost_x_pad_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_pad_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->pad,x,p,FROST_PAD);}
#else
FROST_XCODE float frost_x_pad_sample(FrostEffectState *s,float x,const float *p){return frost_pad_sample(&s->pad,x,p);}
#endif
/* effects/harmny: its own overlay module, the same wrapper pattern; the history is the modulation workspace. */
FROST_XCODE void frost_x_harmny_reset(FrostEffectState *s);
FROST_XCODE void frost_x_harmny_reset(FrostEffectState *s){frost_harmny_reset(&s->harmny);}
FROST_XCODE float frost_x_harmny_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_harmny_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->harmny,x,p,FROST_HARMNY);}
#else
FROST_XCODE float frost_x_harmny_sample(FrostEffectState *s,float x,const float *p){return frost_harmny_sample(&s->harmny,x,p);}
#endif
/* effects/basseq: its own overlay module, the same wrapper pattern; no workspace. */
FROST_XCODE void frost_x_basseq_reset(FrostEffectState *s);
FROST_XCODE void frost_x_basseq_reset(FrostEffectState *s){frost_basseq_reset(&s->basseq);}
FROST_XCODE float frost_x_basseq_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_basseq_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->basseq,x,p,FROST_BASSEQ);}
#else
FROST_XCODE float frost_x_basseq_sample(FrostEffectState *s,float x,const float *p){return frost_basseq_sample(&s->basseq,x,p);}
#endif
/* effects/lofi: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_lofi_reset(FrostEffectState *s);
FROST_XCODE void frost_x_lofi_reset(FrostEffectState *s){frost_lofi_reset(&s->lofi);}
FROST_XCODE float frost_x_lofi_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_lofi_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->lofi,x,p,FROST_LOFI);}
#else
FROST_XCODE float frost_x_lofi_sample(FrostEffectState *s,float x,const float *p){return frost_lofi_sample(&s->lofi,x,p);}
#endif
/* effects/verbity2: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_verbity2_reset(FrostEffectState *s);
FROST_XCODE void frost_x_verbity2_reset(FrostEffectState *s){frost_verbity2_reset(&s->verbity2);}
FROST_XCODE float frost_x_verbity2_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_verbity2_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->verbity2,x,p,FROST_VERBITY2);}
#else
FROST_XCODE float frost_x_verbity2_sample(FrostEffectState *s,float x,const float *p){return frost_verbity2_sample(&s->verbity2,x,p);}
#endif
/* effects/duckverb: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_duckverb_reset(FrostEffectState *s);
FROST_XCODE void frost_x_duckverb_reset(FrostEffectState *s){frost_duckverb_reset(&s->duckverb);}
FROST_XCODE float frost_x_duckverb_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_duckverb_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->duckverb,x,p,FROST_DUCKVERB);}
#else
FROST_XCODE float frost_x_duckverb_sample(FrostEffectState *s,float x,const float *p){return frost_duckverb_sample(&s->duckverb,x,p);}
#endif
/* effects/clearcoat: its own overlay module, the same wrapper pattern; the ring is the delay workspace. */
FROST_XCODE void frost_x_clearcoat_reset(FrostEffectState *s);
FROST_XCODE void frost_x_clearcoat_reset(FrostEffectState *s){frost_clearcoat_reset(&s->clearcoat);}
FROST_XCODE float frost_x_clearcoat_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_clearcoat_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->clearcoat,x,p,FROST_CLEARCOAT);}
#else
FROST_XCODE float frost_x_clearcoat_sample(FrostEffectState *s,float x,const float *p){return frost_clearcoat_sample(&s->clearcoat,x,p);}
#endif
/* effects/clipper: its own overlay module, the same wrapper pattern (no workspace). */
FROST_XCODE void frost_x_clipper_reset(FrostEffectState *s);
FROST_XCODE void frost_x_clipper_reset(FrostEffectState *s){frost_clipper_reset(&s->clipper);}
FROST_XCODE float frost_x_clipper_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_clipper_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->clipper,x,p,FROST_CLIPPER);}
#else
FROST_XCODE float frost_x_clipper_sample(FrostEffectState *s,float x,const float *p){return frost_clipper_sample(&s->clipper,x,p);}
#endif
/* effects/linesel: what the OFF (or fading) selectors took out of the chain in this block. No
 * history to reset (a route commit may come before the output stage has collected the block). */
/* 2026-12-20: the ring owner beside a tail delay, set by frost_ring_bind (engine/chain.h); zero: none. */
const unsigned *frost_ring_owner FROST_RAM_TAIL_APPEND;
int16_t *frost_duckverb_rev;   /* 2026-12-20 (option 2): effects/duckverb/duckverb.h */
float frost_line_tap[FROST_SIDE_BLOCK] FROST_RAM_TAIL_APPEND;
unsigned frost_line_used FROST_RAM_TAIL_APPEND;
const float *frost_chain_dry FROST_RAM_TAIL_APPEND;
FROST_XCODE_TAIL_APPEND void frost_x_linesel_reset(FrostEffectState *s);
FROST_XCODE_TAIL_APPEND void frost_x_linesel_reset(FrostEffectState *s){(void)s;}
FROST_XCODE_TAIL_APPEND float frost_x_linesel_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE_TAIL_APPEND float frost_x_linesel_sample(FrostEffectState *s,float x,const float *p){(void)s;return frost_linesel_sample(x,p);}
/* effects/rainsel: no state either; the block itself is frost_rainsel_process below. */
FROST_XCODE_TAIL_APPEND float frost_x_rainsel_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE_TAIL_APPEND float frost_x_rainsel_sample(FrostEffectState *s,float x,const float *p){(void)s;return frost_rainsel_sample(x,p);}
#define frost_x_rainsel_reset frost_x_linesel_reset
/* effects/split: path A in this block. Outside fw_process there is no clean guitar: the block passes its input. */
FrostSplit frost_split FROST_RAM_TAIL_APPEND;
FROST_XCODE_TAIL_APPEND float frost_x_split_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE_TAIL_APPEND float frost_x_split_sample(FrostEffectState *s,float x,const float *p){(void)s;(void)p;return x;}
#define frost_x_split_reset frost_x_linesel_reset
/* effects/doubler: its own overlay module; the ring is the modulation workspace (set like the modulators'). */
FROST_XCODE void frost_x_doubler_reset(FrostEffectState *s);
FROST_XCODE void frost_x_doubler_reset(FrostEffectState *s){frost_doubler_reset(&s->doubler);}
FROST_XCODE float frost_x_doubler_sample(FrostEffectState *s,float x,const float *p);
#ifdef FROST_OVERLAYS
FROST_XCODE float frost_x_doubler_sample(FrostEffectState *s,float x,const float *p){return frost_ovl_call(&s->doubler,x,p,FROST_DOUBLER);}
#else
FROST_XCODE float frost_x_doubler_sample(FrostEffectState *s,float x,const float *p){return frost_doubler_sample(&s->doubler,x,p);}
#endif
/* beta.14: PING ping-pong delay (stereo), same wrapper pattern as the extras. */
FROST_XCODE void frost_x_pingpong_reset(FrostEffectState *s);
FROST_XCODE void frost_x_pingpong_reset(FrostEffectState *s){frost_pingpong_reset(&s->pingpong);}
FROST_XCODE float frost_x_pingpong_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_pingpong_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->pingpong,x,p,FROST_PINGPONG);
#else
return frost_pingpong_sample(&s->pingpong,x,p);
#endif
}
/* beta.14: CALI 5-BAND EQ, same dsp-data-flash wrapper pattern as the 32l extras. */
FROST_XCODE void frost_x_cali_eq_reset(FrostEffectState *s);
FROST_XCODE void frost_x_cali_eq_reset(FrostEffectState *s){frost_cali_eq_reset(&s->cali_eq);}
FROST_XCODE float frost_x_cali_eq_sample(FrostEffectState *s,float x,const float *p);
FROST_XCODE float frost_x_cali_eq_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->cali_eq,x,p,FROST_CALI_EQ);
#else
return frost_cali_eq_sample(&s->cali_eq,x,p);
#endif
}
FROST_XCODE void frost_new_foxx_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_foxx_reset(FrostEffectState *s){frost_foxx_reset(&s->foxx);}
FROST_LARGE_ONLY float frost_new_foxx_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_foxx_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->foxx,x,p,FROST_FOXX);
#else
return frost_foxx_sample(&s->foxx,x,p);
#endif
}
FROST_XCODE void frost_new_tape_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_tape_reset(FrostEffectState *s){frost_tape_reset(&s->tape);}
FROST_LARGE_ONLY float frost_new_tape_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_tape_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->tape,x,p,FROST_TAPE);
#else
return frost_tape_sample(&s->tape,x,p);
#endif
}
FROST_XCODE void frost_new_vintage_fuzz_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_vintage_fuzz_reset(FrostEffectState *s){frost_vintage_fuzz_reset(&s->vintage_fuzz);}
FROST_LARGE_ONLY float frost_new_vintage_fuzz_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_vintage_fuzz_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->vintage_fuzz,x,p,FROST_VINTAGE_FUZZ);
#else
return frost_vintage_fuzz_sample(&s->vintage_fuzz,x,p);
#endif
}
FROST_XCODE void frost_new_acoustic_reset(FrostEffectState *s);   /* 32c: cold, flash */
FROST_XCODE void frost_new_acoustic_reset(FrostEffectState *s){frost_acoustic_reset(&s->acoustic);}
FROST_LARGE_ONLY float frost_new_acoustic_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_new_acoustic_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->acoustic,x,p,FROST_ACOUSTIC);
#else
return frost_acoustic_sample(&s->acoustic,x,p);
#endif
}
#undef FROST_WRAP
#define FROST_AMP_RESET(name,voice) FROST_LARGE_ONLY void name(FrostEffectState *s); FROST_LARGE_ONLY void name(FrostEffectState *s){frost_amphead_reset(&s->amphead,voice);}
FROST_AMP_RESET(frost_deluxe_reset,0)
FROST_AMP_RESET(frost_twin_reset,1)
FROST_AMP_RESET(frost_ac30_reset,2)
FROST_AMP_RESET(frost_jc120_reset,3)
FROST_AMP_RESET(frost_jcm800_reset,4)
FROST_AMP_RESET(frost_rectifier_reset,5)
FROST_AMP_RESET(frost_5150_reset,6)
#undef FROST_AMP_RESET
FROST_LARGE_ONLY float frost_ampheads_sample(FrostEffectState *s,float x,const float *p);
FROST_LARGE_ONLY float frost_ampheads_sample(FrostEffectState *s,float x,const float *p){
#ifdef FROST_OVERLAYS
return frost_ovl_call(&s->amphead,x,p,s->amphead.voice>=4u?FROST_JCM800:FROST_DELUXE);   /* clean / lead modules */
#else
return frost_amphead_sample(&s->amphead,x,p);
#endif
}
/* DSP firmware: effect and parameter names belong to the controller's catalog
 * (engine/control_catalog.h); no DSP code reads them, so the DSP image leaves
 * the strings out (DSP code flash is nearly full). Host builds keep them. */
#if defined(__arm__) && defined(GP5_FIRMWARE)
#define FROST_DSP_NAME(s) 0
#define FROST_EFFECT_ENTRY(name,count,params,bytes,ws,reset,sample) {count,params,reset,sample}
#else
#define FROST_DSP_NAME(s) s
#define FROST_EFFECT_ENTRY(name,count,params,bytes,ws,reset,sample) {name,count,params,bytes,ws,reset,sample}
#endif
#define FROST_PARAMETER_DSP_NAMED(name,label,unit,lo,hi,step,initial,scale,dlo,dhi,dinitial) {FROST_DSP_NAME(name),dlo,dhi,dinitial,0u}
/* REVERB's QUALITY switch is stepped (like a library switch): same named
 * entry, with the STEPPED flag the plain macro never sets. */
#define FROST_PARAMETER_DSP_NAMED_STEPPED(name,label,unit,lo,hi,step,initial,scale,dlo,dhi,dinitial) {FROST_DSP_NAME(name),dlo,dhi,dinitial,FROST_PARAM_STEPPED}
#define FROST_LIB_DSP_NAMED(label,unit,lo,hi,step,initial,scale,flags,labels)     {FROST_DSP_NAME(label),(float)(lo)/(float)(scale),(float)(hi)/(float)(scale),(float)(initial)/(float)(scale),flags}
#define FROST_LIB_ENTRY(id,short_name,title,LIST,category,stem,bytes,ws)     FROST_EFFECT_ENTRY(short_name,FROST_LIB_COUNT(LIST),frost_params_##id,bytes,ws,stem##_reset,stem##_sample)

static const FrostParameter frost_params_gain[] FROST_XRODATA={FROST_GAIN_PARAMETERS(FROST_PARAMETER_DSP_NAMED)};
static const FrostParameter frost_params_gate[] FROST_XRODATA={FROST_GATE_PARAMETERS(FROST_PARAMETER_DSP_NAMED)};
static const FrostParameter frost_params_eq[] FROST_XRODATA={FROST_EQ_PARAMETERS(FROST_PARAMETER_DSP_NAMED)};
static const FrostParameter frost_params_ir[] FROST_XRODATA={FROST_IR_PARAMETERS(FROST_PARAMETER_DSP_NAMED)};
static const FrostParameter frost_params_overdrive[] FROST_XRODATA={FROST_OVERDRIVE_PARAMETERS(FROST_PARAMETER_DSP_NAMED)};
static const FrostParameter frost_params_delay[] FROST_XRODATA={FROST_DELAY_PARAMETERS(FROST_PARAMETER_DSP_NAMED)};
static const FrostParameter frost_params_chorus[] FROST_XRODATA={FROST_PARAM_CHORUS_RATE(FROST_PARAMETER_DSP_NAMED),FROST_PARAM_MOD_DEPTH(FROST_PARAMETER_DSP_NAMED),FROST_PARAM_CHORUS_MIX(FROST_PARAMETER_DSP_NAMED),FROST_PARAM_CHORUS_INSTR(FROST_PARAMETER_DSP_NAMED_STEPPED)};
static const FrostParameter frost_params_flanger[] FROST_XRODATA={FROST_FLANGER_PARAMETERS(FROST_PARAMETER_DSP_NAMED)};
static const FrostParameter frost_params_reverb[] FROST_XRODATA={FROST_PARAM_REVERB_DECAY(FROST_PARAMETER_DSP_NAMED),FROST_PARAM_REVERB_DAMP(FROST_PARAMETER_DSP_NAMED),FROST_PARAM_REVERB_MIX(FROST_PARAMETER_DSP_NAMED),FROST_PARAM_REVERB_QUALITY(FROST_PARAMETER_DSP_NAMED_STEPPED)};
#define FROST_LIB_PARAMS(id,short_name,title,LIST,category) static const FrostParameter frost_params_##id[] FROST_XRODATA={LIST(FROST_LIB_DSP_NAMED)};
FROST_LIBRARY_MODELS(FROST_LIB_PARAMS)
#undef FROST_LIB_PARAMS
const FrostEffect frost_effects[FROST_EFFECTS] = {
    FROST_EFFECT_ENTRY(FROST_GAIN_NAME,FROST_GAIN_PARAMETER_COUNT,frost_params_gain,sizeof(FrostGainBoost),0,gain_reset,gain_sample),
    FROST_EFFECT_ENTRY(FROST_GATE_NAME,FROST_GATE_PARAMETER_COUNT,frost_params_gate,
        sizeof(((FrostEffectState *)0)->gate),0,gate_reset,gate_sample),
    FROST_EFFECT_ENTRY(FROST_EQ_NAME,FROST_EQ_PARAMETER_COUNT,frost_params_eq,
        sizeof(((FrostEffectState *)0)->eq),0,eq_reset,eq_sample),
    FROST_EFFECT_ENTRY(FROST_IR_NAME,FROST_IR_PARAMETER_COUNT,frost_params_ir,sizeof(FrostIR *),sizeof(FrostIR),ir_reset,ir_sample),
    FROST_EFFECT_ENTRY(FROST_OVERDRIVE_NAME,FROST_OVERDRIVE_PARAMETER_COUNT,frost_params_overdrive,
        sizeof(FrostOverdrive),0,overdrive_reset,overdrive_sample),
    FROST_EFFECT_ENTRY(FROST_DELAY_NAME,FROST_DELAY_PARAMETER_COUNT,frost_params_delay,
        sizeof(FrostDelay *),sizeof(FrostDelay),delay_reset,delay_sample),
    FROST_EFFECT_ENTRY(FROST_CHORUS_NAME,FROST_CHORUS_PARAMETER_COUNT,frost_params_chorus,
        sizeof(FrostModulation *),sizeof(FrostModulation),modulation_reset,chorus_sample),
    FROST_EFFECT_ENTRY(FROST_FLANGER_NAME,FROST_FLANGER_PARAMETER_COUNT,frost_params_flanger,
        sizeof(FrostModulation *),sizeof(FrostModulation),modulation_reset,flanger_sample),
    FROST_EFFECT_ENTRY(FROST_REVERB_NAME,FROST_REVERB_PARAMETER_COUNT,frost_params_reverb,
        sizeof(FrostReverbWorkspace *),sizeof(FrostReverbWorkspace),reverb_reset,reverb_sample),
    FROST_LIB_ENTRY(FROST_TS,"SCREAM",0,FROST_LIB_TS,0,ts,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_BD2,"BLUESY",0,FROST_LIB_BD2,0,bd2,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_KLON,"HORSE",0,FROST_LIB_KLON,0,klon,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_BLUESBREAKER,"BREAK",0,FROST_LIB_BLUESBREAKER,0,bluesbreaker,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_OCD,"OBSESS",0,FROST_LIB_OCD,0,ocd,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_DS1,"ORANGE",0,FROST_LIB_DS1,0,ds1,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_RAT,"MOUSE",0,FROST_LIB_RAT,0,rat,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_DISTPLUS,"PLUS",0,FROST_LIB_DISTPLUS,0,distplus,sizeof(FrostDrive),0),
    FROST_LIB_ENTRY(FROST_DD3,"DIGI",0,FROST_LIB_DD3,0,dd3,sizeof(FrostDD3),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_DM2,"BBD",0,FROST_LIB_DM2,0,dm2,sizeof(FrostDM2),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_RV6,"SPACE",0,FROST_LIB_RV6,0,rv6,sizeof(FrostReverbActiveModel),sizeof(FrostReverbWorkspace)),
    FROST_LIB_ENTRY(FROST_SPRING,"SPRING",0,FROST_LIB_SPRING,0,spring,sizeof(FrostReverbActiveModel),sizeof(FrostReverbWorkspace)),
    FROST_LIB_ENTRY(FROST_PHASE90,"PHASE",0,FROST_LIB_PHASE90,0,phase90,sizeof(FrostPhase90),0),
    FROST_LIB_ENTRY(FROST_CE2,"WARM",0,FROST_LIB_CE2,0,ce2,sizeof(FrostModState),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_MISTRESS,"LADY",0,FROST_LIB_MISTRESS,0,mistress,sizeof(FrostModState),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_M117,"JET",0,FROST_LIB_M117,0,m117,sizeof(FrostModState),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_UNIVIBE,"VIBE",0,FROST_LIB_UNIVIBE,0,univibe,sizeof(FrostUniVibe),0),
    FROST_LIB_ENTRY(FROST_VB2,"WARBLE",0,FROST_LIB_VB2,0,vb2,sizeof(FrostModState),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_TR2,"TREM",0,FROST_LIB_TR2,0,tr2,sizeof(FrostTR2),0),
    FROST_LIB_ENTRY(FROST_POG,"OCTAVE",0,FROST_LIB_POG,0,pog,sizeof(FrostOctave),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_DYNACOMP,"SQUASH",0,FROST_LIB_DYNACOMP,0,dynacomp,sizeof(FrostDynaComp),0),
    FROST_LIB_ENTRY(FROST_COMPPLUS,"BLEND",0,FROST_LIB_COMPPLUS,0,compplus,sizeof(FrostCompPlus),0),
    FROST_LIB_ENTRY(FROST_GE9,"EQ-9",0,FROST_LIB_GE9,0,ge9,sizeof(FrostGE9),0),
    FROST_LIB_ENTRY(FROST_NS2,"NOISE",0,FROST_LIB_NS2,0,ns2,sizeof(FrostNS2),0),
    FROST_EFFECT_ENTRY("AMP",FROST_LIB_COUNT(FROST_LIB_NAM),frost_params_FROST_NAM,sizeof(FrostNam),sizeof(FrostModulation),frost_nam_state_reset,frost_nam_state_sample),
    FROST_LIB_ENTRY(FROST_DROP,"DROP",0,FROST_LIB_DROP,0,drop,sizeof(FrostDropTune),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_NS1X,"NOISEX",0,FROST_LIB_NS1X,0,frost_new_ns1x,sizeof(FrostNS1X),0),
    FROST_LIB_ENTRY(FROST_MULTIBAND,"MB-CMP",0,FROST_LIB_MULTIBAND,0,frost_new_multiband,sizeof(FrostMultiband),0),
    FROST_LIB_ENTRY(FROST_HLPF,"HLPF",0,FROST_LIB_HLPF,0,frost_new_hlpf,sizeof(FrostHlpf),0),
    FROST_LIB_ENTRY(FROST_LOWPASS,"LPF",0,FROST_LIB_LOWPASS,0,frost_new_lowpass,0,0),
    FROST_LIB_ENTRY(FROST_AUTOWAH,"ENVWAH",0,FROST_LIB_AUTOWAH,0,frost_new_autowah,sizeof(FrostAutowah),0),
    FROST_LIB_ENTRY(FROST_TREBLE_BOOST,"RANGER",0,FROST_LIB_TREBLE_BOOST,0,frost_new_treble_boost,sizeof(FrostTrebleBoost),0),
    FROST_LIB_ENTRY(FROST_FOXX,"FOXY",0,FROST_LIB_FOXX,0,frost_new_foxx,sizeof(FrostFoxx),0),
    FROST_LIB_ENTRY(FROST_TAPE,"TAPE",0,FROST_LIB_TAPE,0,frost_new_tape,sizeof(FrostTape),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_VINTAGE_FUZZ,"FACE",0,FROST_LIB_VINTAGE_FUZZ,0,frost_new_vintage_fuzz,sizeof(FrostVintageFuzz),0),
    FROST_LIB_ENTRY(FROST_ACOUSTIC,"ACOUST",0,FROST_LIB_ACOUSTIC,0,frost_new_acoustic,sizeof(FrostAcoustic),0),
#define FROST_AMP_ENTRY(id,name,LIST,reset) FROST_EFFECT_ENTRY(name,FROST_LIB_COUNT(LIST),frost_params_##id,sizeof(FrostAmpHead),0,reset,frost_ampheads_sample)
    FROST_AMP_ENTRY(FROST_DELUXE,"US-DLX",FROST_LIB_DELUXE,frost_deluxe_reset),
    FROST_AMP_ENTRY(FROST_TWIN,"US-DBL",FROST_LIB_TWIN,frost_twin_reset),
    FROST_AMP_ENTRY(FROST_AC30,"CHIME",FROST_LIB_AC30,frost_ac30_reset),
    FROST_AMP_ENTRY(FROST_JC120,"JAZZ",FROST_LIB_JC120,frost_jc120_reset),
    FROST_AMP_ENTRY(FROST_JCM800,"UK-800",FROST_LIB_JCM800,frost_jcm800_reset),
    FROST_AMP_ENTRY(FROST_RECTIFIER,"CALI",FROST_LIB_RECTIFIER,frost_rectifier_reset),
    FROST_AMP_ENTRY(FROST_5150,"BROWN",FROST_LIB_5150,frost_5150_reset)
#undef FROST_AMP_ENTRY
    ,FROST_LIB_ENTRY(FROST_ROTARY,"ROTARY",0,FROST_LIB_ROTARY,0,frost_x_rotary,sizeof(FrostRotary),0),
    FROST_LIB_ENTRY(FROST_RINGMOD,"RING",0,FROST_LIB_RINGMOD,0,frost_x_ringmod,sizeof(FrostRingMod),0),
    FROST_LIB_ENTRY(FROST_CRUSHER,"CRUSH",0,FROST_LIB_CRUSHER,0,frost_x_crusher,sizeof(FrostCrusher),0),
    FROST_LIB_ENTRY(FROST_HARMTREM,"H-TREM",0,FROST_LIB_HARMTREM,0,frost_x_harmtrem,sizeof(FrostHarmTrem),0),
    FROST_LIB_ENTRY(FROST_MUFF,"BIG PI",0,FROST_LIB_MUFF,0,frost_x_muff,sizeof(FrostMuff),0),
    FROST_LIB_ENTRY(FROST_BOOST,"BOOST",0,FROST_LIB_BOOST,0,frost_x_boost,0,0),
    FROST_LIB_ENTRY(FROST_SWELL,"SWELL",0,FROST_LIB_SWELL,0,frost_x_swell,sizeof(FrostSwell),0),
    FROST_LIB_ENTRY(FROST_CALI_EQ,"CALIEQ",0,FROST_LIB_CALI_EQ,0,frost_x_cali_eq,sizeof(FrostCaliEq),0),
    FROST_LIB_ENTRY(FROST_PINGPONG,"PING",0,FROST_LIB_PINGPONG,0,frost_x_pingpong,sizeof(FrostPingPong),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_SL100,"SL-100",0,FROST_LIB_SL100,0,frost_x_sl100,sizeof(FrostSl100),0),
    FROST_LIB_ENTRY(FROST_SD1,"YELLOW",0,FROST_LIB_SD1,0,frost_x_sd1,sizeof(FrostDrive2),0),
    FROST_LIB_ENTRY(FROST_MT2,"MEGA",0,FROST_LIB_MT2,0,frost_x_mt2,sizeof(FrostDrive2),0),
    FROST_LIB_ENTRY(FROST_HM2,"SAW",0,FROST_LIB_HM2,0,frost_x_hm2,sizeof(FrostDrive2),0),
    FROST_LIB_ENTRY(FROST_FZ2,"BLAST",0,FROST_LIB_FZ2,0,frost_x_fz2,sizeof(FrostDrive2),0),
    FROST_LIB_ENTRY(FROST_BASS,"BASS",0,FROST_LIB_BASS,0,frost_x_bass,sizeof(FrostBass),0),
    FROST_LIB_ENTRY(FROST_WAH,"WAH",0,FROST_LIB_WAH,0,frost_x_wah,sizeof(FrostWah),0),
    FROST_LIB_ENTRY(FROST_SHIMMER,"SHIMMER",0,FROST_LIB_SHIMMER,0,frost_x_shimmer,sizeof(FrostShimmer),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_TAPESAT,"TAPESAT",0,FROST_LIB_TAPESAT,0,frost_x_tapesat,sizeof(FrostTapeSat),0),
    FROST_LIB_ENTRY(FROST_FREEZE,"FREEZE",0,FROST_LIB_FREEZE,0,frost_x_freeze,sizeof(FrostFreeze),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_REVERSE,"REVERSE",0,FROST_LIB_REVERSE,0,frost_x_reverse,sizeof(FrostReverse),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_LOFI,"LOFI",0,FROST_LIB_LOFI,0,frost_x_lofi,sizeof(FrostLofi),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_VERBITY2,"VERBITY2",0,FROST_LIB_VERBITY2,0,frost_x_verbity2,sizeof(FrostVerbity2),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_DUCKVERB,"DUCKVERB",0,FROST_LIB_DUCKVERB,0,frost_x_duckverb,sizeof(FrostDuckverb),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_CLEARCOAT,"CLEARCOAT",0,FROST_LIB_CLEARCOAT,0,frost_x_clearcoat,sizeof(FrostClearcoat),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_CLIPPER,"CLIPPER",0,FROST_LIB_CLIPPER,0,frost_x_clipper,sizeof(FrostClipper),0),
    FROST_LIB_ENTRY(FROST_DOUBLER,"DOUBLER",0,FROST_LIB_DOUBLER,0,frost_x_doubler,sizeof(FrostDoubler),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_LINESEL,"LINESEL",0,FROST_LIB_LINESEL,0,frost_x_linesel,0,0),
    FROST_LIB_ENTRY(FROST_RAINSEL,"RAINSEL",0,FROST_LIB_RAINSEL,0,frost_x_rainsel,0,0),
    FROST_LIB_ENTRY(FROST_DUALECHO,"DUALECHO",0,FROST_LIB_DUALECHO,0,frost_x_dualecho,sizeof(FrostDualEcho),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_OCTAVIA,"OCTAVIA",0,FROST_LIB_OCTAVIA,0,frost_x_octavia,sizeof(FrostOctavia),0),
    FROST_LIB_ENTRY(FROST_SLICER,"SLICER",0,FROST_LIB_SLICER,0,frost_x_slicer,sizeof(FrostSlicer),0),
    FROST_LIB_ENTRY(FROST_OPTO,"OPTO",0,FROST_LIB_OPTO,0,frost_x_opto,sizeof(FrostOpto),0),
    FROST_LIB_ENTRY(FROST_SPLIT,"SPLIT",0,FROST_LIB_SPLIT,0,frost_x_split,0,0),
    FROST_LIB_ENTRY(FROST_BASSAMP,"BASSAMP",0,FROST_LIB_BASSAMP,0,frost_x_bassamp,sizeof(FrostBassAmp),0),
    FROST_LIB_ENTRY(FROST_SUBOCT,"SUBOCT",0,FROST_LIB_SUBOCT,0,frost_x_suboct,sizeof(FrostSubOct),0),
    FROST_LIB_ENTRY(FROST_BASSWAH,"BASSWAH",0,FROST_LIB_BASSWAH,0,frost_x_basswah,sizeof(FrostBassWah),0),
    FROST_LIB_ENTRY(FROST_TIMMY,"CLEARDRV",0,FROST_LIB_TIMMY,0,frost_x_timmy,sizeof(FrostTimmy),0),
    FROST_LIB_ENTRY(FROST_DEESS,"DEESS",0,FROST_LIB_DEESS,0,frost_x_deess,sizeof(FrostDeess),0),
    FROST_LIB_ENTRY(FROST_EXCITER,"EXCITER",0,FROST_LIB_EXCITER,0,frost_x_exciter,sizeof(FrostExciter),0),
    FROST_LIB_ENTRY(FROST_STUTTER,"STUTTER",0,FROST_LIB_STUTTER,0,frost_x_stutter,sizeof(FrostStutter),0),
    FROST_LIB_ENTRY(FROST_TAPESTOP,"TAPESTOP",0,FROST_LIB_TAPESTOP,0,frost_x_tapestop,sizeof(FrostTapeStop),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_GLITCH,"GLITCH",0,FROST_LIB_GLITCH,0,frost_x_glitch,sizeof(FrostGlitch),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_FRACTURE,"FRACTURE",0,FROST_LIB_FRACTURE,0,frost_x_fracture,sizeof(FrostFracture),0),
    FROST_LIB_ENTRY(FROST_AUTOPAN,"AUTOPAN",0,FROST_LIB_AUTOPAN,0,frost_x_autopan,sizeof(FrostAutopan),0),
    FROST_LIB_ENTRY(FROST_PITCHDLY,"PITCHDLY",0,FROST_LIB_PITCHDLY,0,frost_x_pitchdly,sizeof(FrostPitchdly),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_RICOCHET,"RICOCHET",0,FROST_LIB_RICOCHET,0,frost_x_ricochet,sizeof(FrostRicochet),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_FILTRAMP,"FILTRAMP",0,FROST_LIB_FILTRAMP,0,frost_x_filtramp,sizeof(FrostFiltramp),0),
    FROST_LIB_ENTRY(FROST_HAVOC,"HAVOC",0,FROST_LIB_HAVOC,0,frost_x_havoc,sizeof(FrostHavoc),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_BASSDRV,"BASSDRV",0,FROST_LIB_BASSDRV,0,frost_x_bassdrv,sizeof(FrostBassdrv),0),
    FROST_LIB_ENTRY(FROST_FREQOUT,"FREQOUT",0,FROST_LIB_FREQOUT,0,frost_x_freqout,sizeof(FrostFreqout),0),
    FROST_LIB_ENTRY(FROST_POINT,"POINT",0,FROST_LIB_POINT,0,frost_x_point,sizeof(FrostPoint),0),
    FROST_LIB_ENTRY(FROST_GATELOPE,"GATELOPE",0,FROST_LIB_GATELOPE,0,frost_x_gatelope,sizeof(FrostGatelope),0),
    FROST_LIB_ENTRY(FROST_POWERSAG,"POWERSAG",0,FROST_LIB_POWERSAG,0,frost_x_powersag,sizeof(FrostPowersag),0),
    FROST_LIB_ENTRY(FROST_NASTY,"NASTY",0,FROST_LIB_NASTY,0,frost_x_nasty,sizeof(FrostNasty),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_ENSEMBLE,"ENSEMBLE",0,FROST_LIB_ENSEMBLE,0,frost_x_ensemble,sizeof(FrostEnsemble),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_FLUTTER,"FLUTTER",0,FROST_LIB_FLUTTER,0,frost_x_flutter,sizeof(FrostFlutter),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_FORMANT,"FORMANT",0,FROST_LIB_FORMANT,0,frost_x_formant,sizeof(FrostFormant),0),
    FROST_LIB_ENTRY(FROST_ANTDLY,"ANTDLY",0,FROST_LIB_ANTDLY,0,frost_x_antdly,sizeof(FrostAntDelay),0),
    FROST_LIB_ENTRY(FROST_STEPS,"STEPS",0,FROST_LIB_STEPS,0,frost_x_steps,sizeof(FrostSteps),0),
    FROST_LIB_ENTRY(FROST_SYNTH,"SYNTH",0,FROST_LIB_SYNTH,0,frost_x_synth,sizeof(FrostSynth),0),
    FROST_LIB_ENTRY(FROST_WHAMMY,"WHAMMY",0,FROST_LIB_WHAMMY,0,frost_x_whammy,sizeof(FrostWhammy),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_GRAIN,"GRAIN",0,FROST_LIB_GRAIN,0,frost_x_grain,sizeof(FrostGrain),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_PAD,"PAD",0,FROST_LIB_PAD,0,frost_x_pad,sizeof(FrostPad),sizeof(FrostDelay)),
    FROST_LIB_ENTRY(FROST_HARMNY,"HARMNY",0,FROST_LIB_HARMNY,0,frost_x_harmny,sizeof(FrostHarmny),sizeof(FrostModulation)),
    FROST_LIB_ENTRY(FROST_BASSEQ,"BASSEQ",0,FROST_LIB_BASSEQ,0,frost_x_basseq,sizeof(FrostBassEq),0),
};
#undef FROST_EFFECT_ENTRY
FROST_CTL_RAM const FrostEffect *frost_effect_find(unsigned type)
{ return type<FROST_EFFECTS?&frost_effects[type]:0; }
void frost_instance_init(FrostInstance *s,unsigned type,FrostIR *ir_workspace)
{frost_instance_init_workspace(s,type,type==FROST_IR?ir_workspace:0);}
typedef char frost_ring_at_start[(offsetof(FrostModulation,line)==0u && offsetof(FrostDelay,line)==0u)?1:-1];   /* RICOCHET, HAVOC, NASTY, ENSEMBLE, FLUTTER: buf */
FROST_COLD void frost_instance_init_workspace(FrostInstance *s,unsigned type,void *workspace)
{
    unsigned j;const FrostEffect *d=frost_effect_find(type);
    if(frost_type_workspace(type)!=FROST_WORKSPACE_NONE && !workspace
      )d=0;
    s->type=d?type:FROST_EMPTY;s->wet=s->wet_target=0.0f;
    s->bypass_policy=FROST_BYPASS_KEEP_HISTORY;s->suspended=0;
    for(j=0;j<FROST_PARAMETERS;++j)
        s->target[j]=s->current[j]=d && j<d->parameter_count?d->parameters[j].initial:0.0f;
    s->current[FROST_PARAMETERS]=0.0f;
    if(d && type==FROST_IR){const float identity=1.0f;s->state.ir=(FrostIR *)workspace;(void)frost_ir_load(s->state.ir,&identity,1);}
    else if(d && type==FROST_DELAY){s->state.delay=(FrostDelay *)workspace;d->reset(&s->state);}
    else if(d && (type==FROST_CHORUS || type==FROST_FLANGER)){s->state.modulation=(FrostModulation *)workspace;d->reset(&s->state);}
    else if(d && type==FROST_REVERB){s->state.reverb=(FrostReverbWorkspace *)workspace;d->reset(&s->state);}
    else if(d && (type==FROST_DD3)){s->state.dd3.ring=(FrostDelay *)workspace;d->reset(&s->state);}
    else if(d && (type==FROST_TAPE || type==FROST_SHIMMER || type==FROST_FREEZE || type==FROST_REVERSE || type==FROST_LOFI || type==FROST_VERBITY2 || type==FROST_DUCKVERB || type==FROST_CLEARCOAT || type==FROST_DUALECHO || type==FROST_TAPESTOP || type==FROST_PITCHDLY || type==FROST_GRAIN || type==FROST_PAD)){s->state.tape.ring=(FrostDelay *)workspace;d->reset(&s->state);}   /* SHIMMER, FREEZE: ring at the same offset */
    else if(d && (type==FROST_TAPE || type==FROST_SHIMMER || type==FROST_FREEZE || type==FROST_REVERSE || type==FROST_LOFI || type==FROST_VERBITY2 || type==FROST_DUCKVERB || type==FROST_CLEARCOAT || type==FROST_DUALECHO || type==FROST_TAPESTOP || type==FROST_HAVOC || type==FROST_GRAIN || type==FROST_PAD)){s->state.tape.ring=(FrostDelay *)workspace;d->reset(&s->state);}   /* SHIMMER, FREEZE: ring at the same offset */
    else if(d && type==FROST_PINGPONG){s->state.pingpong.ring=(FrostDelay *)workspace;d->reset(&s->state);}
#ifndef FROST_ANTDLY_IN_ADMISSION   /* the release DSP binds the ring after the route commit (frost_ovl_plan_load) */
    else if(d && type==FROST_ANTDLY){s->state.antdly.ring=(FrostDelay *)workspace;d->reset(&s->state);}   /* no ring: dry (effects/antdly) */
#endif
    else if(d && (type==FROST_DM2)){s->state.dm2.ring=(FrostDelay *)workspace;d->reset(&s->state);}
    else if(d && (type==FROST_RV6 || type==FROST_SPRING)){s->state.reverb_model.ws=(FrostReverbWorkspace *)workspace;d->reset(&s->state);}
    else if(d && type==FROST_POG){s->state.octave.ring=(FrostModulation *)workspace;d->reset(&s->state);}
    else if(d && type==FROST_DROP){s->state.drop.ring=(FrostModulation *)workspace;d->reset(&s->state);}
    else if(d && type==FROST_NAM){s->state.nam.ring=(FrostModulation *)workspace;d->reset(&s->state);}
    else if(d && frost_type_is_modulation(type) && type!=FROST_CHORUS && type!=FROST_FLANGER){s->state.mod.ring=(FrostModulation *)workspace;d->reset(&s->state);}
    else if(d)d->reset(&s->state);
}
const void *frost_instance_workspace(const FrostInstance *s)
{
    switch(s->type){
    case FROST_IR:return s->state.ir;
    case FROST_DELAY:return s->state.delay;
    case FROST_DD3:return s->state.dd3.ring;
    case FROST_DM2:return s->state.dm2.ring;
    case FROST_TAPE:case FROST_SHIMMER:case FROST_FREEZE:case FROST_REVERSE:case FROST_LOFI:case FROST_VERBITY2:case FROST_DUCKVERB:case FROST_CLEARCOAT:case FROST_DUALECHO:case FROST_TAPESTOP:case FROST_HAVOC:case FROST_GRAIN:case FROST_PAD:return s->state.tape.ring;
    case FROST_PINGPONG:return s->state.pingpong.ring;
    case FROST_CHORUS:case FROST_FLANGER:return s->state.modulation;
    case FROST_POG:return s->state.octave.ring;
    case FROST_DROP:return s->state.drop.ring;
    case FROST_NAM:return s->state.nam.ring;
    case FROST_CE2:case FROST_MISTRESS:case FROST_M117:case FROST_VB2:case FROST_DOUBLER:case FROST_GLITCH:case FROST_RICOCHET:case FROST_NASTY:case FROST_ENSEMBLE:case FROST_FLUTTER:case FROST_WHAMMY:case FROST_HARMNY:return s->state.mod.ring;
    case FROST_REVERB:return s->state.reverb;
    case FROST_RV6:case FROST_SPRING:return s->state.reverb_model.ws;
    default:return 0;
    }
}
void frost_instance_reset_history(FrostInstance *s)
{
    const FrostEffect *d=frost_effect_find(s->type);
    if(d)d->reset(&s->state);
    /* 31a: the descriptor reset clears the IR's time ring; its FFT histories too. */
    if(d && s->type==FROST_IR)frost_ir_fft_reset(s->state.ir);
}
FROST_HOT static float effect_smooth(float current,float target)
{ return current+0.004525f*(target-current); }
/* A float glide can stop just below an IR cutoff boundary (for example
 * 19999.785 Hz when HIGH CUT targets its 20000 Hz off value). At that fixed
 * point use the requested cutoff, so off/on endpoints remain reachable.
 * Keep the glide and the stored smoothing state unchanged. */
static inline __attribute__((always_inline)) float ir_cut_value(const FrostInstance *s,unsigned p)
{
    const float current=s->current[p],target=s->target[p];
    return effect_smooth(current,target)==current?target:current;
}
/* Keep this control resolution out of the resident fallback mixer; it runs
 * every block, so it lives in LARGE beside frost_ir_cut_block. */
const float *frost_ir_cut_current(FrostInstance *s,const float *in,float *out);
FROST_LARGE_ONLY FROST_NOINLINE const float *frost_ir_cut_current(FrostInstance *s,const float *in,float *out)
{
    return frost_ir_cut_block(s->state.ir_cut.cut,ir_cut_value(s,1),ir_cut_value(s,2),in,out);
}
/* 27a: one out-of-line copy (was inlined at four sites) bounds DSP flash;
 * arithmetic is entirely inside this function, so results are unchanged. */
FROST_HOT FROST_CORE FROST_NOINLINE static float instance_step(FrostInstance *s,const FrostEffect *d,float input)
{
    unsigned j;float y;
    if(s->bypass_policy==FROST_BYPASS_CUT_AND_SUSPEND){
        const float step=1.0f/(float)FROST_BYPASS_FADE;
        if(s->wet<s->wet_target){s->wet+=step;if(s->wet>s->wet_target)s->wet=s->wet_target;}
        else if(s->wet>s->wet_target){s->wet-=step;if(s->wet<s->wet_target)s->wet=s->wet_target;}
    }else s->wet=effect_smooth(s->wet,s->wet_target);
    for(j=0;j<d->parameter_count;++j)
        s->current[j]=d->parameters[j].flags&FROST_PARAM_STEPPED?s->target[j]:effect_smooth(s->current[j],s->target[j]);
    s->current[FROST_PARAMETERS]=s->wet_target;
    /* Parameter smoothing stays live even when expensive sample work stops.
     * Reset only at exact dry output, never mid-fade. This policy cuts tails. */
    if(s->bypass_policy==FROST_BYPASS_CUT_AND_SUSPEND && s->wet==0.0f && s->wet_target==0.0f){
        if(!s->suspended){d->reset(&s->state);s->suspended=1;}
        return input;
    }
    s->suspended=0;
    y=d->sample(&s->state,input,s->current);
    return input+s->wet*(y-input);
}
FROST_NOINLINE float frost_instance_sample(FrostInstance *s,float input)
{
    const FrostEffect *d=frost_effect_find(s->type);
    if(!d)return input;
    return instance_step(s,d,input);
}
/* One effect's code stays hot for the whole block instead of every slot's code
 * being cycled through per sample (flash-resident code on the pedal). */
/* Reverb with the default KEEP policy: same per-sample smoothing and mix as
 * instance_step, but the network runs line-by-line over chunks of samples. */
FROST_HOT FROST_CORE static int instance_settled(const FrostInstance *s,const FrostEffect *d);
FROST_HOT static unsigned reverb_process(FrostInstance *s,const FrostEffect *d,float *x,unsigned count)
{
    float p[FROST_REVERB_CHUNK][4],w[FROST_REVERB_CHUNK],y[FROST_REVERB_CHUNK];unsigned base,k,j,n;
    /* 26a: settled (fixed point at block start) -> stage constants; exact. */
    int settled=instance_settled(s,d);
    for(base=0;base<count;base+=n){
        n=count-base;if(n>FROST_REVERB_CHUNK)n=FROST_REVERB_CHUNK;
        if(settled)for(k=0;k<n;++k){p[k][0]=s->current[0];p[k][1]=s->current[1];p[k][2]=s->current[2];p[k][3]=s->current[3];w[k]=s->wet;}
        else for(k=0;k<n;++k){
            s->wet=effect_smooth(s->wet,s->wet_target);
            for(j=0;j<d->parameter_count;++j)s->current[j]=effect_smooth(s->current[j],s->target[j]);
            p[k][0]=s->current[0];p[k][1]=s->current[1];p[k][2]=s->current[2];p[k][3]=s->current[3];w[k]=s->wet;
        }
        s->suspended=0;
        frost_active_reverb_block(s->state.reverb,x+base,y,n,(const float (*)[4])p);
        for(k=0;k<n;++k){float in=x[base+k];x[base+k]=in+w[k]*(y[k]-in);if(!frost_signal_valid(x[base+k]))return base+k;}
    }
    return count;
}
#if !(defined(__arm__) && defined(GP5_FIRMWARE)) && !defined(FROST_IR_LINK)
FROST_HOT static unsigned instance_ir_process_pairs(FrostInstance *s,const FrostEffect *d,float *x,unsigned count)
{
    unsigned n=0;
    /* Validate the first output through the existing scalar path. A corrupt
     * IR still performs one kernel call before the guarded fault reset/latch.
     * Parameters/wet advance only when their individual output is checked. */
    if(count){x[0]=instance_step(s,d,x[0]);if(!frost_signal_valid(x[0]))return 0;n=1;}
    for(;n+1<count;n+=2){
        float in0=x[n],in1=x[n+1],a,b;
        frost_ir_pair(s->state.ir,in0,in1,&a,&b);
        s->wet=effect_smooth(s->wet,s->wet_target);
        s->current[0]=effect_smooth(s->current[0],s->target[0]);
        x[n]=in0+s->wet*(a*s->current[0]-in0);
        if(!frost_signal_valid(x[n]))return n;
        s->wet=effect_smooth(s->wet,s->wet_target);
        s->current[0]=effect_smooth(s->current[0],s->target[0]);
        x[n+1]=in1+s->wet*(b*s->current[0]-in1);
        if(!frost_signal_valid(x[n+1]))return n+1;
    }
    if(n<count){x[n]=instance_step(s,d,x[n]);if(!frost_signal_valid(x[n]))return n;}
    return count;
}
#endif
/* 25a: whole-block FIR. Sample 0 still takes the scalar instance path (so a
 * corrupt IR evaluates exactly one kernel sample before the guarded fault);
 * the remaining outputs come from one register-blocked block FIR, then the
 * identical per-sample smoothing/mix/validity sequence of the pair path. A
 * fault discards the block and resets histories, so FIR state computed past
 * the first invalid output is never used. */
/* Platform block is 64 samples; larger host chunks use the pair path. */
#define FROST_IR_BLOCK_MAX 64u
/* 31a: the direct block FIR is host/reference only (DSP flash for the FFT). */
#if !(defined(__arm__) && defined(GP5_FIRMWARE)) && !defined(FROST_IR_LINK)
FROST_NOINLINE FROST_HOT FROST_CORE static unsigned instance_ir_process_block(FrostInstance *s,float *x,unsigned count)
{
    float y[FROST_IR_BLOCK_MAX];unsigned n;
    const FrostEffect *d=&frost_effects[FROST_IR];
    x[0]=instance_step(s,d,x[0]);if(!frost_signal_valid(x[0]))return 0;
    frost_ir_block(s->state.ir,x+1,y,count-1);
    /* 28a: at a smoothing fixed point every later step returns the same wet and
     * level (targets change only between blocks), so skipping it is exact. */
    if(instance_settled(s,d)){
        const float wet=s->wet,level=s->current[0];
        for(n=1;n<count;++n){
            float in=x[n];
            x[n]=in+wet*(y[n-1]*level-in);
            if(!frost_signal_valid(x[n]))return n;
        }
        return count;
    }
    for(n=1;n<count;++n){
        float in=x[n];
        s->wet=effect_smooth(s->wet,s->wet_target);
        s->current[0]=effect_smooth(s->current[0],s->target[0]);
        x[n]=in+s->wet*(y[n-1]*s->current[0]-in);
        if(!frost_signal_valid(x[n]))return n;
    }
    return count;
}
#endif
/* 31a: one FFT block (64 samples, window aligned). Settled KEEP blocks mix
 * with constant wet/level as before. Otherwise (smoothing, CUT ramps) the
 * unchanged instance_step and ir_sample run per sample while frost_ir_sample
 * replays the block's precomputed raw FIR outputs (frost_ir_fft_replay), so
 * every smoothing/ramp/suspension step is the per-sample path's own; FFT
 * histories are cleared after a suspension, as ir_reset clears the time ring.
 * The kernel cannot produce a non-finite value from finite input and
 * validated coefficients; validity is still checked per output. */
unsigned frost_instance_ir_fft(FrostInstance *s,const FrostEffect *d,float *x);
#ifdef FROST_IR_LINK
/* Stage 4: the DSP-side IR is the fallback; its mix step moves to flash to
 * make LARGE room for the remote branch (the FFT kernels stay in LARGE). */
FROST_NOINLINE FROST_HOT FROST_CORE unsigned frost_instance_ir_fft(FrostInstance *s,const FrostEffect *d,float *x)
#else
FROST_NOINLINE FROST_HOT FROST_CORE FROST_AUDIO_RAM unsigned frost_instance_ir_fft(FrostInstance *s,const FrostEffect *d,float *x)
#endif
{
    float y[FROST_IR_FFT_BLOCK];unsigned n;FrostIR *ir=s->state.ir;
#if defined(FROST_IR_LINK) && defined(__arm__) && defined(GP5_FIRMWARE)
    /* The shared cutoff resolver removes 20 bytes of argument setup here.
     * Keep this cold fallback mixer at 328 bytes on the pinned compiler:
     * following resident code has measured layout-sensitive reverb timing. */
    __asm__ volatile(".rept 10\n\tnop\n\t.endr");
#endif
    if(instance_settled(s,d)){
        const float wet=s->wet,level=s->current[0];
        frost_ir_fft_block(ir,x,y);
        (void)frost_ir_cut_current(s,y,y);   /* LOW/HIGH CUT */
        s->current[FROST_PARAMETERS]=s->wet_target;s->suspended=0;
        for(n=0;n<FROST_IR_FFT_BLOCK;++n){
            float in=x[n];
            x[n]=in+wet*(y[n]*level-in);
            if(!frost_signal_valid(x[n]))return n;
        }
        return FROST_IR_FFT_BLOCK;
    }
    frost_ir_fft_block(ir,x,y);
    (void)frost_ir_cut_current(s,y,y);
    frost_ir_fft_replay=y;
    for(n=0;n<FROST_IR_FFT_BLOCK;++n){
        x[n]=instance_step(s,d,x[n]);
        if(!frost_signal_valid(x[n])){frost_ir_fft_replay=0;return n;}
    }
    frost_ir_fft_replay=0;
    if(s->suspended)frost_ir_fft_reset(ir);
    return FROST_IR_FFT_BLOCK;
}
#ifdef FROST_IR_LINK
/* Stage 4 (docs/Build%20Firmware.md): remote mode. The IR block's raw FIR sums come
 * from the controller (frost_ir_remote_fn: the input of two blocks back,
 * faded while unavailable); smoothing, level, bypass ramp and validity are
 * exactly the FFT block path's, through the same replay mechanism. A
 * workspace the link does not serve falls back to the local paths. Stage 4b:
 * in LARGE (the DSP-side FFT kernels moved to flash instead). */
unsigned frost_ir_remote;
const float *(*frost_ir_remote_fn)(FrostIR *ir,const float *x);
uint32_t frost_ir_remote_cycles;   /* DSP cycles in remote IR blocks this block (firmware clock) */
#ifndef FROST_IRL_CLOCK
#define FROST_IRL_CLOCK() 0u
#endif
unsigned frost_instance_ir_remote(FrostInstance *s,const FrostEffect *d,float *x);
FROST_NOINLINE FROST_HOT FROST_AUDIO_RAM unsigned frost_instance_ir_remote(FrostInstance *s,const FrostEffect *d,float *x)
{
    const float *y=frost_ir_remote_fn?frost_ir_remote_fn(s->state.ir,x):0;unsigned n;float cut[FROST_IR_FFT_BLOCK];
    if(!y){
        FrostIRFFT *f=frost_ir_fft_of(s->state.ir);
        if(f && f->parts){if(s->suspended && f->dirty)frost_ir_fft_reset(s->state.ir);if(!f->fill)return frost_instance_ir_fft(s,d,x);}
        for(n=0;n<FROST_IR_FFT_BLOCK;++n){x[n]=instance_step(s,d,x[n]);if(!frost_signal_valid(x[n]))return n;}
        return FROST_IR_FFT_BLOCK;
    }
    y=frost_ir_cut_current(s,y,cut);   /* LOW/HIGH CUT */
    if(instance_settled(s,d)){
        const float wet=s->wet,level=s->current[0];
        s->current[FROST_PARAMETERS]=s->wet_target;s->suspended=0;
        for(n=0;n<FROST_IR_FFT_BLOCK;++n){
            float in=x[n];
            x[n]=in+wet*(y[n]*level-in);
            if(!frost_signal_valid(x[n]))return n;
        }
        return FROST_IR_FFT_BLOCK;
    }
    frost_ir_fft_replay=y;
    for(n=0;n<FROST_IR_FFT_BLOCK;++n){
        x[n]=instance_step(s,d,x[n]);
        if(!frost_signal_valid(x[n])){frost_ir_fft_replay=0;return n;}
    }
    frost_ir_fft_replay=0;
    return FROST_IR_FFT_BLOCK;
}
#endif
/* 25a: exact fast path. If, at block start, one smoothing step leaves wet and
 * every parameter unchanged (a floating-point fixed point), every later step
 * in this block does too: targets only change between blocks. Skipping the
 * per-sample smoothing therefore yields bit-identical outputs and state. */
FROST_HOT FROST_CORE static int instance_settled(const FrostInstance *s,const FrostEffect *d)
{
    unsigned j;
    if(s->bypass_policy!=FROST_BYPASS_KEEP_HISTORY)return 0;
    if(effect_smooth(s->wet,s->wet_target)!=s->wet)return 0;
    for(j=0;j<d->parameter_count;++j){
        if(d->parameters[j].flags&FROST_PARAM_STEPPED){if(s->current[j]!=s->target[j])return 0;}
        else if(effect_smooth(s->current[j],s->target[j])!=s->current[j])return 0;
    }
    return 1;
}
/* 27a: settled RV-6 runs the exact block body (parameters constant over the
 * block); the mix/validity sequence is the generic settled loop's. Like the
 * reverb chunk path, a fault discards the block and resets histories. */
FROST_NOINLINE FROST_HOT FROST_CORE FROST_COLD static unsigned rv6_process_settled(FrostInstance *s,float *x,unsigned count,float wet)
{
    float y[FROST_IR_BLOCK_MAX];unsigned base,m,n;
    for(base=0;base<count;base+=m){
        m=count-base;if(m>FROST_IR_BLOCK_MAX)m=FROST_IR_BLOCK_MAX;
        frost_active_rv6_block(&s->state.reverb_model,x+base,y,m,s->current);
        for(n=0;n<m;++n){float in=x[base+n];x[base+n]=in+wet*(y[n]-in);if(!frost_signal_valid(x[base+n]))return base+n;}
    }
    return count;
}
#ifdef frost_active_spring_block
/* 32e: settled SPRING through its block body; mix and validity as the
 * generic settled loop. External linkage (DSP boot layout rule); the short
 * per-block loop runs from dsp-data flash (LARGE is full), the block body
 * from LARGE. */
unsigned frost_spring_settled(FrostInstance *s,float *x,unsigned count,float wet);
FROST_NOINLINE FROST_HOT FROST_XCODE unsigned frost_spring_settled(FrostInstance *s,float *x,unsigned count,float wet)
{
    float y[64];unsigned base,m,n;
    for(base=0;base<count;base+=m){
        m=count-base;if(m>64u)m=64u;
        frost_active_spring_block(&s->state.reverb_model,x+base,y,m,s->current);
        for(n=0;n<m;++n){float in=x[base+n];x[base+n]=in+wet*(y[n]-in);if(!frost_signal_valid(x[base+n]))return base+n;}
    }
    return count;
}
#endif
/* 28a: settled loops for the simplest/common kernels. Same per-sample
 * arithmetic and order as the generic settled loop (kernel, then
 * in+wet*(y-in), then validity), but the kernel is compiled into the loop
 * instead of an indirect call per sample. FROST_OPAQUE keeps y's rounding
 * exactly as returned by a call. */
/* 31o: the settled loops' validity test on the IEEE bits: |x| <= 16 with x
 * finite and not NaN is exactly (bits & 0x7fffffff) <= bits(16.0f), since
 * NaN/Inf/|x|>16 all compare above it. Same pass/stop decision as
 * frost_signal_valid with one integer compare instead of FPU compares. Used
 * only by these LARGE-resident loops; frost_signal_valid is unchanged. */
static inline __attribute__((always_inline)) int settled_valid(float x)
{union {float f;uint32_t u;} v;v.f=x;return (v.u&0x7fffffffu)<=0x41800000u;}
/* A settled GAIN block repeats the same one-frame gain calculation. Keep
 * the validity check at each frame so the history stops on the fault. */
#if defined(FROST_OVERLAYS) && defined(FROST_LARGE_CODE) && defined(__arm__) && defined(GP5_FIRMWARE)
FROST_NOINLINE FROST_HOT FROST_XCODE_TAIL_APPEND static unsigned gain_settled_block(FrostInstance *s,float *x,unsigned count,float wet)
#else
FROST_NOINLINE FROST_HOT FROST_CORE FROST_AUDIO_RAM static unsigned gain_settled(FrostInstance *s,float *x,unsigned count,float wet)
#endif
{
    const float base=frost_db_to_gain(s->current[0]);
    const float gain=base+(base-base);
    const float bright=frost_gainboost_brightness(s->current[1]);
    const float lift=0.6f*bright;
    float history=s->state.gainboost.bright;
    unsigned n;
    for(n=0;n<count;++n){
        const float in=x[n];
        const float v=bright>0.001f?frost_gainboost_lift(&history,in,lift):in;
        float y=v*gain;
        FROST_OPAQUE(y);
        x[n]=in+wet*(y-in);
        if(!settled_valid(x[n]))break;
    }
    s->state.gainboost.bright=history;
    return n;
}
#if defined(FROST_OVERLAYS) && defined(FROST_LARGE_CODE) && defined(__arm__) && defined(GP5_FIRMWARE)
FROST_NOINLINE FROST_HOT FROST_CORE FROST_AUDIO_RAM static unsigned gain_settled(FrostInstance *s,float *x,unsigned count,float wet)
{
    if(!count){
        /* Keep the previous LARGE footprint. The dispatcher handles empty
         * blocks before selecting this path. */
        __asm__ volatile(".rept 40\n\tnop\n\t.endr");
        return 0;
    }
    return gain_settled_block(s,x,count,wet);
}
#endif
#define FROST_SETTLED_LOOP(name,expr) \
FROST_NOINLINE FROST_HOT FROST_CORE FROST_AUDIO_RAM static unsigned name##_settled(FrostInstance *s,float *x,unsigned count,float wet) \
{ \
    unsigned n;FrostEffectState *st=&s->state;const float *p=s->current; \
    for(n=0;n<count;++n){float in=x[n],y=(expr);FROST_OPAQUE(y);x[n]=in+wet*(y-in);if(!settled_valid(x[n]))return n;} \
    return count; \
}
FROST_SETTLED_LOOP(gate,gate_sample(st,in,p))
FROST_SETTLED_LOOP(eq,eq_sample(st,in,p))
FROST_SETTLED_LOOP(ds1,frost_ds1_sample(&st->drive,in,p))
/* 31h: CE-2 and DELAY settle in LARGE without the indirect table call. */
FROST_SETTLED_LOOP(ce2,frost_ce2_sample(&st->mod,in,p))
FROST_SETTLED_LOOP(delay,frost_delay_sample(st->delay,in,p))
#undef FROST_SETTLED_LOOP
/* NAM, the amp heads, CHORUS and others: settled blocks through the block kernel, then the
 * generic wet mix and validity sequence. No added latency. */
FROST_NOINLINE FROST_HOT FROST_AUDIO_RAM FROST_COLD static unsigned block_settled(FrostInstance *s,float *x,unsigned count,float wet,FrostBlockFn kernel)
{
    float y[64];unsigned base,m,n;
    for(base=0;base<count;base+=m){
        m=count-base;if(m>64u)m=64u;
        kernel(&s->state,x+base,y,m,s->current,0);
        for(n=0;n<m;++n){float in=x[base+n];x[base+n]=in+wet*(y[n]-in);if(!settled_valid(x[base+n]))return base+n;}
    }
    return count;
}
/* 31t: AMP while GAIN/LEVEL/wet are still smoothing (knob moves). The
 * per-sample path would call the oversampled model once per sample (about
 * twice the settled cost, measured AMP+IR 60k -> 101k instructions/block,
 * crackle with a DSP command on top). Same smoothing recurrences as
 * instance_step, advanced per sample; the model runs once per <= 64 samples
 * with GAIN and LEVEL ramped linearly from the chunk's start values (an
 * approximation of the per-sample exponential glide). */
/* Flash-resident (LARGE is full): only runs while a knob moves; the model work
 * itself is the loaded overlay kernel. */
/* External linkage keeps it out of the boot-adjacent region (DSP boot layout rule). */
unsigned frost_nam_ramped(FrostInstance *s,const FrostEffect *d,float *x,unsigned count);
FROST_NOINLINE FROST_HOT unsigned frost_nam_ramped(FrostInstance *s,const FrostEffect *d,float *x,unsigned count)
{
    float y[64],wet[64],p0[FROST_PARAMETERS+1];unsigned base,m,n,j;
    FrostBlockFn kernel=frost_nam_block_kernel;
    for(base=0;base<count;base+=m){
        m=count-base;if(m>64u)m=64u;
        for(j=0;j<=FROST_PARAMETERS;++j)p0[j]=s->current[j];
        for(n=0;n<m;++n){s->wet=effect_smooth(s->wet,s->wet_target);wet[n]=s->wet;}
        /* Independent recurrences: retain the exact m smoothing steps and
         * final values, reading each parameter's flash metadata only once. */
        for(j=0;j<d->parameter_count;++j){
            float value=s->current[j],target=s->target[j];
            if(d->parameters[j].flags&FROST_PARAM_STEPPED)value=target;
            else for(n=0;n<m;++n)value=effect_smooth(value,target);
            s->current[j]=value;
        }
        s->current[FROST_PARAMETERS]=s->wet_target;s->suspended=0;
        kernel(&s->state,x+base,y,m,s->current,p0);
        for(n=0;n<m;++n){float in=x[base+n];x[base+n]=in+wet[n]*(y[n]-in);if(!frost_signal_valid(x[base+n]))return base+n;}
    }
    return count;
}
#ifdef FROST_EDIT_BLOCKS
/* Edit blocks (31y9): while a knob moves (parameters or wet still smoothing),
 * most effects took the per-sample path: instance_step from flash and the
 * kernel through its wrapper, every sample. RV-6 even rebuilt its whole
 * set-up per sample. Measured in the emulator on the heavy chain: RV-6 edits
 * +50..70%, GE-9 +13%, OCD +6%, which is the editing overload on the pedal.
 * Here the smoothing recurrences run per sample exactly as instance_step's
 * (same end state), the wet ramp stays per sample, and the kernel runs with
 * the chunk's end parameters: the RV-6 block kernel, the resident overlay
 * kernel, or the plain sample function. Parameters move in 64-sample steps
 * (1.45 ms) along the same glide, like AMP's frost_nam_ramped. KEEP policy
 * only; CUT slots keep the per-sample path (suspension). */
unsigned frost_instance_edit(FrostInstance *s,const FrostEffect *d,float *x,unsigned count);
FROST_NOINLINE FROST_HOT FROST_AUDIO_RAM unsigned frost_instance_edit(FrostInstance *s,const FrostEffect *d,float *x,unsigned count)
{
    float y[64],wet[64];unsigned base,m,n,j;
    for(base=0;base<count;base+=m){
        m=count-base;if(m>64u)m=64u;
        for(n=0;n<m;++n){s->wet=effect_smooth(s->wet,s->wet_target);wet[n]=s->wet;}
        /* Independent recurrences: retain the exact m smoothing steps and
         * final values, reading each parameter's flash metadata only once. */
        for(j=0;j<d->parameter_count;++j){
            float value=s->current[j],target=s->target[j];
            if(d->parameters[j].flags&FROST_PARAM_STEPPED)value=target;
            else for(n=0;n<m;++n)value=effect_smooth(value,target);
            s->current[j]=value;
        }
        s->current[FROST_PARAMETERS]=s->wet_target;s->suspended=0;
#if defined(FROST_OVERLAYS)
        /* The block entry, where there is one: the sample entries are that block for one sample, set-up included, and
         * SHIMMER's set-up 64 times a block was over the block's time (pedal, 2026-12-23). */
        {FrostOvlKernel k=0;FrostBlockFn f=0;
        if(s->type<FROST_EFFECTS){k=frost_ovl_kernel[s->type];f=frost_ovl_block[s->type];}
        if(s->type>=FROST_DELUXE && s->type<=FROST_5150)f=frost_amphead_block_kernel;
        if(s->type==FROST_RV6)frost_active_rv6_block(&s->state.reverb_model,x+base,y,m,s->current);
#ifdef frost_active_spring_block
        else if(s->type==FROST_SPRING)frost_active_spring_block(&s->state.reverb_model,x+base,y,m,s->current);
#endif
        else if(f)f(&s->state,x+base,y,m,s->current,0);
        else{
            if(!k)k=(FrostOvlKernel)d->sample;
#if defined(__arm__) && defined(GP5_FIRMWARE)
            __asm__ volatile("nop.w\n\tnop.w\n\tnop.w\n\tnop.w\n\tnop.w");   /* keeps this function at its 544 bytes: later LARGE code must not move */
#endif
            for(n=0;n<m;++n)y[n]=k(&s->state,x[base+n],s->current);
        }}
#else
        if(s->type>=FROST_DELUXE && s->type<=FROST_5150 && frost_amphead_block_kernel)frost_amphead_block_kernel(&s->state,x+base,y,m,s->current,0);
        else if(s->type==FROST_RV6)frost_active_rv6_block(&s->state.reverb_model,x+base,y,m,s->current);
#ifdef frost_active_spring_block
        else if(s->type==FROST_SPRING)frost_active_spring_block(&s->state.reverb_model,x+base,y,m,s->current);
#endif
        else{
#ifdef FROST_OVERLAYS
            FrostOvlKernel k=s->type<FROST_EFFECTS?frost_ovl_kernel[s->type]:0;
            if(k){for(n=0;n<m;++n)y[n]=k(&s->state,x[base+n],s->current);}
            else
#endif
            for(n=0;n<m;++n)y[n]=d->sample(&s->state,x[base+n],s->current);
        }
#endif
        for(n=0;n<m;++n){float in=x[base+n];x[base+n]=in+wet[n]*(y[n]-in);if(!frost_signal_valid(x[base+n]))return base+n;}
    }
    return count;
}
#endif
#ifdef FROST_OVERLAYS
/* 31i: settled overlay kernels, called directly at their loaded LARGE copy
 * (same arithmetic as the generic settled loop through the wrapper). */
FROST_NOINLINE FROST_HOT FROST_AUDIO_RAM static unsigned ovl_settled(FrostInstance *s,float *x,unsigned count,float wet,FrostOvlKernel k)
{
    unsigned n;const float *p=s->current;
    for(n=0;n<count;++n){float in=x[n],y=k(&s->state,in,p);x[n]=in+wet*(y-in);if(!settled_valid(x[n]))return n;}
    return count;
}
#endif
/* Stage 2b Cabinet Override: while set, every IR block passes its input (changed
 * only at a silent route commit, engine/chain.c frost_chain_request_ir_bypass). */
unsigned frost_ir_bypass;
/* Tails (beta.10). Delays and reverbs that are switched off or fading. TAIL is
 * the last parameter of DIGI, BBD, TAPE, SPACE and SPRING (OFF by default; the
 * generic DELAY/REVERB have no switch and behave as OFF).
 *  TAIL OFF: the usual wet fade (KEEP path); once the wet level is below
 *   FROST_TAIL_CUT the block rests: state cleared, input passes, no DSP work.
 *  TAIL ON: the input to the effect fades out (FROST_TAIL_STEP per sample)
 *   while its output keeps playing at full level, so echoes and the reverb
 *   ring out; after FROST_TAIL_QUIET_BLOCKS quiet blocks the block rests.
 *   Switching on again fades the input back in.
 * suspended: 0 active, FROST_TAIL_REST resting, FROST_TAIL_QUIET+k k quiet
 * blocks of a ringing tail. Code in LARGE (FROST_AUDIO_RAM): it runs every
 * block a delay/reverb is off or fading (dsp-data flash cost ~8.6k cycles per
 * call on the pedal, 32w). */
#define FROST_TAIL_PASS 0xffffffffu
#define FROST_TAIL_REST 1u
#define FROST_TAIL_QUIET 2u
#define FROST_TAIL_QUIET_BLOCKS 345u      /* 0.5 s below the floor */
#define FROST_TAIL_FLOOR 3.0e-5f          /* about -90 dBFS */
#define FROST_TAIL_CUT 1.0e-4f
#define FROST_TAIL_STEP (1.0f/1024.0f)    /* 23 ms input fade */
#define FROST_TAIL_BLOCK 64u
unsigned frost_tail_process(FrostInstance *s,float *x,unsigned count);
/* LINESEL while it is not fully ON. Every other block passes its input when off; this one passes
 * silence on and puts its input in frost_line_tap. */
unsigned frost_linesel_off(FrostInstance *s,float *x,unsigned count);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE unsigned frost_linesel_off(FrostInstance *s,float *x,unsigned count)
{
    unsigned n;float g=s->wet,target=s->wet_target,p[2],t;
    if(count>FROST_SIDE_BLOCK)return FROST_TAIL_PASS;
    if(!(frost_line_used&1u)){for(n=0;n<FROST_SIDE_BLOCK;n+=4u){float *q=&frost_line_tap[n];q[0]=q[1]=q[2]=q[3]=0.0f;}frost_line_used|=1u;}
    p[0]=s->current[0];p[1]=s->current[1];
    if(g==0.0f && target==0.0f && effect_smooth(p[1],s->target[1])==p[1]){   /* OFF, nothing moving */
        const float out=p[1]*0.01f;
        s->current[0]=s->target[0];   /* not heard while OFF */
        for(n=0;n<count;++n){
            t=frost_line_tap[n]+x[n]*out;frost_line_tap[n]=t;x[n]=0.0f;
            if(!(t<=16.0f && t>=-16.0f)){frost_line_used=0;return n;}   /* a fault: nothing to collect */
        }
    }else for(n=0;n<count;++n){
        if(g<target){g+=FROST_LINESEL_STEP;if(g>target)g=target;}
        else if(g>target){g-=FROST_LINESEL_STEP;if(g<target)g=target;}
        p[0]=effect_smooth(p[0],s->target[0]);p[1]=effect_smooth(p[1],s->target[1]);
        t=frost_linesel_split(x[n],g,p,&frost_line_tap[n]);x[n]=t;
        if(!(t<=16.0f && t>=-16.0f && frost_line_tap[n]<=16.0f && frost_line_tap[n]>=-16.0f)){frost_line_used=0;return n;}
    }
    s->current[1]=p[1];if(g!=0.0f || target!=0.0f)s->current[0]=p[0];
    s->wet=g;s->current[FROST_PARAMETERS]=target;s->suspended=0;
    return count;
}
/* SPLIT, ON or OFF: path A goes into frost_split, the clean guitar into the next blocks. */
FROST_XCODE_TAIL_APPEND FROST_NOINLINE static unsigned frost_split_process(FrostInstance *s,float *x,unsigned count)
{
    const float *in=frost_chain_dry;float *a=frost_split.a;unsigned n;
    float g=s->wet,target=s->wet_target,p0=s->current[0],p1=s->current[1],p2=s->current[2],v;
    const float width=frost_stereo_output && frost_split.wide?0.01f:0.0f;
    if(!in || count>FROST_SIDE_BLOCK)return FROST_TAIL_PASS;
    if(g>=FROST_RAINSEL_ON)g=1.0f;
    if(frost_line_used&FROST_SPLIT_PENDING){   /* an earlier SPLIT: the sum of both paths is the new path A */
        float b=frost_split.b0,step=(frost_split.b1-b)*(1.0f/FROST_SIDE_BLOCK);
        for(n=0;n<count;++n){b+=step;x[n]=a[n]+x[n]*b;}
    }
    s->current[FROST_PARAMETERS]=target;s->suspended=0;
    frost_split.b0=p1*0.01f;frost_split.w0=p2*g*width;
    for(n=0;n<count;++n){
        if(g<target){g+=FROST_SPLIT_STEP;if(g>target)g=target;}
        else if(g>target){g-=FROST_SPLIT_STEP;if(g<target)g=target;}
        p0=effect_smooth(p0,s->target[0]);p1=effect_smooth(p1,s->target[1]);p2=effect_smooth(p2,s->target[2]);
        v=x[n]*p0*0.01f;a[n]=v;x[n]=in[n]*g;
        if(!(v<=16.0f && v>=-16.0f)){frost_line_used=0;return n;}
    }
    frost_split.b1=p1*0.01f;frost_split.w1=p2*g*width;
    s->current[0]=p0;s->current[1]=p1;s->current[2]=p2;s->wet=g==1.0f?FROST_RAINSEL_ON:g;
    frost_line_used|=FROST_SPLIT_PENDING;
    return count;
}
/* RAINSEL after a SPLIT: the two paths meet here. DRY is path A, WET is path B; OFF plays path A alone. */
FROST_XCODE_TAIL_APPEND FROST_NOINLINE static unsigned frost_split_join(FrostInstance *s,float *x,unsigned count)
{
    const float *a=frost_split.a;unsigned n;float g=s->wet,target=s->wet_target,p0=s->current[0],p1=s->current[1],d,e,wet;
    float b=frost_split.b0,bs=(frost_split.b1-b)*(1.0f/FROST_SIDE_BLOCK),w=frost_split.w0,ws=(frost_split.w1-w)*(1.0f/FROST_SIDE_BLOCK);
    const unsigned side=frost_side_used,wide=w!=0.0f || frost_split.w1!=0.0f;
    if(g>=FROST_RAINSEL_ON)g=1.0f;
    s->current[FROST_PARAMETERS]=target;s->suspended=0;
    for(n=0;n<count;++n){
        if(g<target){g+=FROST_RAINSEL_STEP;if(g>target)g=target;}
        else if(g>target){g-=FROST_RAINSEL_STEP;if(g<target)g=target;}
        p0=effect_smooth(p0,s->target[0]);p1=effect_smooth(p1,s->target[1]);b+=bs;w+=ws;
        wet=g*p1*0.01f;d=a[n]*(1.0f-g+g*p0*0.01f);e=x[n]*wet*b;x[n]=d+e;
        if(!(x[n]<=16.0f && x[n]>=-16.0f)){frost_line_used=0;return n;}
        if(side)frost_side[n]*=wet*b;
        if(wide)frost_side[n]=(side?frost_side[n]:0.0f)+w*g*(d-e);
        if(frost_line_used&1u)frost_line_tap[n]*=wet;
    }
    if(wide)frost_side_used=1u;
    s->current[0]=p0;s->current[1]=p1;s->wet=g==1.0f?FROST_RAINSEL_ON:g;frost_line_used&=~FROST_SPLIT_PENDING;
    return count;
}
/* RAINSEL, ON or OFF. */
FROST_XCODE_TAIL_APPEND FROST_NOINLINE static unsigned frost_rainsel_process(FrostInstance *s,float *x,unsigned count)
{
    const float *in=frost_chain_dry;unsigned n;float g=s->wet,target=s->wet_target,p0=s->current[0],p1=s->current[1],dry,wet,y;
    if(!in || count>FROST_SIDE_BLOCK)return FROST_TAIL_PASS;
    if(frost_line_used&FROST_SPLIT_PENDING)return frost_split_join(s,x,count);   /* effects/split */
    if(g>=FROST_RAINSEL_ON)g=1.0f;
    s->current[FROST_PARAMETERS]=target;s->suspended=0;
    if(g==target && effect_smooth(p0,s->target[0])==p0 && effect_smooth(p1,s->target[1])==p1){   /* nothing moving */
        dry=g!=0.0f?p0*0.01f:1.0f;wet=g!=0.0f?p1*0.01f:0.0f;
        for(n=0;n<count;++n){y=in[n]*dry+x[n]*wet;x[n]=y;if(!(y<=16.0f && y>=-16.0f))return n;}
        if(frost_side_used && wet!=1.0f)for(n=0;n<count;++n)frost_side[n]*=wet;
        if(frost_line_used && wet!=1.0f)for(n=0;n<count;++n)frost_line_tap[n]*=wet;
    }else for(n=0;n<count;++n){
        if(g<target){g+=FROST_RAINSEL_STEP;if(g>target)g=target;}
        else if(g>target){g-=FROST_RAINSEL_STEP;if(g<target)g=target;}
        p0=effect_smooth(p0,s->target[0]);p1=effect_smooth(p1,s->target[1]);
        dry=1.0f-g+g*p0*0.01f;wet=g*p1*0.01f;
        y=in[n]*dry+x[n]*wet;x[n]=y;
        if(!(y<=16.0f && y>=-16.0f))return n;
        if(frost_side_used)frost_side[n]*=wet;
        if(frost_line_used)frost_line_tap[n]*=wet;
    }
    s->current[0]=p0;s->current[1]=p1;s->wet=g==1.0f?FROST_RAINSEL_ON:g;
    return count;
}
/* The selectors and SPLIT: one call from frost_tail_process. */
unsigned frost_selector_process(FrostInstance *s,float *x,unsigned count);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE unsigned frost_selector_process(FrostInstance *s,float *x,unsigned count)
{return s->type==FROST_LINESEL?frost_linesel_off(s,x,count):s->type==FROST_SPLIT?frost_split_process(s,x,count):frost_rainsel_process(s,x,count);}
/* 1 when this block's TAIL switch is ON. */
FROST_AUDIO_RAM static unsigned frost_tail_on(const FrostInstance *s,const FrostEffect *d)
{
    switch(s->type){
    case FROST_TAPE:case FROST_DUALECHO:return s->target[6]>=0.5f;   /* TAIL, then QUALITY */
    case FROST_VERBITY2:return s->target[4]>=0.5f;   /* TAIL, then QUALITY */
    case FROST_LOFI:return s->target[5]>=0.5f;       /* TAIL, then QUALITY */
    case FROST_CLEARCOAT:return s->target[2]>=0.5f;   /* SELECT, MIX, TAIL */
    case FROST_DD3:case FROST_DM2:case FROST_RV6:case FROST_SPRING:case FROST_PINGPONG:case FROST_DUCKVERB:
        return d->parameter_count && s->target[d->parameter_count-1u]>=0.5f;
    default:return 0;
    }
}
/* Rest: clear the state, then run one silent sample so a reverb does its
 * deferred memory clear now (the block does no other work) rather than in the
 * first block after it is switched on again. */
FROST_XCODE static unsigned frost_tail_rest(FrostInstance *s,const FrostEffect *d,unsigned count)
{
    d->reset(&s->state);(void)d->sample(&s->state,0.0f,s->current);
    s->wet=0.0f;s->suspended=FROST_TAIL_REST;return count;
}
/* The end of a ringing block: rest after half a second of silence. Dsp-data flash tail (once a block): its
 * room in LARGE went to the LINESEL case of frost_tail_process. */
unsigned frost_tail_quiet(FrostInstance *s,unsigned count,unsigned quiet,float peak);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE unsigned frost_tail_quiet(FrostInstance *s,unsigned count,unsigned quiet,float peak)
{
    if(s->wet_target!=0.0f || s->wet!=0.0f){s->suspended=0;return count;}
    if(peak<FROST_TAIL_FLOOR){if(++quiet>=FROST_TAIL_QUIET_BLOCKS)return frost_tail_rest(s,frost_effect_find(s->type),count);}
    else quiet=0;
    s->suspended=quiet?FROST_TAIL_QUIET+quiet:0u;
    return count;
}
FROST_AUDIO_RAM unsigned frost_tail_process(FrostInstance *s,float *x,unsigned count)
{
    const FrostEffect *d;float g,target,peak=0.0f,in[FROST_TAIL_BLOCK],u[FROST_TAIL_BLOCK];unsigned n,r,quiet;
    if(s->type-FROST_LINESEL<=FROST_RAINSEL-FROST_LINESEL || s->type==FROST_SPLIT)return FROST_FAR(frost_selector_process)(s,x,count);
    if(!frost_type_is_delay(s->type) && !frost_type_is_reverb(s->type))return FROST_TAIL_PASS;
    d=frost_effect_find(s->type);target=s->wet_target;
    if(!d || count>FROST_TAIL_BLOCK){   /* never in a normal chain */
#if defined(__arm__) && defined(GP5_FIRMWARE)
        /* Keeps this function at its 0x254 bytes: later LARGE code must not move (frost_instance_process). */
        #define FROST_NOPS4 "nop\n\tnop\n\tnop\n\tnop\n\t"   /* spelled out: GCC counts .rept as one instruction and then jumps too far */
        __asm__ volatile(FROST_NOPS4 FROST_NOPS4 FROST_NOPS4 FROST_NOPS4 FROST_NOPS4 FROST_NOPS4 FROST_NOPS4 FROST_NOPS4 "nop");
#endif
        return FROST_TAIL_PASS;
    }
    if(!frost_tail_on(s,d)){
        if(target!=0.0f){if(s->suspended)s->suspended=0;return FROST_TAIL_PASS;}   /* on again: fresh state, wet ramps up */
        if(s->suspended==FROST_TAIL_REST)return count;
        if(s->wet>FROST_TAIL_CUT)return FROST_TAIL_PASS;                               /* the usual fade */
        return frost_tail_rest(s,d,count);
    }
    if(target==0.0f && s->suspended==FROST_TAIL_REST)return count;
    quiet=s->suspended>=FROST_TAIL_QUIET?s->suspended-FROST_TAIL_QUIET:0u;
    g=s->suspended==FROST_TAIL_REST?0.0f:s->wet;
    for(n=0;n<count;++n){
        if(g<target){g+=FROST_TAIL_STEP;if(g>target)g=target;}
        else if(g>target){g-=FROST_TAIL_STEP;if(g<target)g=target;}
        u[n]=in[n]=x[n]*g;
    }
    s->wet=s->wet_target=1.0f;                     /* full wet on the gated input: the normal block path */
    r=frost_instance_process(s,u,count);
    s->wet=g;s->wet_target=target;
    for(n=0;n<r;++n){float w=u[n]-in[n];x[n]+=w;if(w<0.0f)w=-w;if(w>peak)peak=w;}
    if(r<count){s->suspended=0;return r;}
    return frost_tail_quiet(s,count,quiet,peak);   /* its linker veneer takes the place of one fw_process no longer needs */
}
FROST_HOT FROST_CORE FROST_AUDIO_RAM unsigned frost_instance_process(FrostInstance *s,float *x,unsigned count)
{
    unsigned n;const FrostEffect *d=frost_effect_find(s->type);
    if(!d || (frost_ir_bypass && s->type==FROST_IR)){
#if defined(__arm__) && defined(GP5_FIRMWARE)
        /* Keeps this function at its 1248 bytes: 4 bytes less moved every later LARGE
         * function (chain loop, fw_process) and the whole pedal ran ~7k cycles slower
         * per block, even with an empty chain (2026-12-02). Never runs in a normal chain. */
        __asm__ volatile("nop.w\n\tnop.w");
#endif
        return count;
    }
#ifndef FROST_NO_TAILS   /* only host tests that compare block kernels with the per-sample reference */
    if(s->wet_target!=1.0f || s->wet!=1.0f){n=frost_tail_process(s,x,count);if(n!=FROST_TAIL_PASS)return n;}   /* beta.10 tails */
#endif
#ifdef FROST_IR_LINK
    if(frost_ir_remote && s->type==FROST_IR && count==FROST_IR_FFT_BLOCK && d->parameter_count==FROST_IR_PARAMETER_COUNT &&
       !(s->bypass_policy==FROST_BYPASS_CUT_AND_SUSPEND && s->wet==0.0f && s->wet_target==0.0f))
        {uint32_t t0=FROST_IRL_CLOCK();unsigned r=frost_instance_ir_remote(s,d,x);frost_ir_remote_cycles+=FROST_IRL_CLOCK()-t0;return r;}
#endif
    /* 31a: with an active FFT workspace only the FFT block path and the
     * per-sample path (which feeds the FFT window) keep both histories in
     * step; the direct block/pair kernels are not used. A CUT slot resting dry
     * takes the per-sample path (no FIR work); one resuming from suspension
     * first drops FFT histories left from before its reset. */
    if(s->type==FROST_IR && d->parameter_count==FROST_IR_PARAMETER_COUNT){
        FrostIRFFT *f=frost_ir_fft_of(s->state.ir);
        if(f && f->parts){
            if(s->suspended && f->dirty)frost_ir_fft_reset(s->state.ir);
            if(count==FROST_IR_FFT_BLOCK && !f->fill &&
               !(s->bypass_policy==FROST_BYPASS_CUT_AND_SUSPEND && s->wet==0.0f && s->wet_target==0.0f))
                return frost_instance_ir_fft(s,d,x);
            goto per_sample;
        }
    }
    if(s->type==FROST_IR && s->bypass_policy==FROST_BYPASS_KEEP_HISTORY && d->parameter_count==FROST_IR_PARAMETER_COUNT){
#if (defined(__arm__) && defined(GP5_FIRMWARE)) || defined(FROST_IR_LINK)
        /* 26a/31a target: an IR without the FFT workspace (a second IR) runs
         * the scalar path (bit-identical to the block/pair kernels); the block
         * FIR is host-only since 31a to free flash for the FFT. */
        goto per_sample;
#else
        if(count>=2 && count-1<=FROST_IR_BLOCK_MAX && frost_ir_block_fits(s->state.ir,count-1))
            return instance_ir_process_block(s,x,count);
        return instance_ir_process_pairs(s,d,x,count);
#endif
    }
    if(s->type==FROST_REVERB && s->bypass_policy==FROST_BYPASS_KEEP_HISTORY && d->parameter_count==4)
        return reverb_process(s,d,x,count);
    if(count && instance_settled(s,d)){
        float (*sample)(FrostEffectState *,float,const float *)=d->sample;float wet=s->wet;
        s->current[FROST_PARAMETERS]=s->wet_target;s->suspended=0;
        switch(s->type){
        case FROST_RV6:return rv6_process_settled(s,x,count,wet);
#ifdef frost_active_spring_block
        case FROST_SPRING:return frost_spring_settled(s,x,count,wet);
#endif
        case FROST_GAIN:return gain_settled(s,x,count,wet);
        case FROST_GATE:return gate_settled(s,x,count,wet);
        case FROST_EQ:return eq_settled(s,x,count,wet);
        case FROST_DS1:return ds1_settled(s,x,count,wet);
        case FROST_CE2:return ce2_settled(s,x,count,wet);
        case FROST_DELAY:return delay_settled(s,x,count,wet);
        case FROST_NAM:if(frost_nam_block_kernel)return block_settled(s,x,count,wet,frost_nam_block_kernel);break;
        case FROST_DELUXE:case FROST_TWIN:case FROST_AC30:case FROST_JC120:case FROST_JCM800:case FROST_RECTIFIER:case FROST_5150:
            if(frost_amphead_block_kernel)return block_settled(s,x,count,wet,frost_amphead_block_kernel);break;
        case FROST_SL100:if(frost_sl100_block_kernel)return block_settled(s,x,count,wet,frost_sl100_block_kernel);break;   /* beta.14 */
        /* 9-slot work: CHORUS settles through its block entry (bit-identical); overlay
         * types with a block entry (TS, DIGI, GE-9, drives) through frost_ovl_block. */
        case FROST_CHORUS:return block_settled(s,x,count,wet,frost_chorus_block);
        default:
#ifdef FROST_OVERLAYS
            if(s->type<FROST_EFFECTS && frost_ovl_block[s->type])return block_settled(s,x,count,wet,frost_ovl_block[s->type]);
            if(s->type<FROST_EFFECTS && frost_ovl_kernel[s->type])return ovl_settled(s,x,count,wet,frost_ovl_kernel[s->type]);
#endif
            break;
        }
        for(n=0;n<count;++n){
            float in=x[n],y=sample(&s->state,in,s->current);
            x[n]=in+wet*(y-in);if(!frost_signal_valid(x[n]))return n;
        }
        return count;
    }
    if(s->type==FROST_NAM && frost_nam_block_kernel && s->bypass_policy==FROST_BYPASS_KEEP_HISTORY)return frost_nam_ramped(s,d,x,count);
#ifdef FROST_EDIT_BLOCKS
    if(count && s->bypass_policy==FROST_BYPASS_KEEP_HISTORY && s->type!=FROST_NAM && s->type!=FROST_IR && s->type!=FROST_REVERB)
        return frost_instance_edit(s,d,x,count);
#endif
per_sample:
    for(n=0;n<count;++n){x[n]=instance_step(s,d,x[n]);if(!frost_signal_valid(x[n]))return n;}
    return count;
}
