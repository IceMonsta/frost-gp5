#ifndef FROST_METADATA_H
#define FROST_METADATA_H
/* Shared compile-time data only: safe for either processor, no DSP linkage.
 * Float and scaled integer representations are paired in each declaration.
 * Explicit literals preserve MSVC /fp:strict constant initialization. Host
 * contract tests verify that both representations describe the same bounds.
 * Step is an editor gesture size, not quantization of continuous DSP values. */
/* Stable effect IDs. 0..8 are the original generic types and keep their exact
 * behavior/presets. Pedal-inspired models are APPENDED (never reassigned). */
enum { FROST_GAIN, FROST_GATE, FROST_EQ, FROST_IR, FROST_OVERDRIVE, FROST_DELAY, FROST_CHORUS, FROST_FLANGER, FROST_REVERB,
       FROST_TS, FROST_BD2, FROST_KLON, FROST_BLUESBREAKER, FROST_OCD,
       FROST_DS1, FROST_RAT, FROST_DISTPLUS,
       FROST_DD3, FROST_DM2,
       FROST_RV6, FROST_SPRING,
       FROST_PHASE90, FROST_CE2, FROST_MISTRESS, FROST_M117, FROST_UNIVIBE, FROST_VB2, FROST_TR2, FROST_POG,
       FROST_DYNACOMP, FROST_COMPPLUS, FROST_GE9, FROST_NS2,
       FROST_NAM,   /* native NAM (effects/nam); regular Frost: the converted capture block */
       FROST_DROP,  /* stage 5: drop tune (effects/drop_tune) */
       FROST_NS1X,FROST_MULTIBAND,FROST_HLPF,FROST_LOWPASS,FROST_AUTOWAH,FROST_TREBLE_BOOST,FROST_FOXX,FROST_TAPE,FROST_VINTAGE_FUZZ,FROST_ACOUSTIC,
       FROST_DELUXE,FROST_TWIN,FROST_AC30,FROST_JC120,FROST_JCM800,FROST_RECTIFIER,FROST_5150,
       FROST_ROTARY,FROST_RINGMOD,FROST_CRUSHER,FROST_HARMTREM,FROST_MUFF,FROST_BOOST,FROST_SWELL,   /* 32l: effects/extras */
       FROST_CALI_EQ,   /* beta.14: effects/cali_eq */
       FROST_PINGPONG,  /* beta.14: effects/pingpong (stereo) */
       FROST_SL100,     /* beta.14: effects/sl100 three-channel lead head */
       FROST_SD1,FROST_MT2,FROST_HM2,FROST_FZ2,   /* effects/drives2 */
       FROST_BASS,      /* effects/bass: one octave down for a bass line */
       FROST_WAH,       /* effects/wah: foot-controlled wah (expression pedal) */
       FROST_SHIMMER,   /* effects/shimmer: shimmer reverb, the tail climbs an octave (delay ring) */
       FROST_TAPESAT,   /* effects/tape_sat: tape saturation colour, its own state (no delay ring) */
       FROST_FREEZE,    /* effects/freeze: holds the guitar as a sustained pad (delay ring) */
       FROST_REVERSE,   /* effects/reverse: reverse reverb, each note swells up and stops (delay ring) */
       FROST_LOFI,      /* effects/lofi: lo-fi tape reverb, wow, flutter and saturation in the loop (delay ring) */
       FROST_VERBITY2,  /* effects/verbity2: Airwindows Verbity2 port, 5x5 Householder FDN (delay ring) */
       FROST_DUCKVERB,  /* effects/duckverb: ducking hall reverb, ducks while you play (delay ring) */
       FROST_CLEARCOAT, /* effects/clearcoat: Airwindows ClearCoat port, short studio room, 16-line Householder network (delay ring) */
       FROST_CLIPPER,   /* effects/clipper: TANH / CLIP / HEAVY clipper distortion, its own state */
       FROST_DOUBLER,   /* effects/doubler: a second guitar, randomly drifting copy (modulation ring) */
       FROST_LINESEL,   /* effects/linesel: OFF sends the signal straight to the output, past the blocks after it */
       FROST_RAINSEL,   /* effects/rainsel: the clean guitar (OFF), or a blend of it with the blocks before (ON) */
       FROST_DUALECHO,  /* effects/dualecho: two parallel echoes, A left and B right (delay ring) */
       FROST_OCTAVIA,   /* effects/octavia: octave-up fuzz */
       FROST_SLICER,    /* effects/slicer: tremolo in rhythmic patterns */
       FROST_OPTO,      /* effects/opto: optical studio compressor */
       FROST_SPLIT,     /* effects/split: path A so far, path B again from the clean guitar, summed later */
       FROST_BASSAMP,   /* effects/bassamp: bass DI preamp */
       FROST_SUBOCT,    /* effects/suboct: analog sub octave */
       FROST_BASSWAH,   /* effects/basswah: bass envelope filter */
       FROST_TIMMY,     /* effects/timmy: transparent overdrive */
       FROST_DEESS,     /* effects/voice: de-esser */
       FROST_EXCITER,   /* effects/voice: harmonic exciter (shares DEESS's overlay module) */
       FROST_STUTTER,   /* effects/stutter: momentary killswitch / chopper */
       FROST_TAPESTOP,  /* effects/tapestop: momentary tape brake (delay ring) */
       FROST_GLITCH,    /* effects/glitch: momentary micro-looper (modulation ring) */
       FROST_FRACTURE,  /* effects/fracture: sine wavefolder (Airwindows Fracture2) */
       FROST_AUTOPAN,   /* effects/autopan: drifting stereo autopanner (Airwindows AutoPan) */
       FROST_PITCHDLY,  /* effects/pitchdly: echo with pitch-shifted repeats (Airwindows PitchDelay, delay ring) */
       FROST_RICOCHET,  /* effects/ricochet: momentary pitch dive (modulation ring) */
       FROST_FILTRAMP,  /* effects/filtramp: momentary filter sweep */
       FROST_HAVOC,     /* effects/havoc: momentary runaway-feedback wash (delay ring) */
       FROST_BASSDRV,   /* effects/bassdrv: four-band bass overdrive (Airwindows BassDrive) */
       FROST_FREQOUT,   /* effects/freqout: controlled harmonic feedback with a swell (FreqOut-style) */
       FROST_POINT,     /* effects/point: transient shaper, attack up or down (Airwindows Point) */
       FROST_GATELOPE,  /* effects/gatelope: gate that closes by filtering (Airwindows Gatelope) */
       FROST_POWERSAG,  /* effects/powersag: power supply sag (Airwindows PowerSag2) */
       FROST_NASTY,     /* effects/nasty: sampler-style pitch shifter, +/-12 semitones (Airwindows PitchNasty, modulation ring) */
       FROST_ENSEMBLE,  /* effects/ensemble: four-voice chorus (Airwindows ChorusEnsemble, modulation ring) */
       FROST_FLUTTER,   /* effects/flutter: tape wow and flutter (Airwindows Flutter2, modulation ring) */
       FROST_FORMANT,   /* effects/formant: vowel formant filter, momentary glide (its own overlay module since 2026-12-16) */
       FROST_ANTDLY,    /* effects/antdly: ANT DELAY, a slapback in the delay ring's tail, beside SHIMMER (no workspace class of its own) */
       FROST_STEPS,     /* effects/steps: tempo-synced step filter (SLICER clock, 2x state-variable filter) */
       FROST_SYNTH,     /* effects/synth: tracking mono synth (SUBOCT detector, PolyBLEP oscillator, 2x state-variable filter) */
       FROST_WHAMMY,    /* effects/whammy: pedal pitch shifter, both directions (DROP's splicer, modulation ring) */
       FROST_GRAIN,     /* effects/grain: granular delay, up to three grains (delay ring, ECO half rate) */
       FROST_PAD,       /* effects/pad: Synth Pad, FREEZE's pad at half rate with AUTO and SWEEP (delay ring) */
       FROST_HARMNY,    /* effects/harmny: diatonic harmonizer, SYNTH's tracker and WHAMMY's splicer (modulation ring) */
       FROST_BASSEQ,    /* effects/basseq: seven-band bass graphic EQ, the GEB-7's bands (EQ-9's sections) */
       FROST_EFFECTS,
       FROST_EMPTY = 255, FROST_PARAMETERS = 10 };
/* Room reserved in the DSP's RAM tables (2026-12-14): an effect or an overlay module more moves no address there.
 * A type goes in one wire byte with seven bits in places: never above 127. */
#define FROST_EFFECT_CAPACITY 120
#define FROST_MODULE_CAPACITY 108   /* 2026-12-16: was 80; the 28 more rows come out of FrostOvlPlanCache.unused (firmware.h), so no LARGE address moves. Under 128: placed/copy_mask are 128 bits */
typedef char FrostEffectCapacity[(FROST_EFFECTS<=FROST_EFFECT_CAPACITY && FROST_EFFECT_CAPACITY<=127)?1:-1];
/* Original layout: nine types with at most three parameters. Version-1 preset
 * words and version-1 slot replies describe exactly this subset. */
#define FROST_LEGACY_EFFECTS 9u
#define FROST_LEGACY_PARAMETERS 3u
/* Parameter flags. STEPPED values (modes/switches) bypass smoothing so the
 * kernel never sees an intermediate mode. */
#define FROST_PARAM_STEPPED 1u
#ifndef FROST_SLOT_COUNT   /* a test harness may build another count, e.g. -DFROST_SLOT_COUNT=9u */
#define FROST_SLOT_COUNT 9u
#endif
/* One delay ring (FrostDelay), but since 2026-12-20 up to two delay-class blocks may share it: a tail delay
 * (frost_ring_tail_ok) in the free end beside an owner that leaves one (frost_ring_owner_ok); frost_ring_step
 * below says which pairs. A third, a DUCKVERB, may play from the reverb workspace when no reverb-class block is in
 * the chain (option 2, frost_ring_duck_moves). The route code counts up to this many; the pairing rule does the rest. */
#define FROST_DELAY_WORKSPACES 3u
#ifndef FROST_MOD_WORKSPACES
#ifdef FROST_IR_LINK
/* Stage 5 (31y16): the DSP RAM freed by moving the IR to the controller holds
 * a third modulation workspace, so NAM + CE-2 + DROP (or POG) fit together. */
#define FROST_MOD_WORKSPACES 3u
#else
#define FROST_MOD_WORKSPACES 2u
#endif
#endif
#define FROST_REVERB_WORKSPACES 1u
/* Exclusive large-workspace classes. A model in a class needs one free object
 * of that class; models without a class keep all state in the slot. */
enum { FROST_WORKSPACE_NONE, FROST_WORKSPACE_IR, FROST_WORKSPACE_DELAY, FROST_WORKSPACE_MODULATION, FROST_WORKSPACE_REVERB };
/* 31b, DSP target only: always inlined, so size-optimized (FROST_COLD) callers
 * never emit out-of-line copies into the boot-adjacent flash region. Other
 * builds (host, controller) are unchanged. */
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(__GNUC__)
#define FROST_META_INLINE static inline __attribute__((always_inline))
#else
#define FROST_META_INLINE static inline
#endif
FROST_META_INLINE unsigned frost_type_workspace(unsigned type)
{
    switch(type){
    case FROST_IR:return FROST_WORKSPACE_IR;
    case FROST_DELAY:case FROST_DD3:case FROST_DM2:case FROST_TAPE:case FROST_PINGPONG:case FROST_SHIMMER:case FROST_FREEZE:case FROST_REVERSE:case FROST_LOFI:case FROST_VERBITY2:case FROST_DUCKVERB:case FROST_CLEARCOAT:case FROST_DUALECHO:case FROST_TAPESTOP:case FROST_PITCHDLY:case FROST_HAVOC:case FROST_GRAIN:case FROST_PAD:return FROST_WORKSPACE_DELAY;
    case FROST_CHORUS:case FROST_FLANGER:case FROST_CE2:case FROST_MISTRESS:case FROST_M117:case FROST_VB2:case FROST_POG:case FROST_DROP:case FROST_DOUBLER:case FROST_GLITCH:case FROST_RICOCHET:
    case FROST_NASTY:case FROST_ENSEMBLE:case FROST_FLUTTER:case FROST_WHAMMY:case FROST_HARMNY:
        return FROST_WORKSPACE_MODULATION;
    case FROST_REVERB:case FROST_RV6:case FROST_SPRING:return FROST_WORKSPACE_REVERB;
    default:return FROST_WORKSPACE_NONE;
    }
}
FROST_META_INLINE unsigned frost_type_is_modulation(unsigned type)
{return frost_type_workspace(type)==FROST_WORKSPACE_MODULATION;}
FROST_META_INLINE unsigned frost_type_is_delay(unsigned type)
{return frost_type_workspace(type)==FROST_WORKSPACE_DELAY;}
FROST_META_INLINE unsigned frost_type_is_reverb(unsigned type)
{return frost_type_workspace(type)==FROST_WORKSPACE_REVERB;}
/* ANT DELAY (effects/antdly) uses the delay ring's words FROST_ANTDLY_OFF.. (the tail), so it is not a
 * delay-class type: it joins at most one delay-class block, and only one that leaves the tail unused (frost_antdly_step).
 * Ring words each partner uses from the start (effects/antdly/antdly.c checks them against the partners'
 * own constants); any other delay-class type uses the whole ring. */
#define FROST_ANTDLY_OFF 18432u
FROST_META_INLINE unsigned frost_antdly_partner_ok(unsigned type)
{return type==FROST_SHIMMER || type==FROST_FREEZE || type==FROST_REVERSE || type==FROST_LOFI || type==FROST_DUCKVERB || type==FROST_PITCHDLY;}
/* 2026-12-20: tail delays. DIGI, TAPE, BBD and PING can run in the delay ring's free end beside one delay-class
 * owner that leaves room (the reverbs on the ring, FREEZE and PITCH DELAY). The owner keeps the ring's start and its
 * header (position, valid, rate); the tail delay keeps its position, fill count and resampler in its own slot state
 * (FrostRingView, effects/delay/delay.h) and its TIME is capped by the room left (frost_ring_tail_len). Words each
 * owner uses from the start (each owner's file checks them against its own constants); VERBITY2 and CLEARCOAT use
 * less in QUALITY STD. */
#define FROST_RING_WORDS 22088u   /* FROST_DELAY_WORDS (effects/delay/delay.h checks it) */
#define FROST_RING_VB_STD 8736u   /* VERBITY2 STD window (effects/verbity2) */
#define FROST_RING_CC_STD 10586u
#define FROST_RING_CC_HQ 21142u   /* 21,141 words, and starts are even */
#define FROST_RING_RV_STD 8192u   /* REVERSE STD window (effects/reverse; 2026-12-20, option 1) */
#define FROST_RING_SH_STD 15360u  /* SHIMMER STD words beside a tail delay (effects/shimmer; 2026-12-20, option 1) */
FROST_META_INLINE unsigned frost_ring_tail_ok(unsigned type)
{return type==FROST_DD3 || type==FROST_TAPE || type==FROST_DM2 || type==FROST_PINGPONG;}
FROST_META_INLINE unsigned frost_ring_owner_ok(unsigned type)
{return frost_antdly_partner_ok(type) || type==FROST_VERBITY2 || type==FROST_CLEARCOAT;}
/* An owner whose pedal kernel has two parts (effects/delay/delay.h FROST_RING_PARTS): it starts empty when a tail delay
 * joins or leaves it (engine/chain.h frost_ring_bind), because the two parts lay out its ring differently. */
FROST_META_INLINE unsigned frost_ring_owner_parts(unsigned type){return type==FROST_CLEARCOAT || type==FROST_VERBITY2 || type==FROST_SHIMMER || type==FROST_REVERSE;}
/* Each owner's room in one word (one small switch in every tail delay's module): bits 0..13, the first ring word the
 * tail delay may use, halved, with the owner's QUALITY at 0; bits 14..27, the same at 1; bits 28..30, that QUALITY
 * parameter (7: none). Every start is even. */
typedef char FrostRingStartsEven[(FROST_RING_CC_STD%2u==0u && FROST_RING_CC_HQ%2u==0u)?1:-1];
#define FROST_RING_ROOM(q0,q1,k) ((unsigned)(q0)/2u|(unsigned)(q1)/2u<<14|(unsigned)(k)<<28)
FROST_META_INLINE unsigned frost_ring_room(unsigned owner)
{
    switch(owner){
    case FROST_SHIMMER:return FROST_RING_ROOM(FROST_RING_SH_STD,18432u,6u);   /* QUALITY 0 STD, 1 HQ (2026-12-20: STD in 15,360) */
    case FROST_FREEZE:return FROST_RING_ROOM(17634u,17634u,7u);
    case FROST_REVERSE:return FROST_RING_ROOM(FROST_RING_RV_STD,16384u,4u);  /* QUALITY 0 STD, 1 HQ (2026-12-20: STD in 8,192) */
    case FROST_PITCHDLY:return FROST_RING_ROOM(16384u,16384u,7u);
    case FROST_LOFI:return FROST_RING_ROOM(8192u,8192u,7u);
    case FROST_DUCKVERB:return FROST_RING_ROOM(4096u,4096u,7u);
    case FROST_VERBITY2:return FROST_RING_ROOM(20520u,FROST_RING_VB_STD,5u);   /* QUALITY 0 HQ, 1 STD */
    case FROST_CLEARCOAT:return FROST_RING_ROOM(FROST_RING_CC_STD,FROST_RING_CC_HQ,3u);  /* QUALITY 0 STD, 1 HQ */
    default:return FROST_RING_ROOM(FROST_RING_WORDS,FROST_RING_WORDS,7u);
    }
}
/* The controller plays the NAM and the cabinet in one go, so an IR block stands right after the NAM (EMPTY blocks between
 * them aside): any other order puts it there. order[position] = slot. */
static inline void frost_pair_order(const uint8_t *types,uint8_t *order,unsigned n)
{
    unsigned i,nam=n,ir=n;uint8_t slot;
    for(i=0;i<n;++i){if(types[order[i]]==FROST_NAM && nam==n)nam=i;if(types[order[i]]==FROST_IR && ir==n)ir=i;}
    if(nam==n || ir==n)return;
    if(ir>nam){for(i=nam+1u;i<ir && types[order[i]]==FROST_EMPTY;++i){}if(i==ir)return;}
    slot=order[ir];
    if(ir>nam)for(i=ir;i>nam+1u;--i)order[i]=order[i-1u];
    else{for(i=ir;i<nam;++i)order[i]=order[i+1u];--nam;}
    order[nam+1u]=slot;
}
/* The owner's QUALITY parameter that changes the words it uses, or FROST_PARAMETERS (none). */
FROST_META_INLINE unsigned frost_ring_owner_q(unsigned owner)
{unsigned k=frost_ring_room(owner)>>28;return k<7u?k:FROST_PARAMETERS;}
/* First ring word the tail delay may use in a room word (q: the owner's QUALITY value). */
#define frost_ring_room_start(room,q) (2u*((((q)>0.5f)?(room)>>14:(room))&0x3FFFu))
FROST_META_INLINE unsigned frost_ring_tail_start(unsigned owner,float q)
{return frost_ring_room_start(frost_ring_room(owner),q);}
/* Ring words the tail delay works in from start: BBD's ring is masked (a power of two, at most its 8,192). */
FROST_META_INLINE unsigned frost_ring_tail_len(unsigned tail,unsigned start)
{unsigned room=start<FROST_RING_WORDS?FROST_RING_WORDS-start:0u,m=8192u;if(tail!=FROST_DM2)return room;while(m>room)m>>=1;return m;}
/* The longest delay a tail delay reaches in its ring, in its core samples (DIGI, TAPE HQ, BBD, PING: 24,000 Hz; TAPE
 * STD: 12,000 Hz; PING: one hop, the ring holds two). Each kernel clamps TIME to it. */
#define FROST_RING_TAIL_FULL(tail) (tail==FROST_PINGPONG?9600u:tail==FROST_DM2?7200u:19200u)
FROST_META_INLINE unsigned frost_ring_tail_most(unsigned tail,unsigned len)
{
    unsigned most=len>3u?len-3u:0u,full=FROST_RING_TAIL_FULL(tail);   /* PING 400, BBD 300, else 800 ms */
    if(tail==FROST_PINGPONG)most>>=1;
    if(tail==FROST_DM2)most=most-most/512u;   /* the clock wobble reads up to 0.15 % further */
    return most<full?most:full;
}
/* The TIME parameter of a tail delay (DIGI: TIME is its third control). */
FROST_META_INLINE unsigned frost_ring_tail_time_p(unsigned tail){return tail==FROST_DD3?2u:0u;}
/* Pairing rule on the ring, one type at a time inside the existing slot loops (start at 0). Bits 0..1: ANT DELAYs
 * (a second sets bit 1), bits 2..3: delay-class blocks other than DUCKVERB (up to 3), bit 4: a tail delay, bit 5: an
 * owner that leaves room (DUCKVERB aside), bit 6: a delay-class block that fills ANT DELAY's tail, bits 7..8: DUCKVERBs
 * (up to 3), bit 9: a reverb-class block (REVERB, SPACE, SPRING). */
FROST_META_INLINE unsigned frost_ring_step(unsigned st,unsigned type)
{
    if(type==FROST_ANTDLY)return (st&3u)?st|2u:st|1u;
    if(frost_type_is_reverb(type))return st|512u;
    if(type==FROST_DUCKVERB){unsigned k=(st>>7)&3u;return k<3u?(st&~384u)|((k+1u)<<7):st;}
    if(frost_type_is_delay(type)){
        unsigned d=(st>>2)&3u;if(d<3u)st=(st&~12u)|((d+1u)<<2);
        if(frost_ring_tail_ok(type))st|=16u;
        if(frost_ring_owner_ok(type))st|=32u;
        if(!frost_antdly_partner_ok(type))st|=64u;
    }
    return st;
}
/* 2026-12-20 (option 2): whether one DUCKVERB plays from the reverb workspace instead of the ring. Only with no
 * reverb-class block, beside another delay-class block, and only when the ring could not hold them as before (one
 * DUCKVERB as the owner beside one tail delay keeps that pair), so every chain admitted before keeps its layout. */
FROST_META_INLINE unsigned frost_ring_duck_moves(unsigned st)
{unsigned d=(st>>2)&3u,k=(st>>7)&3u;return k && !(st&512u) && d+k>=2u && !(k==1u && d==1u && (st&16u));}
/* One ANT DELAY at most, beside no tail-filling block; or a tail delay and an owner, without ANT DELAY. A DUCKVERB
 * that moves (above) is no ring user; one that stays is an owner. */
FROST_META_INLINE unsigned frost_ring_admits(unsigned st)
{
    unsigned a=st&3u,d=(st>>2)&3u,k=(st>>7)&3u,moved=frost_ring_duck_moves(st),users=d+k-moved;
    if(a>1u)return 0u;
    if(users<=1u)return !(a && (st&64u));
    return users==2u && !a && (st&16u) && ((st&32u) || k>moved);
}
/* The ring's layout for an admitted chain: bit 0, a tail delay shares the ring with an owner; bit 1, a DUCKVERB plays
 * from the reverb workspace (frost_ring_duck_moves). Decides which kernel part each delay-class type loads. */
FROST_META_INLINE unsigned frost_ring_layout_of(unsigned st)
{unsigned d=(st>>2)&3u,k=(st>>7)&3u,moved=frost_ring_duck_moves(st);return (d+k-moved==2u?1u:0u)|(moved<<1);}
FROST_META_INLINE unsigned frost_ring_layout(const unsigned *types,unsigned n)
{unsigned i,st=0;for(i=0;i<n;++i)st=frost_ring_step(st,types[i]);return frost_ring_layout_of(st);}
/* Route admission, one type at a time inside the existing slot loops: start at 0, step every type, and
 * frost_antdly_admits says whether the route may hold it: at most one ANT DELAY (a second adds 4), and the
 * ring's owner, if any, a partner (bit 1 marks one that fills the tail; bit 0 is ANT DELAY). */
FROST_META_INLINE unsigned frost_antdly_step(unsigned st,unsigned type)
{if(type==FROST_ANTDLY)return st+((st&1u)?4u:1u);if(frost_type_is_delay(type) && !frost_antdly_partner_ok(type))st|=2u;return st;}
#define frost_antdly_admits(st) ((st)<3u)
/* The release DSP checks the rule in dsp-data flash (frost_ovl_admit_tail, firmware/dsp/overlay_plan.h), reached
 * from the overlay admission every route and preset write passes, so the LARGE route code keeps its size. */
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
#define FROST_ANTDLY_IN_ADMISSION 1
#endif
/* The route code steps and checks through these, so the release build compiles it to the code of before; there the
 * route commit also leaves ANT DELAY without its ring, and frost_ovl_plan_load (dsp-data flash) binds it. */
#ifdef FROST_ANTDLY_IN_ADMISSION
#define FROST_ANTDLY_RING_HERE(type) frost_type_is_delay(type)
#define FROST_ANTDLY_DECL
#define FROST_ANTDLY_STEP(st,type) ((void)0)
#define FROST_ANTDLY_REFUSES(st) 0
#else
#define FROST_ANTDLY_RING_HERE(type) (frost_type_is_delay(type) || (type)==FROST_ANTDLY)
#define FROST_ANTDLY_DECL unsigned ants=0;
#define FROST_ANTDLY_STEP(st,type) ((st)=frost_ring_step((st),(type)))   /* 2026-12-20: ANT DELAY's rule and the tail delays' */
#define FROST_ANTDLY_REFUSES(st) (!frost_ring_admits(st))
#endif
/* Defaults are a preset contract, not the number of registered effect types. */
static inline unsigned frost_default_type(unsigned slot)
{
    /* Slots 4.. are EMPTY (a zero-filled tail would be GAIN). */
    static const unsigned types[4]={FROST_GAIN,FROST_GATE,FROST_EQ,FROST_IR};
    return slot<4u?types[slot]:FROST_EMPTY;
}
typedef struct {
    const char *name;
    float minimum, maximum, initial;
    unsigned flags;
} FrostParameter;
typedef struct {
    const char *name, *unit;
    int minimum, maximum, step, initial, scale;
    const char *const *labels; /* optional names for STEPPED integer values */
} FrostControlParameter;

#define FROST_PARAM_GAIN(X) X("GAIN","GAIN","DB",-240,240,5,0,10,-24.0f,24.0f,0.0f),X("BRIGHT","BRIGHT","",0,1,1,0,1,0.0f,1.0f,0.0f)
#define FROST_PARAM_GATE(X) X("THRESHOLD","THRESH","",10,100000,100,1000,1000000,0.00001f,0.1f,0.001f)
#define FROST_PARAM_EQ_LOW(X) X("LOW","LOW","X",0,2000,25,1000,1000,0.0f,2.0f,1.0f)
#define FROST_PARAM_EQ_MID(X) X("MID","MID","X",0,2000,25,1000,1000,0.0f,2.0f,1.0f)
#define FROST_PARAM_EQ_HIGH(X) X("HIGH","HIGH","X",0,2000,25,1000,1000,0.0f,2.0f,1.0f)
#define FROST_PARAM_IR_LEVEL(X) X("LEVEL","LEVEL","X",0,2000,25,1600,1000,0.0f,2.0f,1.6f)
/* 32c: cabinet LOW CUT / HIGH CUT in Hz. 0 (and LOW CUT below 20, HIGH CUT
 * below 1000 or at 20000) is off, so older presets, which store 0 or omit
 * these parameters, sound exactly as before. */
#define FROST_PARAM_IR_LOW_CUT(X) X("LOW CUT","LOW CUT","HZ",0,400,10,0,1,0.0f,400.0f,0.0f)
#define FROST_PARAM_IR_HIGH_CUT(X) X("HIGH CUT","HIGH CUT","HZ",1000,20000,250,20000,1,0.0f,20000.0f,20000.0f)
#define FROST_PARAM_OD_DRIVE(X) X("DRIVE","DRIVE","X",1000,20000,250,4000,1000,1.0f,20.0f,4.0f)
#define FROST_PARAM_OD_TONE(X) X("TONE","TONE","",0,1000,25,500,1000,0.0f,1.0f,0.5f)
#define FROST_PARAM_OD_LEVEL(X) X("LEVEL","LEVEL","X",0,2000,25,500,1000,0.0f,2.0f,0.5f)
#define FROST_PARAM_DELAY_TIME(X) X("TIME","TIME","MS",1,459,5,250,1,1.0f,459.0f,250.0f)
#define FROST_PARAM_DELAY_FEEDBACK(X) X("FEEDBACK","FEEDBACK","",0,950,25,350,1000,0.0f,0.95f,0.35f)
#define FROST_PARAM_DELAY_MIX(X) X("MIX","MIX","",0,1000,25,300,1000,0.0f,1.0f,0.3f)
#define FROST_PARAM_CHORUS_RATE(X) X("RATE","RATE","HZ",50,5000,50,800,1000,0.05f,5.0f,0.8f)
#define FROST_PARAM_FLANGER_RATE(X) X("RATE","RATE","HZ",50,5000,50,300,1000,0.05f,5.0f,0.3f)
#define FROST_PARAM_MOD_DEPTH(X) X("DEPTH","DEPTH","",0,1000,25,500,1000,0.0f,1.0f,0.5f)
#define FROST_PARAM_CHORUS_MIX(X) X("MIX","MIX","",0,1000,25,300,1000,0.0f,1.0f,0.3f)
#define FROST_PARAM_FLANGER_REGEN(X) X("FEEDBACK","FEEDBACK","",-900,900,25,500,1000,-0.9f,0.9f,0.5f)
#define FROST_PARAM_REVERB_DECAY(X) X("DECAY","DECAY","",0,950,25,750,1000,0.0f,0.95f,0.75f)
#define FROST_PARAM_REVERB_DAMP(X) X("DAMP","DAMP","",0,1000,25,500,1000,0.0f,1.0f,0.5f)
#define FROST_PARAM_REVERB_MIX(X) X("MIX","MIX","",0,1000,25,250,1000,0.0f,1.0f,0.25f)
/* QUALITY: 0 = STD (half-rate FDN, about half the DSP), 1 = HQ (full-rate
 * FDN). Stepped, stored in the slot's fourth parameter float; presets
 * written before this parameter existed store 0 there, so they load STD
 * with DECAY/DAMP/MIX untouched. The named-macro plumbing below gives it
 * the STEPPED DSP flag and the STD/HQ control labels like library
 * switches (FROST_SWITCH in engine/library.h). */
/* CHORUS INSTR: 0 = GTR (the chorus as before), 1 = BASS (the lows under 120 Hz pass clean, only the highs
 * are chorused). Stepped, the fourth parameter float; presets from before it store 0 there and load GTR. */
#define FROST_PARAM_CHORUS_INSTR(X) X("INSTR","INSTR","",0,1,1,0,1,0.0f,1.0f,0.0f)
#define FROST_PARAM_REVERB_QUALITY(X) X("QUALITY","QUALITY","",0,1,1,0,1,0.0f,1.0f,0.0f)
/* Diagnostic asset control: not an IR DSP parameter or a cabinet selector. */
#define FROST_DIAGNOSTIC_TAPS(X) X("TAPS","TAPS","",16,512,16,128,1,16.0f,512.0f,128.0f)
#define FROST_PARAM_ENABLE(X) X("ENABLE","ENABLE","",0,1,1,1,1,0.0f,1.0f,1.0f)

#define FROST_GAIN_PARAMETERS(X) FROST_PARAM_GAIN(X)
#define FROST_GATE_PARAMETERS(X) FROST_PARAM_GATE(X)
#define FROST_EQ_PARAMETERS(X) FROST_PARAM_EQ_LOW(X),FROST_PARAM_EQ_MID(X),FROST_PARAM_EQ_HIGH(X)
#define FROST_IR_PARAMETERS(X) FROST_PARAM_IR_LEVEL(X),FROST_PARAM_IR_LOW_CUT(X),FROST_PARAM_IR_HIGH_CUT(X)
#define FROST_OVERDRIVE_PARAMETERS(X) FROST_PARAM_OD_DRIVE(X),FROST_PARAM_OD_TONE(X),FROST_PARAM_OD_LEVEL(X)
#define FROST_DELAY_PARAMETERS(X) FROST_PARAM_DELAY_TIME(X),FROST_PARAM_DELAY_FEEDBACK(X),FROST_PARAM_DELAY_MIX(X)
#define FROST_CHORUS_PARAMETERS(X) FROST_PARAM_CHORUS_RATE(X),FROST_PARAM_MOD_DEPTH(X),FROST_PARAM_CHORUS_MIX(X),FROST_PARAM_CHORUS_INSTR(X)
#define FROST_FLANGER_PARAMETERS(X) FROST_PARAM_FLANGER_RATE(X),FROST_PARAM_MOD_DEPTH(X),FROST_PARAM_FLANGER_REGEN(X)
#define FROST_REVERB_PARAMETERS(X) FROST_PARAM_REVERB_DECAY(X),FROST_PARAM_REVERB_DAMP(X),FROST_PARAM_REVERB_MIX(X),FROST_PARAM_REVERB_QUALITY(X)
#define FROST_PARAMETER_DSP(name,label,unit,lo,hi,step,initial,scale,dlo,dhi,dinitial) \
    {name,dlo,dhi,dinitial,0u}
#define FROST_PARAMETER_CONTROL(name,label,unit,lo,hi,step,initial,scale,dlo,dhi,dinitial) \
    {label,unit,lo,hi,step,initial,scale,0}
#define FROST_GAIN_NAME "GAIN"
#define FROST_GATE_NAME "GATE"
#define FROST_EQ_NAME "EQ"
#define FROST_IR_NAME "IR"
#define FROST_OVERDRIVE_NAME "DRIVE"
#define FROST_DELAY_NAME "DELAY"
#define FROST_CHORUS_NAME "CHORUS"
#define FROST_FLANGER_NAME "FLANGE"
#define FROST_REVERB_NAME "REVERB"
#define FROST_GAIN_TITLE "GAIN BOOST"
#define FROST_GATE_TITLE "NOISE GATE"
#define FROST_EQ_TITLE "THREE BAND EQ"
#define FROST_IR_TITLE "CABINET IR"
#define FROST_OVERDRIVE_TITLE "OVERDRIVE"
#define FROST_DELAY_TITLE "MONO DELAY"
#define FROST_CHORUS_TITLE "MONO CHORUS"
#define FROST_FLANGER_TITLE "MONO FLANGER"
#define FROST_REVERB_TITLE "MONO REVERB"
static const char *const frost_labels_reverb_quality[]={"STD","HQ"};
#define FROST_GAIN_PARAMETER_COUNT 2u
#define FROST_GATE_PARAMETER_COUNT 1u
#define FROST_EQ_PARAMETER_COUNT 3u
#define FROST_IR_PARAMETER_COUNT 3u
#define FROST_OVERDRIVE_PARAMETER_COUNT 3u
#define FROST_DELAY_PARAMETER_COUNT 3u
#define FROST_CHORUS_PARAMETER_COUNT 4u
#define FROST_FLANGER_PARAMETER_COUNT 3u
#define FROST_REVERB_PARAMETER_COUNT 4u
#endif
