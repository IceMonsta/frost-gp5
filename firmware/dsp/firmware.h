/* Muted effects-only diagnostic. NAM is absent, not reduced or substituted. */
#include "timing_watch.h"
#ifdef FROST_DSP_USAGE
#include "firmware/protocol/dsp_usage_wire.h"
#endif
#ifndef FROST_PROFILE_CLOCK
#if defined(__arm__)
#define FROST_PROFILE_CLOCK() (*(volatile uint32_t *)0xE0001004u)
#else
#define FROST_PROFILE_CLOCK() 0u /* native fixture, never physical cycles */
#endif
#endif
#define FROST_PROFILE_SLOT(slot,type,begin,end) frost_slot_load_note(slot,type,begin,end)
#define FROST_PROFILE_BLOCK(is_fallback) ((is_fallback)?++frost_load.current.fallback:++frost_load.current.profiled)
#define FROST_LIBRARY_KERNELS_LATE 1
#ifdef FROST_OVERLAYS
void frost_ovl_load(const void *chain);
int frost_ovl_fits(const unsigned *types);
static inline void frost_route_committed(const void *chain){frost_ovl_load(chain);frost_load_settle(&frost_load);}
#define FROST_ROUTE_COMMIT_HOOK(s) frost_route_committed(s)
/* Incremental route commit (B3): the silent commit block commits the route and
 * leaves the overlay work to the following silent commit blocks, one part each:
 * the plan up to the block map, then the block map and copy start, then the
 * copy, at most FROST_OVL_COPY_BLOCK bytes a block (engine/chain.c
 * frost_chain_silent_step, frost_route_commit_step below). From dsp-data flash
 * the planner and a 2 KB copy each took most of an audio period on the pedal
 * (2026-12-21 boot probe). Boot and every other commit do it all at once. */
#define FROST_OVL_COPY_BLOCK 1024u
unsigned frost_ovl_copy_step(unsigned budget);
unsigned frost_route_commit_step(unsigned budget);
extern unsigned frost_ovl_defer;
/* frost_ovl_defer: 0 plan and copy now; 1 plan now, copy in steps; 2 leave the
 * plan to the steps (the silent commit block); 3 plan now, leave the block map
 * and copy start to the next step. */
#define FROST_OVL_DEFER_COPY 1u
#define FROST_OVL_DEFER_PLAN 2u
#define FROST_OVL_DEFER_MAP 3u
#define FROST_ROUTE_COMMIT_DEFER(on) (frost_ovl_defer=(on)?FROST_OVL_DEFER_PLAN:0u)
#define FROST_ROUTE_COMMIT_STEP(budget) frost_ovl_copy_step(budget)   /* hands a pending plan or map to frost_route_commit_step */
#define FROST_ROUTE_ADMIT(types) frost_ovl_fits(types)   /* 32h: refuse chains the pool cannot hold */
/* Route writes admit through the LARGE helper directly (route_large.c); the
 * pinned flash entry stays for the preset path and the flash originals. */
__attribute__((pure)) int frost_ovl_fits_cached(const unsigned *types);
#define FROST_ROUTE_ADMIT_LARGE(types) frost_ovl_fits_cached(types)
#endif
#ifdef FROST_IR_LINK
#define FROST_IRL_REQUIRE_REMOTE 1       /* playable chains budget for controller IR */
#define FROST_IRL_CLOCK() REG(0xE0001004u)   /* DWT cycle counter */
/* IR-link exchange spacing below this counts as "near" in the link status (ir_link.h);
 * the block period is 278,494. FROST_IRL_MIN_GAP (skip sooner exchanges) is opt-in. */
#define FROST_IRL_NEAR_GAP 240000u
#define FROST_IRL_LAST_TOTAL() (frost_timing.records[FROST_TIMING_LAST].total)
#define FROST_EDIT_BLOCKS 1                     /* 31y9: block paths while knobs move */
#define FROST_LOAD_ADMIT 1                      /* 32i: refuse chains over the DSP budget (engine/load_budget.h) */
#define FROST_LINE_LATE_RELEASE 1378u          /* 31y14: overload mute releases after 2 s on time */
#endif
#include "engine/bundle.c"
#include "input.h"
#include "link_rx.h"
#include "link_tx.h"
#include "output.h"
#include "line_output.h"
#include "stack_watch.h"
#include "timing_watch.h"
#include "firmware/protocol/control.h"
#include "firmware/protocol/flash_hash_wire.h"
#include "firmware/protocol/fcm_wire.h"
#include "firmware/protocol/global_wire.h"
#include "firmware/protocol/expression_wire.h"
#include "firmware/protocol/tuner_wire.h"
#include "effects/common/frost_dsp.h"
unsigned frost_tuner_route(float *wet);
#include "global_eq.h"
#ifndef FROST_CONTROLLER_DELAY
#include "effects/tuner/tuner.c"
/* Stage 2c tuner: active = output muted, chain skipped, delay line borrowed. */
static FrostTuner frost_tuner;
/* External linkage (boot-adjacent layout rule); flash code, runs only while tuning. */
void frost_tuner_work(const float *dry,float *wet);
void frost_tuner_run(const float *dry,float *wet);
FROST_NOINLINE void frost_tuner_run(const float *dry,float *wet)
{
    FROST_FAR(frost_tuner_work)(dry,wet);
#if defined(__arm__) && defined(GP5_FIRMWARE)
    /* Keeps this function at its 44 bytes: later DSP flash code must not move. */
    __asm__ volatile(".rept 15\n\tnop\n\t.endr");
#endif
}
#endif
#ifdef FROST_FLASH_PROBE
#include "flash_probe.h"
#endif
#include "firmware/protocol/slots.c"
#include "firmware/protocol/route_large.c"
#include "firmware/protocol/preset_transfer.c"
#include "firmware/protocol/quick_preset.c"
#include "firmware/protocol/preset_read.c"
#include "firmware/protocol/policy.c"
#if defined(FROST_CONTROLLER_DELAY) && defined(GP5_LARGE)
static FrostChain frost_chain __attribute__((section(".frost_large_chain")));
#elif defined(GP5_LARGE)
/* 31b: chain state (slots, IR pool, buffers; 13.9 KB) lives in LARGE, the
 * data side of the RAM-resident audio path; VARS keeps code and control. */
static FrostChain frost_chain FROST_LARGE_WORKSPACE;
#else
static FrostChain frost_chain;
#endif
#include "ir_files.h"
#if defined(__arm__) && defined(GP5_FIRMWARE)
void frost_quick_clear_coefficients(float *out);
#endif
/* Built-in cabinets are prepared in the pending snapshot, before the route
 * fade. They are never replaced by a second post-recall IR transaction. */
#if defined(__arm__)
FROST_GAP_OR(__attribute__((section(".frost_quick_cold"),noinline)))
#endif
FROST_COLD int frost_quick_builtin(FrostPreset *p)
{
    unsigned i,j,b=0,taps=FROST_TEST_IR_STORED;
#ifndef FROST_IR_LINK
    if(taps>128u)taps=128u;
#endif
    for(i=0;i<FROST_SLOTS;++i)if(p->types[i]==FROST_IR){
        if(b>=FROST_PRESET_IRS)return 0;p->ir_taps[b]=taps;
        for(j=0;j<FROST_IR_MAX;++j){
#ifdef FROST_TEST_IR_Q15
            p->ir_coefficients[b][j]=j<taps?(float)frost_test_ir_q15[j]*frost_test_ir_q15_scale:0.0f;
#else
            p->ir_coefficients[b][j]=j<taps?frost_test_ir[j]:0.0f;
#endif
        }
        ++b;
    }
    /* Pending storage may contain a previous larger preset. Always initialize
     * unused assets; never inherit coefficients from an earlier request. */
    for(;b<FROST_PRESET_IRS;++b){
        p->ir_taps[b]=0;
#if defined(__arm__) && defined(GP5_FIRMWARE)
        frost_quick_clear_coefficients(p->ir_coefficients[b]);
#else
        for(j=0;j<FROST_IR_MAX;++j)p->ir_coefficients[b][j]=0.0f;
#endif
    }
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(FROST_USB_AUDIO) && defined(FROST_TEST_IR_Q15) && defined(FROST_IR_LINK)
    /* Keep the resident coefficient tables and initialized RAM image in place. */
    __asm__ volatile("b 1f\n\tnop\n1:");
#endif
    return 1;
}
#ifdef FROST_IR_LINK
/* The receive buffer aliases coefficient storage until expansion completes. */
#define FROST_IRL_ASSETS_BUSY (frost_ir_rx.state==FROST_IR_RECEIVING || frost_ir_rx.state==FROST_IR_VALIDATING || frost_ir_rx.state==FROST_IR_EXPANDING)
#include "ir_link.h"
#if FROST_IRL_QUIET_COMMAND == FROST_QUICK_COMMAND
#error IR status/quiet must not share the quick-preset opcode
#endif
#endif
#ifdef FROST_CONTROLLER_DELAY
#define FROST_TUNER_ACTIVE frost_remote_delay.tuner_active
#define FROST_TUNER_FREQ frost_remote_delay.tuner_freq
#define FROST_TUNER_CLARITY frost_remote_delay.tuner_clarity
#define FROST_TUNER_SEQ frost_remote_delay.tuner_seq
void frost_tuner_run(const float *dry,float *wet);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE void frost_tuner_run(const float *dry,float *wet)
{
    unsigned k;frost_irl_tuner_block(dry);
    for(k=0;k<GP5_BLOCK;++k)wet[k]=0.0f;
    (void)frost_tuner_route(wet);   /* the link exchange above still runs every block */
}
#else
#define FROST_TUNER_ACTIVE frost_tuner.active
#define FROST_TUNER_FREQ frost_tuner.freq
#define FROST_TUNER_CLARITY frost_tuner.clarity
#define FROST_TUNER_SEQ frost_tuner.seq
#endif
static FrostOutputMeter frost_output_meter;
static FrostInputMeter frost_input_meter;
/* 2026-12-19, the website's level meters: the peak since boot that version 1 of the input and output reads
 * reports, kept while version 2 reads windows (frost_meter_read). With overlays (the release image) the 8 bytes
 * are FrostOvlPlanCache.meter, the cache's last unused words, so no pinned LARGE address moves (2026-12-21). */
typedef struct {uint32_t input;float output;} FrostMeterHeld;
#ifndef FROST_OVERLAYS
static FrostMeterHeld frost_meter_held;
#endif
static FrostLinkRx frost_link_rx;
#ifdef GP5_LARGE
#ifndef FROST_CONTROLLER_DELAY
static FrostDelay frost_delay_workspace FROST_LARGE_WORKSPACE;
#endif
#ifdef FROST_LARGE_CODE
/* 31d: modulation buffers move to VARS so LARGE holds the library code. */
static FrostModulation frost_modulation_pool[FROST_MOD_WORKSPACES];
#else
static FrostModulation frost_modulation_pool[FROST_MOD_WORKSPACES] GP5_LARGE;
#endif
static FrostReverbWorkspace frost_reverb_workspace FROST_LARGE_WORKSPACE;
/* 31a: one FFT cabinet workspace (the first IR workspace); a second IR keeps
 * the direct form. 4.6 KB of the ~6 KB LARGE left by 30b. */
#if defined(FROST_IR_LINK)
/* Stage 4 (31y5): the IR runs on the controller; the DSP fallback is the
 * 128-tap direct form, so no FFT workspace (frees ~5.6 KB VARS + 4 KB LARGE). */
#elif defined(FROST_LARGE_CODE)
/* 31c: LARGE holds the audio code; the FFT workspace moves to VARS. */
static FrostIRFFT frost_ir_fft_workspace;
#else
static FrostIRFFT frost_ir_fft_workspace GP5_LARGE;
#endif
#else
static FrostIRFFT frost_ir_fft_workspace;
#ifndef FROST_CONTROLLER_DELAY
static FrostDelay frost_delay_workspace; /* native fixture, not target layout */
#endif
static FrostModulation frost_modulation_pool[FROST_MOD_WORKSPACES];
static FrostReverbWorkspace frost_reverb_workspace;
#endif
static FrostSlotProtocol slot_protocol;
#ifdef GP5_LARGE
/* Nine slots: pending preset and quick-request buffer live in LARGE; VARS is full.
 * Linked after every other LARGE object (2026-12-07): the overlay pool grew into its
 * old place, so the delay, reverb and chain state keep their addresses. */
#if defined(FROST_OVERLAYS) && defined(FROST_LARGE_CODE) && defined(__arm__) && defined(GP5_FIRMWARE)
static FrostPresetTransfer preset_transfer FROST_RAM_TAIL_APPEND;   /* LARGE tail, zeroed at start-up */
#else
static FrostPresetTransfer preset_transfer GP5_LARGE;
#endif
#else
static FrostPresetTransfer preset_transfer;
#endif
static uint32_t rejected,commands,sample_number;
#if defined(FROST_IR_FFT_SPLIT_SPECTRUM) && !(defined(FROST_IR_LINK) && defined(GP5_LARGE))
#ifdef GP5_LARGE
static float frost_ir_fft_spectrum[FROST_IR_FFT_PARTS][FROST_IR_FFT_SIZE] GP5_LARGE;
#else
static float frost_ir_fft_spectrum[FROST_IR_FFT_PARTS][FROST_IR_FFT_SIZE];
#endif
#endif
#ifdef FROST_OVERLAYS
/* 31i stock-style overlays. Each rarely used kernel is a position-independent
 * module linked in dsp-data flash (.ovl_<id>, verified by
 * build/library/ovl_check.py). On every route commit (all slots silent at the
 * fade midpoint, before any slot runs) the modules of the chain's types are
 * copied into this LARGE pool and the kernel table points at the copies. The
 * pool does NOT hold every six-module set (32d: six largest 10.9 KB), so
 * route and preset requests are admitted only when their module set fits
 * (frost_ovl_fits, the loader's own size arithmetic; FROST_SLOT_CHAIN_FULL
 * otherwise). Before the first load every entry is NULL and overlay types
 * pass their input; a module that still does not fit counts an overflow. */
#define FROST_OVL_POOL 10496u  /* NAM STANDARD antiderivative anti-aliasing and the fused NAM cascades: +448 (>= the NAM overlay's growth) so every chain that fit still fits; 10496 = 0xA4<<6 is a Thumb immediate like 10048, so the compare keeps its size and LARGE code does not move. The array is 32 bytes longer (unused): with preset_transfer moved to the LARGE tail, every LARGE object after the pool keeps its earlier address; a shift of +576 or +1024 there made route adds late on the pedal (2026-12-07). half-rate SPACE wrapper in LARGE: -64 (2026-12-01). nine slots: +2256 from the 750 ms delay ring (was 7856). 32l: was 8960; 256 bytes to frost_ovl_kernel; beta.10: 768 to the tail code (LARGE); drives2: 16 and BASS-era: 64 to frost_ovl_kernel (room for 16 more effects) */
static uint32_t frost_ovl_pool[(FROST_OVL_POOL+32u)/4u] FROST_LARGE_WORKSPACE;   /* + 32 unused: see FROST_OVL_POOL */
/* 2026-12-12: a second pool in the free end of LARGE, so no existing object moves. Pool offsets run on from the
 * first pool (FROST_OVL_POOL = the start of the second); a module never crosses from one into the other. The
 * first pool fills first: a chain that fitted it loads as before. */
#define FROST_OVL_POOL2 7168u
static uint32_t frost_ovl_pool2[FROST_OVL_POOL2/4u] FROST_RAM_LAST;
static inline __attribute__((always_inline)) uint8_t *frost_ovl_at(unsigned offset)
{return offset<FROST_OVL_POOL?(uint8_t *)frost_ovl_pool+offset:(uint8_t *)frost_ovl_pool2+(offset-FROST_OVL_POOL);}
#define FROST_OVL_MODULES(M) \
    M(ts,FROST_TS,frost_ts_sample) \
    M(bd2,FROST_BD2,frost_bd2_sample) \
    M(klon,FROST_KLON,frost_klon_sample) \
    M(bb,FROST_BLUESBREAKER,frost_bluesbreaker_sample) \
    M(ocd,FROST_OCD,frost_ocd_sample) \
    M(rat,FROST_RAT,frost_rat_sample) \
    M(distplus,FROST_DISTPLUS,frost_distplus_sample) \
    M(dynacomp,FROST_DYNACOMP,frost_dynacomp_sample) \
    M(compplus,FROST_COMPPLUS,frost_compplus_sample) \
    M(ge9,FROST_GE9,frost_ge9_sample) \
    M(ns2,FROST_NS2,frost_ns2_sample) \
    M(phase90,FROST_PHASE90,frost_phase90_sample) \
    M(univibe,FROST_UNIVIBE,frost_univibe_sample) \
    M(tr2,FROST_TR2,frost_tr2_sample) \
    M(mistress,FROST_MISTRESS,frost_mistress_sample) \
    M(m117,FROST_M117,frost_m117_sample) \
    M(vb2,FROST_VB2,frost_vb2_sample) \
    M(dd3,FROST_DD3,frost_dd3_sample) \
    M(dm2,FROST_DM2,frost_dm2_sample) \
    M(pog,FROST_POG,frost_octave_sample) \
    M(fcm,FROST_FCM,frost_fcm_sample) \
    M(drop,FROST_DROP,frost_drop_sample) \
    M(ns1x,FROST_NS1X,frost_ns1x_sample) \
    M(multiband,FROST_MULTIBAND,frost_multiband_sample) \
    M(hlpf,FROST_HLPF,frost_hlpf_sample) \
    M(autowah,FROST_AUTOWAH,frost_autowah_sample) \
    M(treble_boost,FROST_TREBLE_BOOST,frost_treble_boost_sample) \
    M(foxx,FROST_FOXX,frost_foxx_sample) \
    M(tape,FROST_TAPE,frost_tape_sample) \
    M(vintage_fuzz,FROST_VINTAGE_FUZZ,frost_vintage_fuzz_sample) \
    M(acoustic,FROST_ACOUSTIC,frost_acoustic_sample) \
    M(ampheads,FROST_DELUXE,frost_amphead_sample) \
    M(rotary,FROST_ROTARY,frost_rotary_sample) \
    M(ringmod,FROST_RINGMOD,frost_ringmod_sample) \
    M(crusher,FROST_CRUSHER,frost_crusher_sample) \
    M(harmtrem,FROST_HARMTREM,frost_harmtrem_sample) \
    M(muff,FROST_MUFF,frost_muff_sample) \
    M(swell,FROST_SWELL,frost_swell_sample) \
    M(cali_eq,FROST_CALI_EQ,frost_cali_eq_sample) \
    M(pingpong,FROST_PINGPONG,frost_pingpong_sample) \
    M(sl100,FROST_SL100,frost_sl100_sample)     M(sd1,FROST_SD1,frost_sd1_sample)     M(mt2,FROST_MT2,frost_mt2_sample)     M(hm2,FROST_HM2,frost_hm2_sample)     M(fz2,FROST_FZ2,frost_fz2_sample)     M(bass,FROST_BASS,frost_bass_sample)     M(wah,FROST_WAH,frost_wah_sample)     M(shimmer,FROST_SHIMMER,frost_shimmer_sample)     M(tapesat,FROST_TAPESAT,frost_tapesat_sample)     M(freeze,FROST_FREEZE,frost_freeze_sample)     M(reverse,FROST_REVERSE,frost_reverse_sample)     M(lofi,FROST_LOFI,frost_lofi_sample)     M(verbity2,FROST_VERBITY2,frost_verbity2_sample)     M(duckverb,FROST_DUCKVERB,frost_duckverb_sample) M(clearcoat,FROST_CLEARCOAT,frost_clearcoat_sample) M(clipper,FROST_CLIPPER,frost_clipper_sample) M(doubler,FROST_DOUBLER,frost_doubler_sample) M(dualecho,FROST_DUALECHO,frost_dualecho_sample) M(octavia,FROST_OCTAVIA,frost_octavia_sample) M(slicer,FROST_SLICER,frost_slicer_sample) M(opto,FROST_OPTO,frost_opto_sample)     M(timmy,FROST_TIMMY,frost_timmy_sample)     M(deess,FROST_DEESS,frost_deess_sample)     M(stutter,FROST_STUTTER,frost_stutter_sample)     M(tapestop,FROST_TAPESTOP,frost_tapestop_sample)     M(glitch,FROST_GLITCH,frost_glitch_sample)     M(fracture,FROST_FRACTURE,frost_fracture_sample)     M(autopan,FROST_AUTOPAN,frost_autopan_sample)     M(pitchdly,FROST_PITCHDLY,frost_pitchdly_sample)     M(ricochet,FROST_RICOCHET,frost_ricochet_sample)     M(filtramp,FROST_FILTRAMP,frost_filtramp_sample)     M(havoc,FROST_HAVOC,frost_havoc_sample)     M(bassdrv,FROST_BASSDRV,frost_bassdrv_sample)     M(freqout,FROST_FREQOUT,frost_freqout_sample)     M(point,FROST_POINT,frost_point_sample)     M(gatelope,FROST_GATELOPE,frost_gatelope_sample)     M(powersag,FROST_POWERSAG,frost_powersag_sample)     M(nasty,FROST_NASTY,frost_nasty_sample)     M(ensemble,FROST_ENSEMBLE,frost_ensemble_sample)     M(flutter,FROST_FLUTTER,frost_flutter_sample)     M(formant,FROST_FORMANT,frost_formant_sample) M(antdly,FROST_ANTDLY,frost_antdly_sample) M(bassamp,FROST_BASSAMP,frost_bassamp_sample) M(suboct,FROST_SUBOCT,frost_suboct_sample) M(basswah,FROST_BASSWAH,frost_basswah_sample) M(exciter,FROST_EXCITER,frost_exciter_sample) M(ampleads,FROST_JCM800,frost_amplead_sample) M(steps,FROST_STEPS,frost_steps_sample) M(synth,FROST_SYNTH,frost_synth_sample) M(whammy,FROST_WHAMMY,frost_whammy_sample) M(grain,FROST_GRAIN,frost_grain_sample) M(pad,FROST_PAD,frost_pad_sample) M(harmny,FROST_HARMNY,frost_harmny_sample) M(basseq,FROST_BASSEQ,frost_basseq_sample)
/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): the tail delays' kernels with the tail path, and
 * CLEARCOAT's, VERBITY2's, SHIMMER's and REVERSE's that leave them room, after every other module. A chain loads one of them instead of the type's own
 * module only while a tail delay shares the ring with an owner (frost_ovl_module_of); every other chain loads the
 * small modules, the sizes of before tail delays. 2026-12-20 (option 2): DUCKVERB's part plays from the reverb
 * workspace too; a chain loads it only while frost_ring_duck_moves takes a DUCKVERB off the ring. */
#define FROST_OVL_RING_MODULES(M) M(dm2_ring,FROST_DM2,frost_dm2_ring_sample) M(tape_ring,FROST_TAPE,frost_tape_ring_sample) M(pingpong_ring,FROST_PINGPONG,frost_pingpong_ring_sample) M(clearcoat_ring,FROST_CLEARCOAT,frost_clearcoat_ring_sample) M(verbity2_ring,FROST_VERBITY2,frost_verbity2_ring_sample) M(duckverb_ring,FROST_DUCKVERB,frost_duckverb_ring_sample) M(shimmer_ring,FROST_SHIMMER,frost_shimmer_ring_sample) M(reverse_ring,FROST_REVERSE,frost_reverse_ring_sample)
typedef char frost_side_block_matches[(GP5_BLOCK==FROST_SIDE_BLOCK)?1:-1];
#define FROST_OVL_EXTERN(id,type,fn) extern char __ovl_##id##_start[],__ovl_##id##_end[];
FROST_OVL_MODULES(FROST_OVL_EXTERN)
FROST_OVL_RING_MODULES(FROST_OVL_EXTERN)
#define FROST_OVL_ONE(id,type,fn) +1u
#define FROST_OVL_RING_FIRST (0u FROST_OVL_MODULES(FROST_OVL_ONE))   /* the row of the first ring part */
typedef struct {unsigned type;const char *start,*end;const void *entry;} FrostOvlModule;
#define FROST_OVL_ROW(id,type,fn) {type,__ovl_##id##_start,__ovl_##id##_end,(const void *)fn},
/* Read at boot to cache admission sizes, and on overlay loads. Kept in
 * dsp-data flash at its original address; DSP code flash has no room left. */
static const FrostOvlModule frost_ovl_modules[] FROST_XDATA={FROST_OVL_MODULES(FROST_OVL_ROW) FROST_OVL_RING_MODULES(FROST_OVL_ROW)};
/* A set of modules, one bit each (2026-12-14: 128 bits, was one uint64_t). 32-bit words: ctz and the bit tests stay inline. */
#define FROST_OVL_MASK_WORDS 4u
typedef struct {uint32_t w[FROST_OVL_MASK_WORDS];} FrostOvlSet;
#define FROST_OVL_HAS(set,m) (((set).w[(m)>>5]>>((m)&31u))&1u)
#define FROST_OVL_ADD(set,m) ((set).w[(m)>>5]|=UINT32_C(1)<<((m)&31u))
/* Boot-cached planner metadata. Defined after existing tail objects so their
 * addresses stay stable. Index zero denotes a resident/non-overlay type. */
#define FROST_OVL_MODULE_COUNT (sizeof frost_ovl_modules/sizeof frost_ovl_modules[0])
/* placed/copy_mask/at (2026-12-07, copy only what a route change needs): modules keep
 * their pool offsets across route changes, so a change copies only modules not already in
 * the pool. The XFLASH traffic of a full re-copy left every retained effect slow in the
 * first audible block (pedal: +88k on a BD2 add). Kept in this struct: a new object would
 * add a linker input section and reorder the LARGE veneers. */
/* 2026-12-14: the RAM copy of a module's row in 8 bytes instead of 16. Modules are linked 8-aligned below 0x80000
 * (tools/prepare_gp5.py stops the build otherwise). */
typedef struct {uint16_t start8;   /* address / 8 */
    uint16_t size;                 /* bytes, rounded up to 8 (the room it takes in a pool) */
    uint16_t entry;                /* the sample entry from the module's start, Thumb bit included */
    uint8_t type,unused;} FrostOvlRow;
typedef struct {uint8_t index[FROST_EFFECT_CAPACITY];FrostOvlRow modules[FROST_MODULE_CAPACITY];   /* index first: the admission loop reads it with the shortest load */
    uint16_t first;                         /* the first module the copy writes (at most FROST_OVL_MODULE_COUNT) */
    uint8_t block_map_type,block_map_bit;   /* a single TREM or DIGI change: its type and 1 + its module's bit in word 0 (0: none).
                                              * 2026-12-21: the two bytes of what was an unsigned `first`, since the meters took the last unused words */
    FrostOvlSet placed,copy_mask;           /* modules intact in the pool; modules the current copy writes */
    uint32_t loaded_inv_high[FROST_OVL_MASK_WORDS-2u];   /* frost_ovl_loaded_inv goes on here: VARS does not grow */
    uint16_t at[FROST_MODULE_CAPACITY];     /* pool offset of each placed module */
    FrostMeterHeld meter;                   /* the level meters' held peaks (frost_meter_held). Was uint32_t unused[2], which keeps
                                              * preset_transfer and all after it, frost_ovl_pool2 included, in place: 2026-12-16 was 72;
                                              * the 280 bytes went to modules[] and at[] (FROST_MODULE_CAPACITY 80 -> 108, 10 bytes a module);
                                              * 2026-12-21 the last 8 to the meters. No room is left here. */
} FrostOvlPlanCache;
/* The size is pinned: preset_transfer (0x1001C7E0) and frost_ovl_pool2 (0x1001CBE0) follow this object in LARGE. */
typedef char FrostOvlPlanCacheSize[(sizeof(FrostOvlPlanCache)==1252u)?1:-1];
extern FrostOvlPlanCache frost_ovl_plan_cache;
#define frost_meter_held (frost_ovl_plan_cache.meter)   /* the level meters' held peaks: see FrostMeterHeld */
/* The module of type t (1-based, 0: none) in a chain whose ring layout is `layout` (engine/metadata.h
 * frost_ring_layout): bit 0, a tail delay shares the ring with an owner, and the pair's types run their ring parts where
 * they have one (FROST_OVL_RING_MODULES); bit 1, a DUCKVERB plays from the reverb workspace, and DUCKVERB runs its part.
 * Else every type its own module. */
static inline __attribute__((always_inline)) unsigned frost_ovl_module_of(unsigned t,unsigned layout)
{
    unsigned i,m=frost_ovl_plan_cache.index[t];
    if(t==FROST_DUCKVERB?(layout&2u):(layout&1u) && frost_type_is_delay(t))
        for(i=FROST_OVL_RING_FIRST;i<FROST_OVL_MODULE_COUNT;++i)if(frost_ovl_plan_cache.modules[i].type==t){m=i+1u;break;}
    return m;
}
/* The ring layout of the chain's types (admission has already checked them). */
static inline __attribute__((always_inline)) unsigned frost_ovl_ring_layout(const unsigned *types)
{return frost_ring_layout(types,FROST_SLOTS);}
void frost_ovl_plan_load(const void *chain);
void frost_ovl_plan_init(void);
void frost_ovl_plan_copy_start(void);
uint32_t frost_ovl_overflows,frost_ovl_loaded_bytes;
uint64_t frost_ovl_loaded_inv; /* inverted set of the loaded modules: 0..63; the rest in frost_ovl_plan_cache.loaded_inv_high */
/* All seven amp-head types share one relocatable kernel. Local state carries
 * the voice, and every type gets an alias for both settled and ramped paths.
 * 2026-12-14: the module table was full (63, the six-bit index), so BASSAMP, SUBOCT and BASSWAH
 * lived in BASS's module and EXCITER in DEESS's. 2026-12-17: the table holds FROST_MODULE_CAPACITY
 * (108) modules and each of them has its own module again (rows 82-85, after FORMANT's 81), so a
 * chain with one of them copies only its code. Only the amp heads share a module. */
/* 2026-12-17: the clean amps (45-48) share DELUXE's module ampheads, the lead amps (49-51) JCM800's
 * module ampleads (row 86, amp_heads.c). */
FROST_LARGE_ONLY float frost_ovl_call(void *state,float x,const float *p,unsigned type)
{FrostOvlKernel k=frost_ovl_kernel[type];return k?k(state,x,p):x;}
/* Admission reads RAM only: the module of each type and its size are cached at boot.
 * Keep the original entry point in place; its tail helper does the work. */
typedef char FrostOverlayIndexBound[(FROST_OVL_MODULE_COUNT<=FROST_MODULE_CAPACITY && FROST_MODULE_CAPACITY<32u*FROST_OVL_MASK_WORDS)?1:-1];   /* bit 0 of `seen` below: no module */
int frost_ovl_fits_split(const unsigned *types);   /* overlay_plan.h: over the first pool, do two pools hold it? */
FROST_LARGE_ONLY FROST_NOINLINE int frost_ovl_fits_cached(const unsigned *types)
{
    unsigned i,need=0;uint32_t seen[FROST_OVL_MASK_WORDS]={1u};   /* index 0, a resident type, needs no room */
    for(i=0;i<FROST_SLOTS;++i){
        unsigned t=types[i],m;uint32_t bit;
        if(t>=FROST_EFFECTS)continue;
        m=frost_ovl_plan_cache.index[t];
#if defined(__arm__) && defined(GP5_FIRMWARE)
        __asm__("ror.w %0, %1, %2":"=r"(bit):"r"(1u),"r"(m));   /* a bit per index mod 32, no mask needed */
#else
        bit=UINT32_C(1)<<(m&31u);
#endif
        
        if(!(seen[m>>5]&bit)){seen[m>>5]|=bit;need+=frost_ovl_plan_cache.modules[m-1u].size;}
    }
#if defined(__arm__) && defined(GP5_FIRMWARE)
    {   /* Not a plain far call: GCC must still know that no float register and no memory changes, or the caller's
         * code changes size and moves the later LARGE functions. frost_ovl_fits_cached keeps the 0x70 bytes of before.
         * 2026-12-19: every write goes to the tail helper (overlay_plan.h), which also checks ANT DELAY's rule,
         * so the route code in LARGE stays as it was. */
        register unsigned r0 __asm__("r0")=(unsigned)(uintptr_t)types;
        register unsigned r1 __asm__("r1")=need;
        __asm__("movw r3, #:lower16:frost_ovl_admit_tail\n\tmovt r3, #:upper16:frost_ovl_admit_tail\n\tblx r3"
                         :"+r"(r0),"+r"(r1):"m"(*(const unsigned (*)[FROST_SLOTS])types):"r2","r3","ip","lr","cc");
        __asm__ volatile(".rept 6\n\tnop\n\t.endr");   /* the 0x70 bytes of before */
        return (int)r0;
    }
#else
    if(need<=FROST_OVL_POOL)return 1;
    return frost_ovl_fits_split(types);
#endif
}
FROST_GAP_OR() FROST_COLD int frost_ovl_fits(const unsigned *types)
{
#if defined(__arm__) && defined(GP5_FIRMWARE)
    int (*fits)(const unsigned *);
    __asm__("movw %0, #:lower16:frost_ovl_fits_cached\n\tmovt %0, #:upper16:frost_ovl_fits_cached" : "=r"(fits));
    /* Preserve beta.1's 0x54-byte entry point at 0x7db0. */
    __asm__ volatile(".rept 37\n\tnop\n\t.endr");
    return fits(types);
#else
    return frost_ovl_fits_cached(types);
#endif
}
/* 9-slot work: block entries of overlay types. A block entry lives in the same module as
 * the type's sample entry, so its loaded copy is at the loaded sample entry plus the
 * same distance. Dsp-data flash (runs once per route change; DSP code flash is full). */
#define FROST_OVL_BLOCKS(B) B(FROST_DELUXE,frost_amphead_sample,frost_amphead_block) B(FROST_JCM800,frost_amplead_sample,frost_amplead_block) B(FROST_BD2,frost_bd2_sample,frost_bd2_block) B(FROST_KLON,frost_klon_sample,frost_klon_block) B(FROST_BLUESBREAKER,frost_bluesbreaker_sample,frost_bluesbreaker_block) B(FROST_RAT,frost_rat_sample,frost_rat_block) B(FROST_DISTPLUS,frost_distplus_sample,frost_distplus_block) B(FROST_TS,frost_ts_sample,frost_ts_block) B(FROST_DD3,frost_dd3_sample,frost_dd3_block) B(FROST_GE9,frost_ge9_sample,frost_ge9_block) B(FROST_OCD,frost_ocd_sample,frost_ocd_block) B(FROST_CALI_EQ,frost_cali_eq_sample,frost_cali_eq_block) B(FROST_SD1,frost_sd1_sample,frost_sd1_block) B(FROST_MT2,frost_mt2_sample,frost_mt2_block) B(FROST_HM2,frost_hm2_sample,frost_hm2_block) B(FROST_FZ2,frost_fz2_sample,frost_fz2_block) B(FROST_TAPE,frost_tape_sample,frost_tape_block) B(FROST_DM2,frost_dm2_sample,frost_dm2_block) B(FROST_WAH,frost_wah_sample,frost_wah_block) B(FROST_SHIMMER,frost_shimmer_sample,frost_shimmer_block) B(FROST_TAPESAT,frost_tapesat_sample,frost_tapesat_block) B(FROST_FREEZE,frost_freeze_sample,frost_freeze_block) B(FROST_REVERSE,frost_reverse_sample,frost_reverse_block) B(FROST_LOFI,frost_lofi_sample,frost_lofi_block) B(FROST_VERBITY2,frost_verbity2_sample,frost_verbity2_block) B(FROST_DUCKVERB,frost_duckverb_sample,frost_duckverb_block) B(FROST_CLEARCOAT,frost_clearcoat_sample,frost_clearcoat_block) B(FROST_CLIPPER,frost_clipper_sample,frost_clipper_block) B(FROST_DOUBLER,frost_doubler_sample,frost_doubler_block) B(FROST_DUALECHO,frost_dualecho_sample,frost_dualecho_block) B(FROST_OCTAVIA,frost_octavia_sample,frost_octavia_block) B(FROST_SLICER,frost_slicer_sample,frost_slicer_block) B(FROST_OPTO,frost_opto_sample,frost_opto_block) B(FROST_POG,frost_octave_sample,frost_octave_block) B(FROST_DROP,frost_drop_sample,frost_drop_block) B(FROST_ACOUSTIC,frost_acoustic_sample,frost_acoustic_block) B(FROST_VINTAGE_FUZZ,frost_vintage_fuzz_sample,frost_vintage_fuzz_block) B(FROST_UNIVIBE,frost_univibe_sample,frost_univibe_block) B(FROST_MUFF,frost_muff_sample,frost_muff_block) B(FROST_BASSAMP,frost_bassamp_sample,frost_bassamp_block) B(FROST_SUBOCT,frost_suboct_sample,frost_suboct_block) B(FROST_BASSWAH,frost_basswah_sample,frost_basswah_block) B(FROST_HLPF,frost_hlpf_sample,frost_hlpf_block) B(FROST_TIMMY,frost_timmy_sample,frost_timmy_block) B(FROST_DEESS,frost_deess_sample,frost_deess_block) B(FROST_EXCITER,frost_exciter_sample,frost_exciter_block) B(FROST_STUTTER,frost_stutter_sample,frost_stutter_block) B(FROST_TAPESTOP,frost_tapestop_sample,frost_tapestop_block) B(FROST_GLITCH,frost_glitch_sample,frost_glitch_block) B(FROST_FRACTURE,frost_fracture_sample,frost_fracture_block) B(FROST_AUTOPAN,frost_autopan_sample,frost_autopan_block) B(FROST_PITCHDLY,frost_pitchdly_sample,frost_pitchdly_block)     B(FROST_RICOCHET,frost_ricochet_sample,frost_ricochet_block) B(FROST_FILTRAMP,frost_filtramp_sample,frost_filtramp_block) B(FROST_FORMANT,frost_formant_sample,frost_formant_block) B(FROST_HAVOC,frost_havoc_sample,frost_havoc_block) B(FROST_BASSDRV,frost_bassdrv_sample,frost_bassdrv_block) B(FROST_PHASE90,frost_phase90_sample,frost_phase90_block) B(FROST_TR2,frost_tr2_sample,frost_tr2_block) B(FROST_MISTRESS,frost_mistress_sample,frost_mistress_block) B(FROST_M117,frost_m117_sample,frost_m117_block) B(FROST_VB2,frost_vb2_sample,frost_vb2_block) B(FROST_NS1X,frost_ns1x_sample,frost_ns1x_block) B(FROST_MULTIBAND,frost_multiband_sample,frost_multiband_block) B(FROST_AUTOWAH,frost_autowah_sample,frost_autowah_block) B(FROST_FOXX,frost_foxx_sample,frost_foxx_block) B(FROST_ROTARY,frost_rotary_sample,frost_rotary_block) B(FROST_RINGMOD,frost_ringmod_sample,frost_ringmod_block) B(FROST_HARMTREM,frost_harmtrem_sample,frost_harmtrem_block) B(FROST_SWELL,frost_swell_sample,frost_swell_block) B(FROST_FREQOUT,frost_freqout_sample,frost_freqout_block) B(FROST_POINT,frost_point_sample,frost_point_block) B(FROST_GATELOPE,frost_gatelope_sample,frost_gatelope_block) B(FROST_POWERSAG,frost_powersag_sample,frost_powersag_block) B(FROST_NASTY,frost_nasty_sample,frost_nasty_block) B(FROST_ENSEMBLE,frost_ensemble_sample,frost_ensemble_block) B(FROST_FLUTTER,frost_flutter_sample,frost_flutter_block) B(FROST_ANTDLY,frost_antdly_sample,frost_antdly_block) B(FROST_STEPS,frost_steps_sample,frost_steps_block) B(FROST_SYNTH,frost_synth_sample,frost_synth_block) B(FROST_WHAMMY,frost_whammy_sample,frost_whammy_block) B(FROST_GRAIN,frost_grain_sample,frost_grain_block) B(FROST_PAD,frost_pad_sample,frost_pad_block) B(FROST_HARMNY,frost_harmny_sample,frost_harmny_block) B(FROST_BASSEQ,frost_basseq_sample,frost_basseq_block)
#define FROST_OVL_RING_BLOCKS(B) B(FROST_DM2,frost_dm2_ring_sample,frost_dm2_ring_block) B(FROST_TAPE,frost_tape_ring_sample,frost_tape_ring_block) B(FROST_CLEARCOAT,frost_clearcoat_ring_sample,frost_clearcoat_ring_block) B(FROST_VERBITY2,frost_verbity2_ring_sample,frost_verbity2_ring_block) B(FROST_DUCKVERB,frost_duckverb_ring_sample,frost_duckverb_ring_block) B(FROST_SHIMMER,frost_shimmer_ring_sample,frost_shimmer_ring_block) B(FROST_REVERSE,frost_reverse_ring_sample,frost_reverse_ring_block)   /* the ring parts' (PING has no block entry) */
typedef struct {unsigned type;const void *sample,*block;} FrostOvlBlockRow;
#define FROST_OVL_BLOCK_ROW(type,sample,block) {type,(const void *)sample,(const void *)block},
static const FrostOvlBlockRow frost_ovl_block_rows[] FROST_XDATA={FROST_OVL_BLOCKS(FROST_OVL_BLOCK_ROW)};
static const FrostOvlBlockRow frost_ovl_ring_block_rows[] FROST_XDATA={FROST_OVL_RING_BLOCKS(FROST_OVL_BLOCK_ROW)};
void frost_ovl_map_blocks(void);
FROST_XCODE void frost_ovl_map_blocks(void)
{
    unsigned i;
    for(i=0;i<FROST_EFFECTS;++i)frost_ovl_block[i]=0;
    for(i=0;i<sizeof frost_ovl_block_rows/sizeof frost_ovl_block_rows[0];++i){
        const FrostOvlBlockRow *r=&frost_ovl_block_rows[i];FrostOvlKernel k=frost_ovl_kernel[r->type];
        if(k)frost_ovl_block[r->type]=(FrostBlockFn)((uintptr_t)k+((uintptr_t)r->block-(uintptr_t)r->sample));
    }
    /* A tail delay beside an owner, or a DUCKVERB off the ring, runs its ring part (frost_ovl_plan_load loaded it):
     * that module's block entry. */
    for(i=0;i<sizeof frost_ovl_ring_block_rows/sizeof frost_ovl_ring_block_rows[0];++i){
        const FrostOvlBlockRow *r=&frost_ovl_ring_block_rows[i];FrostOvlKernel k=frost_ovl_kernel[r->type];
        if(k && (r->type==FROST_DUCKVERB?frost_duckverb_rev!=0:frost_ring_owner!=0))frost_ovl_block[r->type]=(FrostBlockFn)((uintptr_t)k+((uintptr_t)r->block-(uintptr_t)r->sample));
    }
    frost_ts_block_kernel=frost_ovl_block[FROST_TS];frost_dd3_block_kernel=frost_ovl_block[FROST_DD3];   /* keeps the VARS placeholders */
}
/* Copy state of the pool frost_ovl_load planned (it decides the module set,
 * the pool offsets and every kernel pointer; only the bytes are copied here).
 * Zeroed at start-up, after every existing LARGE object, so nothing moves. */
typedef struct {uint32_t active,module,offset;uint8_t *pos;} FrostOvlCopy;
/* active: 0 idle, 1 copying; while a silent commit defers it, 2 the plan and
 * 3 the block map and copy start are still to run (frost_route_commit_step). */
#define FROST_OVL_COPYING 1u
#define FROST_OVL_PLAN_PENDING 2u
#define FROST_OVL_MAP_PENDING 3u
static FrostOvlCopy frost_ovl_copy FROST_RAM_TAIL;
unsigned frost_ovl_defer FROST_RAM_TAIL;   /* FROST_OVL_DEFER_*: what frost_ovl_load leaves to the steps */
/* Copies at most `budget` bytes (rounded down to words) of the planned modules,
 * in the loader's order and with its offsets and overflow rule. Returns 1 while
 * bytes remain; budget 0 only reports. Word copies: the old single memcpy read
 * dsp-data flash byte by byte inside one audio block (31y5 route-change spike). */
FROST_XCODE_TAIL FROST_COLD __attribute__((noinline)) unsigned frost_ovl_copy_step(unsigned budget)
{
    FrostOvlCopy *c=&frost_ovl_copy;
    const unsigned modules=sizeof frost_ovl_modules/sizeof frost_ovl_modules[0];
#if defined(__arm__) && defined(GP5_FIRMWARE)
    __asm__ volatile("nop");
#endif
    /* A plan or block map still to run (silent route commit): its own step. */
    if(c->active>=FROST_OVL_PLAN_PENDING)return FROST_FAR(frost_route_commit_step)(budget);
    /* copy_start and partial copies leave the cursor on a nonempty fitting
     * module, or at the end. Reporting needs no descriptor access. */
    if(!budget){
        if(c->active && c->module<modules)return 1u;
        if(c->active){c->active=0;__asm__ volatile("dsb\nisb" ::: "memory");}
        return 0u;
    }
    while(c->active && c->module<modules){
        const FrostOvlModule *o=&frost_ovl_modules[c->module];unsigned n=(unsigned)(o->end-o->start);
        if(!FROST_OVL_HAS(frost_ovl_plan_cache.copy_mask,c->module)){++c->module;c->offset=0;continue;}
        c->pos=frost_ovl_at(frost_ovl_plan_cache.at[c->module]);   /* the planner placed it: it fits */
        {const uint8_t *src=(const uint8_t *)o->start+c->offset;uint8_t *dst=c->pos+c->offset;
         unsigned words=(n-c->offset)/4u;
         if(words>budget/4u)words=budget/4u;
         if(words){const uint8_t *stop=src+4u*words;
#if defined(__arm__) && defined(GP5_FIRMWARE)
             /* Pool offsets and flash starts are word-aligned. Copy four words
              * at a time without changing the per-block byte allowance. */
             if(words>=4u){
                 const uint8_t *group_end=src+4u*(words&~3u);
                 __asm__ volatile(
                     "1: ldmia %[src]!, {r4-r7}\n\t"
                     "stmia %[dst]!, {r4-r7}\n\t"
                     "cmp %[src], %[end]\n\t"
                     "bne 1b"
                     : [src] "+&r"(src),[dst] "+&r"(dst)
                     : [end] "r"(group_end)
                     : "r4","r5","r6","r7","cc","memory");
             }
#endif
             for(;src!=stop;src+=4u,dst+=4u){
                 uint32_t w;__builtin_memcpy(&w,src,4u);__builtin_memcpy(dst,&w,4u);
             }}
         c->offset+=4u*words;budget-=4u*words;
         if(n-c->offset<4u && budget>=4u)while(c->offset<n){c->pos[c->offset]=o->start[c->offset];++c->offset;}}
        if(c->offset<n)return 1;
        ++c->module;c->offset=0;
    }
    if(c->active){c->active=0;__asm__ volatile("dsb\nisb" ::: "memory");}
    return 0;
}
/* Starts the copy of the pool frost_ovl_load just planned: all of it now,
 * unless a silent route commit defers it to frost_ovl_copy_step. */
void frost_ovl_copy_start(void);
FROST_XCODE_TAIL __attribute__((noinline)) void frost_ovl_copy_start(void)
{
#if defined(__arm__) && defined(GP5_FIRMWARE)
    void (*start)(void);
    __asm__("movw %0, #:lower16:frost_ovl_plan_copy_start\n\tmovt %0, #:upper16:frost_ovl_plan_copy_start" : "=r"(start));
    /* Skip the padding: it keeps the later flash addresses (the 2026-12-21
     * commit-step hand-off in frost_ovl_copy_step took 20 bytes of it). */
    __asm__ volatile("b 1f\n\t.rept 12\n\tnop\n\t.endr\n1:");
    start();
#else
    frost_ovl_plan_copy_start();
#endif
}
FROST_COLD FROST_NOINLINE void frost_ovl_load(const void *chain)
{
#if defined(__arm__) && defined(GP5_FIRMWARE)
    void (*load)(const void *);
    __asm__("movw %0, #:lower16:frost_ovl_plan_load\n\tmovt %0, #:upper16:frost_ovl_plan_load" : "=r"(load));
    /* Retain beta.1's 0x1c8 bytes at 0x8c18 without executing the padding. */
    __asm__ volatile("b 1f\n\t.rept 222\n\tnop\n\t.endr\n1:");
    load(chain);
#else
    frost_ovl_plan_load(chain);
#endif
}
#endif
#ifdef FROST_LINE_TEST
#if !defined(FROST_AUDIO_ADC) || FROST_AUDIO_ADC != 1
#error Line test requires real ADC input
#endif
static FrostLineOutput line_output;
static const unsigned frost_bench_mute=0;
/* Live edits are allowed: route/type/position/policy/preset changes fade through
 * silence in the engine. Only IR length is admitted here: every IR slot (active or
 * pending) must use 1..128 taps, the longest direct FIR timed on the pedal, or
 * up to the configured FFT capacity (256, or opt-in 512 taps). Anything
 * heavier is caught by the post-open LATE latch. */
FROST_HOT static unsigned frost_line_ir_ok(const FrostInstance *slot)
{
    const FrostIR *ir=slot->state.ir;
    if(slot->type!=FROST_IR)return 1;
    if(!ir || ir->taps<1)return 0;
#ifdef FROST_IR_LINK
    return ir->taps<=FROST_IR_MAX;   /* local fallback reads at most FROST_IR_LOCAL_TAPS */
#else
    {const FrostIRFFT *f=frost_ir_fft_of(ir);return ir->taps<=(f && f->parts?FROST_IR_FFT_PARTS*FROST_IR_FFT_BLOCK:128u);}
#endif
}
FROST_HOT static unsigned frost_line_route_ok(void)
{
    unsigned i;
    for(i=0;i<FROST_SLOTS;++i)if(!frost_line_ir_ok(&frost_chain.slots[i]))return 0;
    return 1;
}
#else
static const unsigned frost_bench_mute=1;
#endif
/* Stage 2b global input gain (linear; the audio path glides to the target). */
static float frost_in_gain=1.0f,frost_in_gain_target=1.0f;
/* Expression pedal input volume (expression_wire.h kind 2): pedal position 0..1 (target,
 * written by the command), the ramp toward it, its step per block and the blocks since
 * the target last changed. Set in fw_init (LARGE is zeroed at start-up). */
typedef struct {float target,last,ramp,step,blocks;} FrostExprVolume;
#ifdef GP5_LARGE
static FrostExprVolume frost_expr_volume __attribute__((section(".frost_ram_last.expr")));   /* after frost_ovl_pool2: no LARGE address moves */
#else
static FrostExprVolume frost_expr_volume;
#endif
#define FROST_EXPR_RAMP_MIN 4.0f    /* blocks: ~6 ms */
#define FROST_EXPR_RAMP_MAX 28.0f   /* blocks: ~41 ms */
/* Once per block. Like the WAH position (effects/wah/wah.c), a 7-bit pedal arrives as
 * steps at irregular times, so each new position starts a straight ramp lasting as long
 * as it took to arrive (6..41 ms): a swell is a continuous motion, not a staircase. The
 * input gain glide in fw_process then rounds the corners. Square taper, 1 = unity. */
/* Resident flash, external linkage: no LARGE address moves (fw_process keeps its 0x538 bytes) and
 * nothing lands ahead of default_handler. One call per block. */
float frost_expr_volume_gain(void);
FROST_NOINLINE float frost_expr_volume_gain(void)
{
    FrostExprVolume *v=&frost_expr_volume;float t=v->target,r;
    if(t!=v->last){v->step=(t-v->ramp)/(v->blocks<FROST_EXPR_RAMP_MIN?FROST_EXPR_RAMP_MIN:v->blocks);v->last=t;v->blocks=0.0f;}
    if(v->blocks<FROST_EXPR_RAMP_MAX)v->blocks+=1.0f;
    r=v->ramp+v->step;
    if((v->step>0.0f && r>=t) || (v->step<0.0f && r<=t)){r=t;v->step=0.0f;}
    v->ramp=r;return r*r;
}
static int32_t frost_global_gain_ddb;static uint32_t frost_global_mode;
static float frost_bypass_mix;
/* Continue the chain/IR transport while crossfading to dry. Tuner and numeric
 * safety mutes take priority. No effect targets or histories are replaced. */
FROST_DSP_RAM static void frost_bypass_blend(const float *dry,float *wet)
{
    unsigned i;float target=(frost_global_mode&FROST_GLOBAL_BYPASS)?1.0f:0.0f;
    float mix=frost_bypass_mix,step=(target-mix)/(float)GP5_BLOCK;
    for(i=0;i<GP5_BLOCK;++i){mix+=step;wet[i]+=mix*(dry[i]-wet[i]);}
    frost_bypass_mix=target;
}
/* After the last block: add what an OFF LINE SELECTOR sent straight to the output, with the chain's own route
 * fade (phase and position at the start of the block, as engine/chain.c frost_chain_fade_block), then the
 * global bypass. */
void frost_output_blend(const float *dry,float *wet,unsigned phase,unsigned position);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE void frost_output_blend(const float *dry,float *wet,unsigned phase,unsigned position)
{
    unsigned i;
    if(frost_line_used&FROST_SPLIT_PENDING){   /* effects/split: path A joins path B; wet and the side already carry the route fade */
        float b=frost_split.b0,bs=(frost_split.b1-b)*(1.0f/GP5_BLOCK),w=frost_split.w0,ws=(frost_split.w1-w)*(1.0f/GP5_BLOCK),g=1.0f,gs=0.0f;
        const unsigned side=frost_side_used,wide=w!=0.0f || frost_split.w1!=0.0f;
        if(phase==FROST_ROUTE_OUT){g=(float)(FROST_ROUTE_FADE-position)*(1.0f/FROST_ROUTE_FADE);gs=-1.0f/FROST_ROUTE_FADE;}
        else if(phase==FROST_ROUTE_IN){g=(float)position*(1.0f/FROST_ROUTE_FADE);gs=1.0f/FROST_ROUTE_FADE;}
        else if(phase!=FROST_ROUTE_IDLE)g=0.0f;   /* WARM: silent */
        for(i=0;i<GP5_BLOCK;++i){
            float a,e;g+=gs;b+=bs;w+=ws;a=frost_split.a[i]*g;e=wet[i]*b;wet[i]=a+e;
            if(side)frost_side[i]*=b;
            if(wide)frost_side[i]=(side?frost_side[i]:0.0f)+w*(a-e);
        }
        if(wide)frost_side_used=1u;
    }
    if(!(frost_line_used&1u))frost_line_used=0;
    if(frost_line_used){
        if(phase==FROST_ROUTE_IDLE)for(i=0;i<GP5_BLOCK;++i)wet[i]+=frost_line_tap[i];
        else for(i=0;i<GP5_BLOCK;++i){
            float g=0.0f;   /* WARM: silent */
            if(phase==FROST_ROUTE_OUT)g=(float)(FROST_ROUTE_FADE-1u-position-i)*(1.0f/FROST_ROUTE_FADE);
            else if(phase==FROST_ROUTE_IN)g=(float)(position+1u+i)*(1.0f/FROST_ROUTE_FADE);
            wet[i]+=g*frost_line_tap[i];
        }
        frost_line_used=0;
    }
    if((frost_global_mode&FROST_GLOBAL_BYPASS) || frost_bypass_mix>0.0f){
        frost_bypass_blend(dry,wet);
        /* beta.14 stereo: the side follows the bypass (fully bypassed: fw_process drops it) */
        if(frost_side_used && frost_bypass_mix>0.0f && frost_bypass_mix<1.0f)for(i=0;i<GP5_BLOCK;++i)frost_side[i]*=1.0f-frost_bypass_mix;
    }
}
/* beta.14 stereo: the side follows processing bypass (frost_output_blend) and the output EQ. */
void frost_output_side(void);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE void frost_output_side(void)
{
    if(frost_chain.faults || frost_bypass_mix>=1.0f)frost_side_used=0;
    else if(frost_global_eq.active)frost_global_eq_side(frost_side,GP5_BLOCK);
}
#ifdef FROST_OVERLAYS
/* Called by fw_init before admission is exposed. Reinitialization also
 * rebuilds the table; no lazy initialization in the command/audio path. */
FROST_XCODE_TAIL FROST_NOINLINE void frost_ovl_init(void)
{
#if defined(__arm__) && defined(GP5_FIRMWARE)
    void (*init)(void);
    __asm__("movw %0, #:lower16:frost_ovl_plan_init\n\tmovt %0, #:upper16:frost_ovl_plan_init" : "=r"(init));
    /* Retain the cheap-admission 0xa4-byte tail entry. */
    __asm__ volatile("b 1f\n\t.rept 76\n\tnop\n\t.endr\n1:");
    init();
#else
    frost_ovl_plan_init();
#endif
}
#endif
FROST_COLD static void fw_init(void)
{
    frost_bypass_mix=0.0f;frost_global_eq_init();
    frost_expr_volume.target=frost_expr_volume.last=frost_expr_volume.ramp=1.0f;frost_expr_volume.step=0.0f;frost_expr_volume.blocks=FROST_EXPR_RAMP_MAX;
    frost_in_gain=frost_in_gain_target=1.0f;frost_global_gain_ddb=0;frost_global_mode=0;frost_stereo_output=0;
#ifdef FROST_CONTROLLER_DELAY
    FROST_TUNER_ACTIVE=0;
#else
    frost_tuner_stop(&frost_tuner);
#endif
    frost_ir_file_init();
    frost_ir_bypass=0;frost_ir_bypass_pending=2u;
#ifdef FROST_IR_LINK
    frost_ir_remote=1;frost_ir_remote_pending=2u;frost_ir_remote_fn=frost_irl_stream;frost_irl_init();
    frost_chain_commit_alone=1;   /* 31y14: commit in its own silent block */
#endif
#ifdef FROST_IR_RAM
    __asm__ volatile("dsb\nisb" ::: "memory");
#endif
#ifdef FROST_LINE_TEST
    frost_line_output_init(&line_output);
#if defined(__arm__) && defined(__ARM_FP)
    /* Flush-to-zero (FPSCR.FZ, bit 24): subnormal results/inputs become signed zero.
     * Decaying gate/reverb/delay states otherwise sit in the subnormal range in
     * silence; measured on the GP-5 as default chain + reverb ~255k cycles/block in
     * silence versus ~180k while playing. Affects only |x| < 2^-126. Polled DSP, no
     * FPU use in interrupts, so the setting persists in thread mode. */
    {uint32_t fpscr;__asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));fpscr|=1u<<24;__asm__ volatile("vmsr fpscr, %0" : : "r"(fpscr));}
#endif
#endif
    frost_timing_init(&frost_timing);
    unsigned i;frost_tx_init(&frost_link_tx);frost_rx_init(&frost_link_rx);frost_input_init(&frost_input_meter);frost_output_init(&frost_output_meter);frost_meter_held.input=0u;frost_meter_held.output=0.0f;frost_chain_init(&frost_chain);rejected=commands=sample_number=0;
#if !(defined(FROST_IR_LINK) && defined(GP5_LARGE))
#ifdef FROST_IR_FFT_SPLIT_SPECTRUM
    frost_ir_fft_workspace.spectrum=frost_ir_fft_spectrum;
#endif
    (void)frost_ir_bind_fft(&frost_chain.ir_pool[0],&frost_ir_fft_workspace); /* = frost_chain_bind_ir_fft(...,1) before start */
#endif
#ifndef FROST_CONTROLLER_DELAY
    (void)frost_chain_bind_delay(&frost_chain,&frost_delay_workspace);
#endif
    (void)frost_chain_bind_modulation(&frost_chain,frost_modulation_pool);
    (void)frost_chain_bind_reverb(&frost_chain,&frost_reverb_workspace);
    for(i=0;i<FROST_SETTING_COUNT;++i)
        (void)frost_control_set(&frost_chain,i,(uint32_t)frost_settings[i].control.initial);
#ifdef FROST_LINE_TEST
    /* 31a: a baked cabinet longer than the 128-tap default boots at its full
     * length when the FFT path serves it (baked with its own end fade). */
#ifdef FROST_IR_LINK
    /* Stage 4: full length stays in the coefficients (mirrored to the
     * controller); the local fallback reads only the first 128 taps. */
    if(FROST_TEST_IR_STORED>128u)
#else
    if(FROST_TEST_IR_STORED>128u && FROST_TEST_IR_STORED<=FROST_IR_FFT_PARTS*FROST_IR_FFT_BLOCK)
#endif
        (void)frost_test_ir_load(&frost_chain,FROST_IR,FROST_TEST_IR_STORED);
#endif
    frost_slots_init(&slot_protocol);
    frost_preset_transfer_init(&preset_transfer);
#ifdef FROST_OVERLAYS
#if defined(__arm__) && defined(GP5_FIRMWARE)
    {void (*init)(void);
     __asm__("movw %0, #:lower16:frost_ovl_init\n\tmovt %0, #:upper16:frost_ovl_init" : "=r"(init));
     init();}
    /* Preserve fw_init's beta.1 size (0x25c) and every following symbol. */
    __asm__ volatile(".rept 2\n\tnop\n\t.endr");
#else
    frost_ovl_init();
#endif
    frost_ovl_load(&frost_chain);
#endif
}
#include "recall_gate.h"
#ifdef FROST_LINE_TEST
#include "fault_recovery.h"
#endif
FROST_HOT FROST_CORE __attribute__((noinline)) FROST_AUDIO_RAM static void fw_process(const int32_t *in,int32_t *left,int32_t *right)
{
    float dry[GP5_BLOCK],wet[GP5_BLOCK],side[GP5_BLOCK],g=frost_in_gain,dg=0.0f,target=FROST_FAR(frost_expr_volume_gain)();unsigned i;   /* no new veneer in LARGE */
    unsigned recall=frost_chain.recall_token,phase=frost_chain.transition,position=frost_chain.fade_position;
    frost_side=side;   /* beta.14: this block's stereo side signal (engine/stereo.h) */
    /* The tuner (output muted anyway) hears the full input, so it works with the pedal at heel. */
    target=frost_in_gain_target*(FROST_TUNER_ACTIVE?1.0f:target);
    /* Glide toward the target, ramped across the block (an expression volume sweep must not step). */
    if(g!=target){float d=target-g,g1=d<1e-4f && d>-1e-4f?target:g+0.25f*d;dg=(g1-g)*(1.0f/(float)GP5_BLOCK);frost_in_gain=g1;}
    for(i=0;i<GP5_BLOCK;++i){
        float input=frost_input_sample(&frost_input_meter,in[i]);
#ifdef FROST_AUDIO_ADC
        g+=dg;dry[i]=input*g;++sample_number;
#else
        (void)input;(void)dg;dry[i]=(float)((int)((sample_number++)&255u)-128)*0.001f;
#endif
    }
    /* Nonzero fault counter = silent. The guarded core returns independently of
     * saturation. Line-test builds resume after a numeric fault unless faults
     * repeat or the output never opened (fault_recovery.h); other builds stay
     * silent until initialization. */
#ifdef FROST_IR_LINK
    /* Before the shed/latch decision: a shed block must skip ALL processing
     * (31y2/31y4 had this inside the else and kept processing shed blocks). */
    frost_irl_block_begin();
#endif
    frost_side_used=0;   /* beta.14: set again by a stereo effect in this block's chain run */
#ifdef FROST_LINE_TEST
    if(!frost_line_route_ok())frost_line_latch(&line_output,FROST_LINE_ROUTE);
    if(frost_line_late(&line_output,GP5_LATE_BLOCKS,frost_chain.transition!=FROST_ROUTE_IDLE) || line_output.flags)
        {   /* shed one block after a late, or latched (fault_recovery.h) */
#if defined(__arm__) && defined(GP5_FIRMWARE)
            /* Address in movw/movt, call through a register: no linker veneer
             * and no literal-pool word, so this branch keeps the 12 bytes of the
             * old zeroing loop and every later LARGE/dsp-data address (and the
             * hot rest of this function) stays where beta.1 had it. */
            void (*shed)(float *);
            __asm__("movw %0, #:lower16:frost_line_shed\n\tmovt %0, #:upper16:frost_line_shed" : "=r"(shed));
            shed(wet);
#else
            frost_line_shed(wet);
#endif
        }
    else
#endif
    if(FROST_TUNER_ACTIVE){
#ifdef FROST_CONTROLLER_DELAY
        FROST_FAR(frost_tuner_run)(dry,wet);
#else
        frost_tuner_run(dry,wet);
#endif
    }
    else if(frost_chain.faults){for(i=0;i<GP5_BLOCK;++i)wet[i]=0.0f;}
    else {
        frost_chain_dry=dry;   /* effects/rainsel */
        (void)frost_chain_process_guarded(&frost_chain,dry,wet,GP5_BLOCK,0);
        if(!frost_chain.faults && ((frost_global_mode&FROST_GLOBAL_BYPASS) || frost_bypass_mix>0.0f || frost_line_used)){
            FROST_FAR(frost_output_blend)(dry,wet,phase,position);
        }
        if(!frost_chain.faults && frost_global_eq.active && !frost_global_eq_block(wet,GP5_BLOCK)){++frost_chain.faults;for(i=0;i<GP5_BLOCK;++i)wet[i]=0.0f;}
        if(frost_side_used)FROST_FAR(frost_output_side)();
#if defined(__arm__) && defined(GP5_FIRMWARE)
        /* Keeps fw_process at its 0x538 bytes (later LARGE code must not move); jumped over. */
        __asm__ volatile("b 1f\n\t.rept 43\n\tnop\n\t.endr\n1:");   /* 87 before the expression volume ramp call (+88 B) */
#endif
    }
#ifdef FROST_IR_LINK
    frost_irl_block_end();
#endif
    if(recall)frost_recall_gate(wet,side,GP5_BLOCK,phase,position,frost_side_used);
    for(i=0;i<GP5_BLOCK;++i){
#ifdef FROST_LINE_TEST
        if(frost_side_used){left[i]=frost_output_pack(wet[i]+frost_side[i]);right[i]=frost_output_pack(wet[i]-frost_side[i]);}
        else if(frost_global_mode&FROST_GLOBAL_BALANCED){left[i]=frost_output_pack(wet[i]);right[i]=frost_output_pack(-wet[i]);}
        else left[i]=right[i]=frost_output_pack(wet[i]);
#else
        (void)frost_output_sample(&frost_output_meter,wet[i]);
        left[i]=right[i]=0;
#endif
    }
#ifdef FROST_LINE_TEST
    if(frost_chain.faults)frost_line_latch(&line_output,FROST_LINE_NUMERIC);
    /* Keep float headroom through the master stage. fw_output_block performs
     * conversion/metering after VOL and latches any invalid boundary samples.
     * Ordinary finite clipping remains recoverable; numeric faults do not. */
    if(line_output.flags)for(i=0;i<GP5_BLOCK;++i)left[i]=right[i]=0;
#endif
}
#ifdef FROST_LINE_TEST
#ifdef FROST_USB_AUDIO
#include "media_audio.h"
#endif
/* Out of line so the boot rehearsal warms the same instructions the DMA path runs. */
FROST_HOT FROST_CORE __attribute__((noinline)) static void fw_output_block(const int32_t *left,const int32_t *right,
                            volatile uint32_t *out_left,volatile uint32_t *out_right,uint32_t requested)
{
#ifdef FROST_USB_AUDIO
 frost_media_output(left,right,out_left,out_right,requested);
#else
 frost_line_render(&line_output,&frost_output_meter,left,right,out_left,out_right,GP5_BLOCK,requested);
#endif
}
#endif
/* Boot only, before DMA/clock/interface enable. Exercise the same out-of-line
 * processing function, discard private scratch outputs, then restore normal
 * initial histories/settings/meters/phase/protocol/trace. Never repaint stack.
 * Memory clobber keeps the rehearsal observable to the optimizing compiler.
 * Reinitialization may alter instruction residency: timing remains unproven. */
__attribute__((unused,noinline)) static void fw_prepare(void)
{
    int32_t input[GP5_BLOCK]={0},left[GP5_BLOCK],right[GP5_BLOCK];uint32_t faults;
    fw_process(input,left,right);
#ifdef FROST_LINE_TEST
    /* Rehearse the output stage too, into private scratch at level0. */
    {uint32_t scratch_left[GP5_BLOCK],scratch_right[GP5_BLOCK];
     fw_output_block(left,right,scratch_left,scratch_right,0);}
#endif
    __asm__ volatile("" ::: "memory");
    faults=frost_chain.faults;
#ifdef FROST_LINE_TEST
    {uint32_t flags=line_output.flags;fw_init();frost_line_latch(&line_output,flags);}
#else
    fw_init();
#endif
    frost_chain.faults=faults; /* Never hide a failed rehearsal by reinitializing. */
}
#ifdef FROST_CONTROL_SCHEDULER
/* Slot edits and quick-recall completion polls: same replies/counters as the
 * general handler, without bringing the large flash dispatcher into cache. */
FROST_CTL_RAM static void frost_slot_command_ram(const uint8_t *p,uint32_t n)
{
    uint8_t reply[FROST_SLOT_REPLY_BYTES];uint32_t status;unsigned bytes=FROST_SLOT_REPLY_BYTES;
    if((n==12u || n==16u) && p[0]==0x4d && p[1]==0x7f){
        status=n==16u?quick_preset_prepare(&preset_transfer,&slot_protocol,&frost_chain,p,reply):quick_preset_status(&preset_transfer,&slot_protocol,&frost_chain,p,reply);bytes=FROST_QUICK_REPLY_BYTES;
        if(status!=FROST_SLOT_APPLIED && status!=FROST_SLOT_REPLAYED && status!=FROST_SLOT_ACCEPTED)++rejected;
    }else{
    frost_slots_command(&slot_protocol,&frost_chain,p,n,reply);
    status=frost_wire_get32(reply+12);
    if(status==FROST_SLOT_APPLIED && frost_wire_get32(p+12)!=FROST_SLOT_GET){
        ++commands;
    }else if(status!=FROST_SLOT_APPLIED && status!=FROST_SLOT_REPLAYED)++rejected;
    }
    send_frame(reply,bytes);
}
#endif
/* Route writes (0x7f42): the main loop sends them here directly, like slot
 * edits, instead of through handle() and the flash dispatcher. Parsing,
 * admission, staging and the reply run from LARGE copies (route_large.c); on
 * the pedal the flash path cost 84-112k cycles between audio blocks (F2 probe,
 * 2026-12-07) and made removals late. fw_command keeps the flash originals so
 * DSP code flash keeps its layout (moving them shifted per-block IR-link code
 * and cost ~11k cycles per block, F3a 2026-12-07). */
void frost_route_write_large(const uint8_t *p,uint32_t n);
FROST_LARGE_ONLY FROST_NOINLINE void frost_route_write_large(const uint8_t *p,uint32_t n)
{
    uint8_t reply[FROST_ROUTE_WRITE_REPLY_BYTES];uint32_t status;
    frost_route_command_large(&slot_protocol,&frost_chain,p,n,reply);
    status=frost_wire_get32(reply+12);
    if(status==FROST_SLOT_ACCEPTED || status==FROST_SLOT_APPLIED)++commands;
    else if(status!=FROST_SLOT_REPLAYED)++rejected;
    gp5_reply(reply,sizeof(reply));
}
/* Tuner off: it used the delay ring as its own buffer, so what is there now is not audio.
 * Clear the ring and reset every block that works on it (FREEZE, VERBITY2, SHIMMER, the
 * delays...): without this they played the tuner's data back as a loud noise (2026-12-15).
 * 2026-12-16: every other block starts again from silence too, as after a fault or a preset
 * load. The chain stood still while tuning, so a reverb tail, a gate held open or a compressor's
 * gain were frozen where the tuner found them and came back at once after its 3 ms fade.
 * And the input level goes straight back to the volume pedal's: the tuner listens at full
 * level, and the glide down from there let the first ~20 ms through at full volume with the
 * pedal at heel. And whatever the chain plays first comes back under the master output's own
 * ~370 ms ramp from silence (the one the output opens with), so nothing can come back at full
 * level at once: a user still heard a loud burst with FREEZE, SHIMMER and VERBITY2 (2026-12-16).
 * Dsp-data flash tail, called far: fw_command (just before audio_poll) keeps its size. */
void frost_tuner_ring_back(void);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE void frost_tuner_ring_back(void)
{
    unsigned i;float r=frost_expr_volume.ramp;
#ifndef FROST_CONTROLLER_DELAY
    uint32_t *w=(uint32_t *)(void *)frost_delay_workspace.line.pcm;
    for(i=0;i<(unsigned)(sizeof(frost_delay_workspace.line)/4u);++i)w[i]=0u;
    frost_delay_reset(&frost_delay_workspace);
#endif
    for(i=0;i<FROST_SLOTS;++i)frost_instance_reset_history(&frost_chain.slots[i]);   /* delay blocks first need theirs: the ring is new */
    frost_in_gain=frost_in_gain_target*r*r;   /* = fw_process's target without the tuner */
#ifdef FROST_LINE_TEST
    line_output.gain=0u;   /* safety net: the master output ramps back up from silence over ~370 ms (frost_line_render) */
#endif
}
/* The input (0x7f36) and output (0x7f35) meters. Version 1 reads the peak since boot, as before. Version 2
 * (2026-12-19, the website's level meters, web/live.js) reads the peak since the previous version-2 read and
 * starts the next window; its reply is version 1's layout with version 2 in it. The window's peak is folded
 * into frost_meter_held first, so version-1 readers (tools/probe_input.py, the audible monitor) see no change.
 * Cold tail code, called far: the audio path and every existing flash function stay as they were. */
void frost_meter_read(uint32_t cmd,const uint8_t *p,unsigned n,uint8_t *reply);
FROST_XCODE_TAIL_APPEND FROST_NOINLINE void frost_meter_read(uint32_t cmd,const uint8_t *p,unsigned n,uint8_t *reply)
{
    uint8_t q[12];unsigned i,window=p && n==12u && frost_wire_get32(p+4)==2u;
    if(window){for(i=0;i<12u;++i)q[i]=p[i];q[4]=1u;p=q;}   /* answered by the version-1 reader, then marked 2 */
    if(cmd==FROST_INPUT_COMMAND){
        FrostInputMeter m=frost_input_meter;
        if(!window && frost_meter_held.input>m.peak)m.peak=frost_meter_held.input;
        frost_input_read(&m,frost_bench_mute,p,n,reply);
        if(window && frost_wire_get32(reply+12)==FROST_SLOT_APPLIED){
            if(frost_input_meter.peak>frost_meter_held.input)frost_meter_held.input=frost_input_meter.peak;
            frost_input_meter.peak=0u;
        }
    }else{
        FrostOutputMeter m=frost_output_meter;
        if(!window && frost_meter_held.output>m.peak)m.peak=frost_meter_held.output;
        frost_output_read(&m,frost_chain.faults,frost_bench_mute,FROST_AUDIO_SOURCE,p,n,reply);
        if(window && frost_wire_get32(reply+12)==FROST_SLOT_APPLIED){
            if(frost_output_meter.peak>frost_meter_held.output)frost_meter_held.output=frost_output_meter.peak;
            frost_output_meter.peak=0.0f;
        }
    }
    if(window)frost_wire_put32(reply+4,2u);
}
static int fw_command(uint32_t cmd,const uint8_t *p,uint32_t n)
{
    unsigned i,b;
    if(cmd==FROST_EXPRESSION_COMMAND){   /* expression pedal (WAH position or input volume): store only (expression_wire.h) */
        uint8_t reply[FROST_EXPRESSION_REPLY_BYTES]={0x52,0x7f,FROST_EXPRESSION_REPLY_BYTES,0};uint32_t status=FROST_SLOT_BAD_FRAME;
        uint32_t kind=p && n==FROST_EXPRESSION_REQUEST_BYTES?gp5_get32(p+4):0u;
        if(p && n==FROST_EXPRESSION_REQUEST_BYTES && p[0]==0x52 && p[1]==0x7f && p[2]==FROST_EXPRESSION_REQUEST_BYTES && !p[3] && (kind==1u || kind==2u)){
            uint32_t v=gp5_get32(p+8);
            if(v>127u)status=FROST_SLOT_BAD_VALUE;
            else {if(kind==1u)frost_expression_q=v+1u;else frost_expr_volume.target=(float)v*(1.0f/127.0f);status=FROST_SLOT_APPLIED;}
        }
        for(b=0;b<4;++b)reply[4+b]=(uint8_t)(status>>(8*b));
        gp5_reply(reply,sizeof reply);return 1;
    }
    if(cmd==FROST_LINE_COMMAND){
        uint8_t reply[48];uint32_t v[11]={1,0,FROST_SLOT_BAD_FRAME};
        if(p && n>=12)v[1]=frost_wire_get32(p+8);
        if(p && n==12 && p[0]==0x3b && p[1]==0x7f && p[2]==12 && !p[3]){
            v[2]=frost_wire_get32(p+4)!=1?FROST_SLOT_BAD_VERSION:!v[1]?FROST_SLOT_BAD_REQUEST_ID:FROST_SLOT_APPLIED;
        }
        if(v[2]==FROST_SLOT_APPLIED){
#ifdef FROST_LINE_TEST
            v[3]=1;v[4]=FROST_LINE_CAP_Q16;v[5]=line_output.gain;v[6]=line_output.flags;v[8]=line_output.requested;
            v[10]=line_output.flags || !line_output.gain;
#else
            v[10]=1;
#endif
            v[7]=frost_chain.faults;v[9]=FROST_AUDIO_SOURCE;
        }
        reply[0]=0x3b;reply[1]=0x7f;reply[2]=48;reply[3]=0;
        for(i=0;i<11;++i)frost_wire_put32(reply+4+4*i,v[i]);gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_LINK_TX_COMMAND){
        uint8_t reply[48];frost_tx_read(&frost_link_tx,FROST_AUDIO_SOURCE,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_LOAD_COMMAND){
        uint8_t reply[48];frost_load_read(&frost_load,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_SLOT_LOAD_COMMAND){
        uint8_t reply[FROST_SLOT_LOAD_BYTES];frost_slot_load_read(&frost_load,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_SERVICE_COMMAND){
        uint8_t reply[48];frost_service_read(&frost_timing,&frost_service,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_TIMING_COMMAND){
        uint8_t reply[48];
        frost_timing_read(&frost_timing,frost_bench_mute,FROST_AUDIO_SOURCE,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_STACK_COMMAND){
        uint8_t reply[48];uint32_t sp=0;const volatile uint32_t *base=0;
#if defined(__arm__) || defined(__thumb__)
        __asm__ volatile("mrs %0, msp" : "=r"(sp));
        base=(const volatile uint32_t *)FROST_STACK_BOTTOM;
#endif
        frost_stack_read(base,sp,frost_bench_mute,FROST_AUDIO_SOURCE,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_LINK_RX_COMMAND){
        uint8_t reply[48];
        frost_rx_read(&frost_link_rx,FROST_AUDIO_SOURCE,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_INPUT_COMMAND || cmd==FROST_OUTPUT_COMMAND){
        uint8_t reply[FROST_INPUT_REPLY_BYTES];
        FROST_FAR(frost_meter_read)(cmd,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_POLICY_COMMAND){
        uint8_t reply[48];unsigned status;
        frost_policy_command(&slot_protocol,&frost_chain,p,n,reply);status=frost_wire_get32(reply+12);
        if(status==FROST_SLOT_ACCEPTED || (status==FROST_SLOT_APPLIED && frost_wire_get32(p+12)==FROST_POLICY_SET))++commands;
        else if(status!=FROST_SLOT_APPLIED && status!=FROST_SLOT_REPLAYED)++rejected;
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_PRESET_READ_COMMAND){
        uint8_t reply[FROST_PRESET_READ_REPLY_BYTES];
        frost_preset_read_command(&slot_protocol,&frost_chain,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_QUICK_COMMAND){
        uint8_t reply[FROST_QUICK_REPLY_BYTES];unsigned status;
        frost_quick_preset_command(&preset_transfer,&slot_protocol,&frost_chain,p,n,reply,frost_quick_builtin);
        status=frost_wire_get32(reply+12);
        if(status==FROST_SLOT_ACCEPTED)++commands;
        else if(status!=FROST_SLOT_REPLAYED && status!=FROST_SLOT_APPLIED)++rejected;
        gp5_reply(reply,sizeof reply);return 1;
    }
    if(cmd==FROST_PRESET_COMMAND){
        uint8_t reply[FROST_PRESET_REPLY_BYTES];uint32_t status;
        frost_preset_command(&preset_transfer,&slot_protocol,&frost_chain,p,n,reply);
        status=frost_wire_get32(reply+12);
        if(status==FROST_SLOT_ACCEPTED)++commands;
        else if(status!=FROST_SLOT_APPLIED && status!=FROST_SLOT_REPLAYED)++rejected;
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_ROUTE_WRITE_COMMAND){
        uint8_t reply[FROST_ROUTE_WRITE_REPLY_BYTES];uint32_t status;
        frost_route_command(&slot_protocol,&frost_chain,p,n,reply);
        status=frost_wire_get32(reply+12);
        if(status==FROST_SLOT_ACCEPTED || status==FROST_SLOT_APPLIED)++commands;
        else if(status!=FROST_SLOT_REPLAYED)++rejected;
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_ROUTE_STATUS_COMMAND){
        uint8_t reply[FROST_ROUTE_STATUS_REPLY_BYTES];
        frost_route_status(&slot_protocol,&frost_chain,p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_SETTING_COMMAND){
        uint8_t reply[FROST_SETTING_REPLY_BYTES];uint32_t status;
        frost_control_command(&frost_chain,&slot_protocol,p,n,reply);
        status=frost_wire_get32(reply+12);
        if(status==FROST_SLOT_APPLIED)++commands;
        else if(status!=FROST_SLOT_REPLAYED)++rejected;
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_SLOT_COMMAND){
        uint8_t reply[FROST_SLOT_REPLY_BYTES];uint32_t status;
        frost_slots_command(&slot_protocol,&frost_chain,p,n,reply);
        status=frost_wire_get32(reply+12);
        if(status==FROST_SLOT_APPLIED && frost_wire_get32(p+12)!=FROST_SLOT_GET){
            ++commands;
        }else if(status!=FROST_SLOT_APPLIED && status!=FROST_SLOT_REPLAYED)++rejected;
        /* Link IO stays outside fw_process; APPLIED is not a smoothing ACK. */
        gp5_reply(reply,FROST_SLOT_REPLY_BYTES);return 1;
    }
    if(cmd==0x7f10 && n==12){
        uint32_t id=gp5_get32(p+4),value=gp5_get32(p+8);
        if(slot_protocol.revision!=UINT32_MAX && frost_control_set(&frost_chain,id,value)){
            frost_slots_legacy_changed(&slot_protocol);++commands;
        }else ++rejected;
        gp5_ack();return 1;
    }
    if(cmd==0x7f30 && n==4){
        uint8_t reply[44]={0x30,0x7f,44,0};
        uint32_t v[10]={0x46584332u,GP5_CYCLES_LAST,GP5_CYCLES_WORST,GP5_LATE_BLOCKS,
                       sizeof(frost_chain),frost_chain.faults,rejected,commands,frost_bench_mute,1};
        for(i=0;i<10;++i)for(b=0;b<4;++b)reply[4+4*i+b]=(uint8_t)(v[i]>>(8*b));
        gp5_reply(reply,44);return 1;
    }
    if(cmd==0x7f31 && n==4){
        uint8_t reply[48]={0x31,0x7f,48,0};
        for(i=0;i<FROST_SETTING_COUNT;++i){
            uint32_t value=frost_chain_transition(&frost_chain)?UINT32_MAX:frost_control_actual(&frost_chain,i);
            for(b=0;b<4;++b)reply[4+4*i+b]=(uint8_t)(value>>(8*b));
        }
        gp5_reply(reply,48);return 1;
    }
    if(cmd==0x7f34 && n==4){
        uint8_t reply[8]={0x34,0x7f,8,0};
        for(b=0;b<4;++b)reply[4+b]=(uint8_t)(sample_number>>(8*b));
        gp5_reply(reply,8);return 1;
    }
    if(cmd==0x7f33 && n==4){
        GP5_CYCLES_LAST=GP5_CYCLES_WORST=GP5_LATE_BLOCKS=0;
        gp5_ack();return 1;
    }
#ifdef FROST_FLASH_HASH
    if(cmd==FROST_FLASH_HASH_COMMAND && n==16){
        /* 31e/31f: read-only, bounded FNV-1a of memory-mapped DSP flash.
         * Little-endian reply words: [cmd|16<<16][token][status][fnv]. In range
         * iff 1<=len<=CHUNK and LOW<=a and a+len<=HIGH (unsigned wrap rejects a<LOW). */
        uint32_t r[4],a=gp5_get32(p+8),len=gp5_get32(p+12),h=0x811c9dc5u;
        r[0]=FROST_FLASH_HASH_COMMAND|16u<<16;r[1]=gp5_get32(p+4);r[2]=1u;
        if(len-1u<FROST_FLASH_HASH_CHUNK && a-FROST_FLASH_HASH_LOW<=FROST_FLASH_HASH_HIGH-FROST_FLASH_HASH_LOW-len){
            const volatile uint8_t *q=(const volatile uint8_t *)a;
#ifdef FROST_FLASH_PROBE
            (void)*(const volatile uint32_t *)frost_flash_probe; /* keep the probe linked */
#endif
            for(i=0;i<len;++i)h=(h^q[i])*0x01000193u;
            r[2]=0u;
        }
        r[3]=h;gp5_reply((const uint8_t *)r,16);return 1;
    }
#endif
    if(cmd==FROST_GLOBAL_EQ_COMMAND){
        uint8_t reply[FROST_GLOBAL_REPLY_BYTES];frost_global_eq_command(p,n,reply);gp5_reply(reply,sizeof reply);return 1;
    }
    if(cmd==FROST_GLOBAL_COMMAND){
        /* Stage 2b global audio settings (firmware/protocol/global_wire.h). */
        uint8_t reply[FROST_GLOBAL_REPLY_BYTES];uint32_t v[6]={0},status=FROST_SLOT_BAD_FRAME;
        if(p && n>=12)v[1]=gp5_get32(p+8);
        if(p && n==FROST_GLOBAL_REQUEST_BYTES && p[0]==0x4a && p[1]==0x7f && p[2]==FROST_GLOBAL_REQUEST_BYTES && !p[3]){
            for(i=0;i<6;++i)v[i]=gp5_get32(p+4+4*i);
            if(v[0]!=1)status=FROST_SLOT_BAD_VERSION;
            else if(!v[1])status=FROST_SLOT_BAD_REQUEST_ID;
            else if(v[2]>FROST_GLOBAL_SET)status=FROST_SLOT_BAD_OPERATION;
            else if(v[2]==FROST_GLOBAL_GET)status=FROST_SLOT_APPLIED;
            else if((int32_t)v[3]<FROST_GLOBAL_GAIN_MIN || (int32_t)v[3]>FROST_GLOBAL_GAIN_MAX || v[4]>1 || v[5]>FROST_GLOBAL_FLAGS)status=FROST_SLOT_BAD_VALUE;
            else if(v[4]!=frost_ir_bypass && !frost_chain_request_ir_bypass(&frost_chain,v[4]))status=FROST_SLOT_BUSY;
            else {
                frost_global_gain_ddb=(int32_t)v[3];frost_global_mode=v[5];
                frost_stereo_output=(v[5]&1u) && !(v[5]&FROST_GLOBAL_BALANCED);   /* STEREO enables side signals; BALANCED runs mono */
                frost_in_gain_target=frost_db_to_gain((float)frost_global_gain_ddb*0.1f);status=FROST_SLOT_APPLIED;
            }
        }
        for(i=0;i<FROST_GLOBAL_REPLY_BYTES;++i)reply[i]=0;
        reply[0]=0x4a;reply[1]=0x7f;reply[2]=FROST_GLOBAL_REPLY_BYTES;
        {uint32_t r[7]={1,v[1],status,(uint32_t)frost_global_gain_ddb,frost_ir_bypass_pending<2u?frost_ir_bypass_pending:frost_ir_bypass,frost_global_mode,frost_ir_bypass_pending<2u};
         for(i=0;i<7;++i)for(b=0;b<4;++b)reply[4+4*i+b]=(uint8_t)(r[i]>>(8*b));}
        gp5_reply(reply,sizeof(reply));return 1;
    }
#ifdef FROST_IR_LINK
    if(cmd==FROST_IRL_QUIET_COMMAND){
        /* Stage 4 IR link: status, terminal loader quiet, or acknowledged
         * controller-flash pause/resume. Invalid requests remain read-only. */
        uint8_t reply[76];const FrostIrlState *st=FROST_IRL;uint32_t r[18];
        if(p && n==12 && p[0]==0x4e && p[1]==0x7f && p[2]==12 && !p[3] && gp5_get32(p+4)==1){
            uint32_t op=gp5_get32(p+8);
            if(op==FROST_IRL_LOADER_QUIET)frost_irl_quiet();else frost_irl_flash_control(op);
        }
#ifdef FROST_IRL_CAPTURE
        if(p && n==12 && gp5_get32(p+8)==FROST_IRL_CAPTURE_READ){   /* capture instead of status, then re-arm it */
            r[0]=1;r[1]=st->cap_n;r[2]=st->frames_bad;for(i=0;i<15;++i)r[3+i]=st->cap[i];FROST_IRL->cap_n=0;
            reply[0]=0x4e;reply[1]=0x7f;reply[2]=76;reply[3]=0;
            for(i=0;i<18;++i)for(b=0;b<4;++b)reply[4+4*i+b]=(uint8_t)(r[i]>>(8*b));
            gp5_reply(reply,sizeof(reply));return 1;
        }
#endif
        r[0]=1;r[1]=st->quiet;r[2]=frost_ir_remote;r[3]=st->frames_ok;r[4]=st->frames_bad;r[5]=st->busy;r[6]=st->switches;
        r[7]=st->ctl_cycles;r[8]=st->block;r[9]=st->ready;r[10]=st->version[0]|(st->version[1]<<8);
        r[11]=st->sync_seen;r[12]=st->magic_ok;r[13]=st->last_lag;r[14]=st->last_tag;
        /* 2026-12-01: words 15/16 were raw RX diagnostics; now exchange spacing since the last status read:
         * shortest gap (cycles), then skipped | near-minimum starts << 16. */
        r[15]=st->kick_min;r[16]=(st->kick_skips&0xffffu)|(st->kick_near<<16);r[17]=st->resyncs;
        FROST_IRL->kick_min=0xffffffffu;
        reply[0]=0x4e;reply[1]=0x7f;reply[2]=76;reply[3]=0;
        for(i=0;i<18;++i)for(b=0;b<4;++b)reply[4+4*i+b]=(uint8_t)(r[i]>>(8*b));
        gp5_reply(reply,sizeof(reply));return 1;
    }
#endif
    if(cmd==FROST_TUNER_COMMAND){
        /* Stage 2c tuner (firmware/protocol/tuner_wire.h). */
        uint8_t reply[FROST_TUNER_REPLY_BYTES];uint32_t v[3]={0},status=FROST_SLOT_BAD_FRAME;
        if(p && n>=12)v[1]=gp5_get32(p+8);
        if(p && n==FROST_TUNER_REQUEST_BYTES && p[0]==0x4b && p[1]==0x7f && p[2]==FROST_TUNER_REQUEST_BYTES && !p[3]){
            for(i=0;i<3;++i)v[i]=gp5_get32(p+4+4*i);
            if(v[0]!=1)status=FROST_SLOT_BAD_VERSION;
            else if(!v[1])status=FROST_SLOT_BAD_REQUEST_ID;
            else if(v[2]>FROST_TUNER_STOP)status=FROST_SLOT_BAD_OPERATION;
            else {
                status=FROST_SLOT_APPLIED;
#ifdef FROST_CONTROLLER_DELAY
                if(v[2]==FROST_TUNER_START && !FROST_TUNER_ACTIVE){
                    FROST_FAR(frost_controller_delay_reset)();
                    FROST_TUNER_FREQ=FROST_TUNER_CLARITY=0.0f;
                    ++FROST_TUNER_SEQ;
                    FROST_TUNER_ACTIVE=1;
                }
#else
                if(v[2]==FROST_TUNER_START && !FROST_TUNER_ACTIVE &&
                   !frost_tuner_start(&frost_tuner,(void *)frost_delay_workspace.line.pcm,(unsigned)sizeof(frost_delay_workspace.line)))status=FROST_SLOT_BAD_VALUE;
#endif
                if(v[2]==FROST_TUNER_STOP && FROST_TUNER_ACTIVE){
#ifdef FROST_CONTROLLER_DELAY
                    FROST_TUNER_ACTIVE=0;
#else
                    frost_tuner_stop(&frost_tuner);
#endif
                    FROST_FAR(frost_tuner_ring_back)();                  /* the borrowed ring is not audio: clear it, reset its blocks */
                    if(frost_chain.transition==FROST_ROUTE_IDLE){frost_chain.fade_position=0;frost_chain.transition=FROST_ROUTE_IN;}  /* fade back in */
                }
            }
        }
        for(i=0;i<FROST_TUNER_REPLY_BYTES;++i)reply[i]=0;
        reply[0]=0x4b;reply[1]=0x7f;reply[2]=FROST_TUNER_REPLY_BYTES;
        {union {float f;uint32_t u;} fq,cl;uint32_t r[7];fq.f=FROST_TUNER_FREQ;cl.f=FROST_TUNER_CLARITY;
         r[0]=1;r[1]=v[1];r[2]=status;r[3]=FROST_TUNER_ACTIVE;r[4]=FROST_TUNER_SEQ;r[5]=fq.u;r[6]=cl.u;
         for(i=0;i<7;++i)for(b=0;b<4;++b)reply[4+4*i+b]=(uint8_t)(r[i]>>(8*b));}
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_IR_COMMAND){
        uint8_t reply[FROST_IR_REPLY_BYTES];frost_ir_file_command(p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    if(cmd==FROST_FCM_COMMAND){
        /* AMP model record from the controller (firmware/protocol/fcm_wire.h). */
        uint8_t reply[FROST_FCM_REPLY_BYTES];frost_fcm_command(p,n,reply);
        gp5_reply(reply,sizeof(reply));return 1;
    }
    /* No command can clear the hard mute. */
    return 0;
}
/* Library kernels last: keeps the original hot path/command layout. */
#include "engine/bundle_library.c"
/* Tuner on: the chain stands still, so a route change (an effect changed or moved from the website) would never finish
 * its fade, and every later edit would be refused as busy until the tuner closed. The output is muted: skip the fades
 * and run only the silent commit blocks, as in a normal route change. 1 = this block did route work. Last in the
 * dsp-data flash tail, so no other code moves. */
FROST_XCODE_TAIL_APPEND FROST_NOINLINE unsigned frost_tuner_route(float *wet)
{
    unsigned phase=frost_chain.transition;
    if(phase==FROST_ROUTE_IDLE || frost_chain.faults)return 0;
    if(phase==FROST_ROUTE_OUT){frost_chain.fade_position=0;frost_chain.transition=frost_chain.recall_token?FROST_ROUTE_QUIET:FROST_ROUTE_COMMIT;}
    else if(phase==FROST_ROUTE_QUIET || phase==FROST_ROUTE_COMMIT)(void)frost_chain_silent_step(&frost_chain,wet,GP5_BLOCK,0);
    else {frost_chain.fade_position=0;frost_chain.transition=FROST_ROUTE_IDLE;frost_chain.recall_token=0;}   /* WARM, IN */
    return 1;
}
#ifndef FROST_CONTROLLER_DELAY
/* A block of route work skips the pitch detection, so the two never add up in one block. */
FROST_XCODE_TAIL_APPEND FROST_NOINLINE void frost_tuner_work(const float *dry,float *wet)
{
    unsigned k;for(k=0;k<GP5_BLOCK;++k)wet[k]=0.0f;
    if(!frost_tuner_route(wet))frost_tuner_block(&frost_tuner,dry,GP5_BLOCK);
}
#endif

#ifdef FROST_OVERLAYS
#include "overlay_plan.h"
#endif

#if defined(__arm__) && defined(GP5_FIRMWARE)
/* The target's memset writes one byte at a time. Clear aligned coefficient
 * banks in 32-byte groups during quick recall. */
FROST_GAP_OR(FROST_XCODE_AFTER_RODATA) FROST_COLD FROST_NOINLINE void frost_quick_clear_coefficients(float *out)
{
    _Static_assert(FROST_IR_MAX % 8u == 0u,"quick recall coefficient bank size");
    unsigned groups=FROST_IR_MAX/8u,zero=0;
    __asm__ volatile("vmov s0, %2\n\t"
                     "vmov s1, %2\n\t"
                     "vmov s2, %2\n\t"
                     "vmov s3, %2\n\t"
                     "1: vstmia %0!, {s0-s3}\n\t"
                     "vstmia %0!, {s0-s3}\n\t"
                     "subs %1, #1\n\t"
                     "bne 1b"
                     : "+&r"(out),"+&r"(groups) : "r"(zero) : "s0","s1","s2","s3","cc","memory");
}
#ifdef FROST_GAP_CODE_ON
/* frost_quick_clear_coefficients runs from LARGE (FROST_GAP_OR): its 34 bytes stay as flash padding, so
 * frost_route_commit_step after it keeps its address. Never called. */
__attribute__((section(".frost_xcode_after_rodata"),used,noinline,naked)) void frost_quick_clear_flash_gap(void)
{__asm__ volatile(".space 34");}
#endif
#endif

#ifdef FROST_OVERLAYS
/* The plan and block-map steps of a silent route commit, which
 * frost_ovl_copy_step hands over while one is pending: one part a block;
 * budget 0 only reports. Then the copy steps follow. Appended last in dsp-data
 * flash and called through FROST_FAR, so no existing address or call moves. */
FROST_XCODE_AFTER_RODATA FROST_NOINLINE FROST_COLD unsigned frost_route_commit_step(unsigned budget)
{
    FrostOvlCopy *c=&frost_ovl_copy;
    if(!budget)return 1u;
    if(c->active==FROST_OVL_PLAN_PENDING){
        /* An unchanged module set returns before the map: nothing to copy. */
        c->active=0;frost_ovl_defer=FROST_OVL_DEFER_MAP;FROST_FAR(frost_ovl_plan_load)(&frost_chain);frost_ovl_defer=0;
        return c->active!=0;
    }
    c->active=0;frost_ovl_defer=FROST_OVL_DEFER_COPY;
    FROST_FAR(frost_ovl_map_route_blocks)();FROST_FAR(frost_ovl_copy_start)();frost_ovl_defer=0;
    __asm__ volatile("dsb\nisb" ::: "memory");
    return FROST_FAR(frost_ovl_copy_step)(0u);
}
#endif
