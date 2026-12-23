#ifndef FROST_CHAIN_H
#define FROST_CHAIN_H
#include "effect.h"
#include "preset.h"
/* Mono 48 kHz. Caller-owned, no heap. All commands and processing execute
 * on the audio thread at block boundaries; no concurrent setters. */
#define FROST_SLOTS FROST_SLOT_COUNT
#define FROST_IR_WORKSPACES FROST_PRESET_IRS
#define FROST_ROUTE_FADE 128u
enum { FROST_ROUTE_IDLE, FROST_ROUTE_OUT, FROST_ROUTE_IN, FROST_ROUTE_COMMIT, FROST_ROUTE_QUIET, FROST_ROUTE_WARM };
/* 31y14: with frost_chain_commit_alone set (target firmware), a finished
 * fade-out does not commit inside the same block; the next block is silent,
 * runs no slot, only commits (cold flash code: resets, overlays), then the
 * fade-in starts. Pedal: the commit block reached 586k cycles (213%) after a
 * route change. Default 0 keeps the original semantics. 2026-12-06 (B3): the
 * adapter may defer its commit hook's heavy part (the overlay copy) to bounded
 * steps; the transition then stays in FROST_ROUTE_COMMIT, silent, one step per
 * block, until the last step (engine/chain.c frost_chain_silent_step). */
extern unsigned frost_chain_commit_alone;
/* Optional caller-owned amp boundary. These callbacks must be bounded,
 * nonblocking and allocation-free. NULL means no amp, not a NAM substitute.
 * Pass the same stage/context through all chunks of a stream/transition. */
typedef struct {
    float (*sample)(void *state,float input);
    void (*reset)(void *state);
    void *state;
} FrostAmpStage;
typedef struct {
    FrostInstance slots[FROST_SLOTS];
    FrostIR ir_pool[FROST_IR_WORKSPACES];
    FrostDelay *delay_workspace;
    FrostModulation *modulation_pool;
    FrostReverbWorkspace *reverb_workspace;
    uint32_t faults;
    unsigned started;
    unsigned order[FROST_SLOTS], pre_count;
    unsigned pending_types[FROST_SLOTS], pending_order[FROST_SLOTS], pending_pre_count;
    unsigned transition, fade_position;
    uint32_t recall_token; /* negotiated pre-fade owner; zero for ordinary routes */
    FrostPreset pending_preset;
    unsigned pending_preset_active;
    unsigned pending_policy_slot,pending_policy_value;   /* during a route change: NAM LITE slot mask */
} FrostChain;
#define frost_chain_delay_available(s,type) ((s)->delay_workspace)
/* 2026-12-20: tail delays (engine/metadata.h frost_ring_tail_ok, effects/delay/delay.h). After every route or preset
 * commit: with two delay-class blocks on the ring, the tail delay loses its ring pointer (its resident reset then
 * leaves the owner's header alone) and frost_ring_owner points at the owner; alone again, a delay gets
 * the ring back. Option 2: a DUCKVERB that frost_ring_duck_moves takes off the ring loses its ring pointer and plays
 * from the reverb workspace (frost_duckverb_rev); the first DUCKVERB moves. A block that changes role starts empty
 * (its reset). Admission has already checked the chain. Called from frost_ovl_plan_load (release, dsp-data flash) or
 * the route commit (other builds). bind_slots: the slots whose type is a tail delay (frost_ring_tail_ok) or DUCKVERB,
 * the only blocks whose ring this changes; the release planner collects them in its ANT DELAY scan. */
/* DUCKVERB's 4,096 int16 words fit the reverb workspace's samples (int16 on the pedal, float on the host), its first
 * member, so they are aligned and never reach the reverb's positions. */
typedef char FrostDuckverbFitsReverb[(sizeof(((FrostReverbWorkspace *)0)->samples)>=2u*FROST_DUCKVERB_WORDS && __builtin_offsetof(FrostReverbWorkspace,samples)==0u)?1:-1];
static inline __attribute__((always_inline)) unsigned frost_ring_bind_slot(unsigned type)
{return frost_ring_tail_ok(type) || type==FROST_DUCKVERB;}
static inline __attribute__((always_inline)) void frost_ring_bind_tails(FrostChain *s,unsigned bind_slots)
{
    unsigned i,owner=FROST_SLOTS,tail=FROST_SLOTS,duck=FROST_SLOTS,delays=0,st=0;const unsigned *was=frost_ring_owner;
    /* Without such a block, no previous owner and no moved DUCKVERB, there is nothing to bind.
     * A previous owner still needs its role reset if it lost its tail. */
    if(!bind_slots && !was && !frost_duckverb_rev)return;
    if(bind_slots){
        for(i=0;i<FROST_SLOTS;++i)st=frost_ring_step(st,s->slots[i].type);
        if(frost_ring_duck_moves(st))for(i=0;i<FROST_SLOTS;++i)if(s->slots[i].type==FROST_DUCKVERB){duck=i;break;}
        for(i=0;i<FROST_SLOTS;++i){unsigned t=s->slots[i].type;
            if(!frost_type_is_delay(t) || i==duck)continue;++delays;
            if(frost_ring_tail_ok(t) && tail==FROST_SLOTS)tail=i;else owner=i;}
    }
    if(delays!=2u || owner==FROST_SLOTS || tail==FROST_SLOTS)tail=FROST_SLOTS;
    frost_ring_owner=0;
    frost_duckverb_rev=duck<FROST_SLOTS && s->reverb_workspace?(int16_t *)(void *)s->reverb_workspace:0;
    for(i=0;bind_slots;++i,bind_slots>>=1){
        FrostInstance *x=&s->slots[i];FrostDelay **ring=(FrostDelay **)(void *)&x->state;const FrostEffect *d;
        if(!(bind_slots&1u) || !(d=frost_effect_find(x->type)))continue;
        if(i==tail || i==duck){if(*ring){*ring=0;d->reset(&x->state);}}
        else if(!*ring && s->delay_workspace){*ring=s->delay_workspace;d->reset(&x->state);}
    }
    if(tail<FROST_SLOTS)frost_ring_owner=&s->slots[owner].type;
    /* An owner with two kernel parts (CLEARCOAT, VERBITY2) that a tail delay joined or left starts empty too, on every build. */
    if(was!=frost_ring_owner)for(i=0;i<FROST_SLOTS;++i){
        FrostInstance *x=&s->slots[i];const FrostEffect *d;
        if((&x->type==was || &x->type==frost_ring_owner) && frost_ring_owner_parts(x->type) && (d=frost_effect_find(x->type)))d->reset(&x->state);
    }
}
static inline __attribute__((always_inline)) void frost_ring_bind(FrostChain *s)
{
    unsigned i,tail_slots=0;
    for(i=0;i<FROST_SLOTS;++i)
        if(frost_ring_bind_slot(s->slots[i].type))tail_slots|=1u<<i;
    frost_ring_bind_tails(s,tail_slots);
}
/* Contains internal workspace pointers: never memcpy/move an initialized
 * chain. Initialize each chain at its final address. */
void frost_chain_init(FrostChain *s);
/* Cold-only, before delay types are configured. Exclusive caller-owned storage
 * must outlive this chain; hardware places it in GP5_LARGE, not ordinary VARS.
 * NULL disables admission. Init detaches it. No initialized chain copies. */
int frost_chain_bind_delay(FrostChain *s,FrostDelay *workspace);
/* Cold-only, before chorus/flanger configuration. Pool must contain exactly
 * FROST_MOD_WORKSPACES exclusive objects, at final addresses, outliving chain.
 * NULL disables admission; init detaches it. Pool cannot be shared by chains. */
int frost_chain_bind_modulation(FrostChain *s,FrostModulation *pool);
/* 31a, cold-only: attach FFT workspaces to the first count IR workspaces
 * (count 0 detaches all), recomputing spectra and clearing IR histories.
 * Exclusive caller-owned storage at final addresses, outliving the chain;
 * hardware places it in GP5_LARGE. Unbound IRs keep the direct form. */
int frost_chain_bind_ir_fft(FrostChain *s,FrostIRFFT *pool,unsigned count);
/* Cold-only, before reverb configuration; exclusive caller-owned storage at
 * final address, outliving the chain. NULL disables admission; init detaches. */
int frost_chain_bind_reverb(FrostChain *s,FrostReverbWorkspace *workspace);
/* Cold configuration only: rejected after the first nonempty process call.
 * Slots run in ascending order, including duplicate types with separate state.
 * At most two IRs. Cold routes use slot order and put all slots before amp. */
int frost_chain_configure(FrostChain *s,const unsigned *types,unsigned count);
/* Fixed-size arrays: six types and a permutation of slot IDs 0..5.
 * Rejected atomically if invalid/busy. The caller need not retain arrays.
 * Fade out for 128 frames, commit/reset histories at silence, fade in for 128.
 * Unchanged types retain parameters/enable/IR coefficients. New types start
 * at defaults, bypassed; new IRs use identity coefficients. Tails are cut.
 * This engine API does not itself notify a protocol revision; protocol owners
 * must use frost_slots_request_route instead when sharing a protocol state. */
int frost_chain_request_route(FrostChain *s,const unsigned *types,const unsigned *order,unsigned pre_count);
unsigned frost_chain_transition(const FrostChain *s);
/* Control-thread snapshot/recall, serialized with setters/audio. Capture target
 * values/assets/policies, not smoothed values or histories. Caller provides a
 * distinct output object; busy/null rejects before writing. Snapshot may hold
 * private assets, so keep generated captures out of public source.
 * Request validates/copies all fields before scheduling, even for identical
 * settings. At silence it restores all targets/current values/enables/policies
 * and IR coefficients, resets histories, then fades in. No spillover. Caller
 * can release/edit input after acceptance; no pointers retained. */
int frost_chain_capture_preset(const FrostChain *s,FrostPreset *out);
int frost_chain_request_preset(FrostChain *s,const FrostPreset *preset);
/* Legacy IDs 0..3 address gain/gate/EQ/IR in the default layout.
 * Generic callers address slots, not effect types. */
int frost_chain_set(FrostChain *s,unsigned slot,unsigned parameter,float value);
int frost_chain_enable(FrostChain *s,unsigned slot,unsigned enabled);
/* Cold-only slot policy, including empty slots reserved for future types.
 * Configure types first, then policies before the first nonempty process call.
 * Default KEEP preserves original exponential bypass/history behavior.
 * CUT uses a reversible 128-valid-sample ramp, resets at dry and skips sample
 * callbacks while suspended. Parameters still smooth. Live type replacement
 * retains the slot's policy; cold configure resets policies to KEEP.
 * Native presets and0x7f45 carry the policy; this setter remains cold-only. */
int frost_chain_set_bypass_policy(FrostChain *s,unsigned slot,unsigned policy);
/* Live policy change through global route silence/reset. Same-value is a no-op.
 * Retains targets/assets/order/pre boundary. Serialized control owner must fence
 * revisions. Genuine changes cut all histories at silence, not spillover. */
int frost_chain_request_bypass_policy(FrostChain *s,unsigned slot,unsigned policy);
/* Resetting replacement: muted diagnostic/offline use only. */
int frost_chain_load_ir(FrostChain *s,unsigned slot,const float *coefficients,unsigned taps);
int frost_chain_request_ir_bypass(FrostChain *s,unsigned on);
extern unsigned frost_ir_bypass_pending;
#ifdef FROST_IR_LINK
extern unsigned frost_ir_remote,frost_ir_remote_pending;
extern uint32_t frost_ir_remote_cycles;
extern const float *(*frost_ir_remote_fn)(FrostIR *ir,const float *x);
int frost_chain_request_ir_remote(FrostChain *s,unsigned on);
#endif
/* 31a: same, from 16-bit coefficients q[i]*scale (a baked cabinet table). */
int frost_chain_load_ir_q15(FrostChain *s,unsigned slot,const int16_t *q,unsigned taps,float scale);
/* Input and every effect/amp boundary must be finite and within +/-16.
 * A bad frame skips remaining stages, resets all histories, increments the
 * saturating fault counter and outputs silence; transitions still advance.
 * This containment limit is not a unity-level/output headroom guarantee.
 * Exact in-place supported; partial overlap unsupported. Work bounded by
 * count * six slots * registered per-sample cost (IR <= 512 taps). */
void frost_chain_process(FrostChain *s,const float *input,float *output,unsigned count);
void frost_chain_process_with_amp(FrostChain *s,const float *input,float *output,unsigned count,const FrostAmpStage *amp);
/* Optional fatal-stream policy: identical valid processing, but the first bad
 * input/stage/amp result resets histories once, counts one saturating fault,
 * silences the ENTIRE block and returns0. No remaining kernels/transitions run.
 * Returns1 on success/empty call. In-place allowed. Caller must stop/recover
 * the stream on0; this function alone does not latch across calls. No heap/IO. */
int frost_chain_process_guarded(FrostChain *s,const float *input,float *output,unsigned count,const FrostAmpStage *amp);
#endif
