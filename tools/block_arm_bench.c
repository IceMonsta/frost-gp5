/* ARM Cortex-M4 bench of ACOUST, FACE, VIBE, BIG PI, BBD and SPRING against TAPE, on settled 64-sample
 * blocks (tools/block_arm_bench.py runs it in the Unicorn emulator). A tree whose kernel has only a
 * sample entry runs it through the loop of engine/effect.c ovl_settled; one with a block entry through
 * block_settled's. Emulator counts, NOT pedal cycles. */
#define FROST_CONTROL_SCHEDULER 1
#define FROST_LARGE_CODE 1
#define FROST_OVERLAYS 1
#include "effects/common/frost_dsp.c"
#include "effects/tape/tape.c"
#include "effects/acoustic/acoustic.c"
#include "effects/vintage_fuzz/vintage_fuzz.c"
#include "effects/modulators/modulators.c"
#include "effects/extras/extras.c"
#include "effects/hlpf/hlpf.c"
#include "effects/gain/gain.c"
#include "effects/delays/delays.c"
#include "effects/reverbs/reverbs16.c"
#include "effects/drives/drives.c"
/* Effects an older tree does not have: there they count as nothing. */
#if __has_include("effects/timmy/timmy.c")
#include "effects/timmy/timmy.c"
#define BENCH_TIMMY 1
#endif
#if __has_include("effects/voice/deess.c")
#include "effects/voice/deess.c"
#include "effects/voice/exciter.c"
#define BENCH_VOICE 1
#endif
#if __has_include("effects/glitch/glitch.c")
#include "effects/stutter/stutter.c"
#include "effects/tapestop/tapestop.c"
#include "effects/glitch/glitch.c"
#include "effects/fracture/fracture.c"
#include "effects/autopan/autopan.c"
#define BENCH_AIRWINDOWS 1
#if __has_include("effects/havoc/havoc.c")
#include "effects/ricochet/ricochet.c"
#include "effects/filtramp/filtramp.c"
#include "effects/havoc/havoc.c"
#define BENCH_MOMENTARY2 1
#endif
#if __has_include("effects/bassdrv/bassdrv.c")
#include "effects/pitchdly/pitchdly.c"
#include "effects/bassdrv/bassdrv.c"
#define BENCH_AIRWINDOWS2 1
#endif
#if __has_include("effects/freqout/freqout.c")
#include "effects/freqout/freqout.c"
#define BENCH_FREQOUT 1
#endif
#if __has_include("effects/powersag/powersag.c")
#include "effects/point/point.c"
#include "effects/gatelope/gatelope.c"
#include "effects/powersag/powersag.c"
#define BENCH_DYN3 1
#endif
#if __has_include("effects/formant/formant.c")
#include "effects/formant/formant.c"
#define BENCH_FORMANT 1
#endif
#if __has_include("effects/steps/steps.c")
#include "effects/steps/steps.c"
#define BENCH_STEPS 1
#endif
#if __has_include("effects/synth/synth.c")
#include "effects/synth/synth.c"
#define BENCH_SYNTH 1
#endif
#if __has_include("effects/whammy/whammy.c")
#include "effects/whammy/whammy.c"
#define BENCH_WHAMMY 1
#endif
#if __has_include("effects/grain/grain.c")
#include "effects/grain/grain.c"
#define BENCH_GRAIN 1
#endif
#if __has_include("effects/pad/pad.c")
#include "effects/pad/pad.c"
#define BENCH_PAD 1
#endif
#if __has_include("effects/harmny/harmny.c")
#include "effects/harmny/harmny.c"
#define BENCH_HARMNY 1
#endif
#if __has_include("effects/basseq/basseq.c")
#include "effects/basseq/basseq.c"
#define BENCH_BASSEQ 1
#endif
#if __has_include("effects/flutter/flutter.c")
#include "effects/nasty/nasty.c"
#include "effects/ensemble/ensemble.c"
#include "effects/flutter/flutter.c"
#define BENCH_ROUND3 1
#endif
#define BENCH_MOMENTARY 1
static FrostModulation bench_mod;
#endif
static FrostDelay bench_ring;
static FrostReverb16 bench_rev;
static union {FrostTape tape;FrostAcoustic acoustic;FrostVintageFuzz fuzz;FrostUniVibe vibe;FrostMuff muff;FrostDM2 dm2;FrostReverbModel16 spring;FrostHlpf hlpf;FrostGainBoost gainboost;FrostDrive drive;float voice[32];float pad[64];} st;   /* pad: room for any 160-byte slot state */
float bench_x[64],bench_y[64],bench_p[12];
uint32_t bench_rng=1u;unsigned bench_t;
float *frost_side,frost_side_buf[64];unsigned frost_side_pos,frost_side_used,frost_stereo_output,frost_side_route_ok;
void *memset(void *d,int c,unsigned n){unsigned char *p=d;while(n--)*p++=(unsigned char)c;return d;}
void *memcpy(void *d,const void *s,unsigned n){unsigned char *p=d;const unsigned char *q=s;while(n--)*p++=*q++;return d;}
void bench_reset(unsigned k)
{
    bench_t=0;bench_rng=1u;memset(&st,0,sizeof st);
    if(k==0){st.tape.ring=&bench_ring;frost_tape_reset(&st.tape);}
    else if(k==1)frost_acoustic_reset(&st.acoustic);
    else if(k==2)frost_vintage_fuzz_reset(&st.fuzz);
    else if(k==3)frost_univibe_reset(&st.vibe);
    else if(k==4)frost_muff_reset(&st.muff);
    else if(k==5){st.dm2.ring=&bench_ring;frost_dm2_reset(&st.dm2);}
    else if(k==7)frost_hlpf_reset(&st.hlpf);
    else if(k==8)frost_gainboost_reset(&st.gainboost);
    else if(k>=9 && k<=11)frost_drive_reset(&st.drive);
#ifdef BENCH_AIRWINDOWS
    else if(k==17)frost_fracture_reset((FrostFracture *)&st);
    else if(k==18){static float side[256];frost_side=side;frost_stereo_output=1u;frost_side_route_ok=1u;frost_autopan_reset((FrostAutopan *)&st);}
#endif
#ifdef BENCH_FREQOUT
    else if(k==24)frost_freqout_reset((FrostFreqout *)&st);
#endif
#ifdef BENCH_DYN3
    else if(k==25)frost_point_reset((FrostPoint *)&st);
    else if(k==26)frost_gatelope_reset((FrostGatelope *)&st);
    else if(k==27)frost_powersag_reset((FrostPowersag *)&st);
#endif
#ifdef BENCH_FORMANT
    else if(k==28){FrostFormant *s=(FrostFormant *)&st;frost_formant_reset(s);s->armed=1;}
#endif
#ifdef BENCH_STEPS
    else if(k==32)frost_steps_reset((FrostSteps *)&st);
#endif
#ifdef BENCH_SYNTH
    else if(k==33)frost_synth_reset((FrostSynth *)&st);
#endif
#ifdef BENCH_WHAMMY
    else if(k==34){FrostWhammy *s=(FrostWhammy *)&st;s->ring=&bench_mod;frost_whammy_reset(s);}
#endif
#ifdef BENCH_GRAIN
    else if(k==35){FrostGrain *s=(FrostGrain *)&st;s->ring=&bench_ring;frost_grain_reset(s);}
#endif
#ifdef BENCH_PAD
    else if(k==36){FrostPad *s=(FrostPad *)&st;s->ring=&bench_ring;frost_pad_reset(s);}
#endif
#ifdef BENCH_HARMNY
    else if(k==37){FrostHarmny *s=(FrostHarmny *)&st;s->ring=&bench_mod;frost_harmny_reset(s);}
#endif
#ifdef BENCH_BASSEQ
    else if(k==38)frost_basseq_reset((FrostBassEq *)&st);
#endif
#ifdef BENCH_ROUND3
    else if(k==29){FrostNasty *s=(FrostNasty *)&st;s->buf=bench_mod.line.pcm;frost_nasty_reset(s);}
    else if(k==30){FrostEnsemble *s=(FrostEnsemble *)&st;s->buf=bench_mod.line.pcm;frost_ensemble_reset(s);}
    else if(k==31){FrostFlutter *s=(FrostFlutter *)&st;s->buf=bench_mod.line.pcm;frost_flutter_reset(s);}
#endif
#ifdef BENCH_AIRWINDOWS2
    else if(k==22){FrostPitchdly *s=(FrostPitchdly *)&st;s->ring=&bench_ring;frost_pitchdly_reset(s);}
    else if(k==23)frost_bassdrv_reset((FrostBassdrv *)&st);
#endif
    else if(k>=14 && k<=16){   /* the momentary effects, already armed: HOLD is bench_p[0] */
#ifdef BENCH_MOMENTARY
        if(k==14){FrostStutter *s=(FrostStutter *)&st;frost_stutter_reset(s);s->armed=1u;}
        else if(k==15){FrostTapeStop *s=(FrostTapeStop *)&st;s->ring=&bench_ring;frost_tapestop_reset(s);s->armed=1u;}
        else{FrostGlitch *s=(FrostGlitch *)&st;s->ring=&bench_mod;frost_glitch_reset(s);s->armed=1u;}
#endif
    }
#ifdef BENCH_VOICE
    else if(k==12)frost_deess_reset((FrostDeess *)&st);
    else if(k==13)frost_exciter_reset((FrostExciter *)&st);
#else
    else if(k==12 || k==13)return;
#endif
    else if(k>=19 && k<=21){
#ifdef BENCH_MOMENTARY2
        if(k==19){FrostRicochet *s=(FrostRicochet *)&st;s->buf=bench_mod.line.pcm;frost_ricochet_reset(s);s->armed=1;}
        else if(k==20){FrostFiltramp *s=(FrostFiltramp *)&st;frost_filtramp_reset(s);s->armed=1;}
        else{FrostHavoc *s=(FrostHavoc *)&st;s->buf=bench_ring.line.pcm;frost_havoc_reset(s);s->armed=1;}
#endif
    }
    else{st.spring.ws=&bench_rev;frost_16_spring_reset(&st.spring);}
}
void bench_fill(unsigned kind)   /* 0: silence, 2: chord plus a pick-like burst every 0.4 s */
{
    unsigned i;
    for(i=0;i<64u;++i,++bench_t){
        float v=0.0f;
        if(kind){
            float t=(float)bench_t*(1.0f/48000.0f),a=82.41f*t,b=123.47f*t,c=164.81f*t;
            v=0.12f*(frost_sin01(a-(float)(int)a)+0.8f*frost_sin01(b-(float)(int)b)+0.6f*frost_sin01(c-(float)(int)c));
            if(bench_t%17640u<200u){bench_rng=bench_rng*1664525u+1013904223u;v+=0.2f*((float)(int32_t)bench_rng*(1.0f/2147483648.0f));}
        }
        bench_x[i]=v;
    }
}
typedef float (*BenchSample)(void *,float,const float *);
typedef void (*BenchBlock)(void *,const float *,float *,unsigned,const float *,const float *);
static inline int bench_valid(float v){return v<=16.0f && v>=-16.0f;}
static __attribute__((noinline)) unsigned by_sample(BenchSample volatile k,float wet)
{unsigned n;for(n=0;n<64u;++n){float in=bench_x[n],y=k(&st,in,bench_p);bench_y[n]=in+wet*(y-in);if(!bench_valid(bench_y[n]))return n;}return n;}
static __attribute__((noinline)) unsigned by_block(BenchBlock volatile k,float wet)
{unsigned n;k(&st,bench_x,bench_y,64u,bench_p,0);for(n=0;n<64u;++n){float in=bench_x[n];bench_y[n]=in+wet*(bench_y[n]-in);if(!bench_valid(bench_y[n]))return n;}return n;}
static void spring_entry(void *s,const float *x,float *y,unsigned n,const float *p,const float *q){(void)q;frost_16_spring_block(s,x,y,n,p);}
#ifdef BENCH_BLOCKS
#define RUN(name) by_block((BenchBlock)frost_##name##_block,1.0f)
#else
#define RUN(name) by_sample((BenchSample)frost_##name##_sample,1.0f)
#endif
void bench_block(unsigned k)
{
    if(k==0)by_block(frost_tape_block,1.0f);
    else if(k==1)RUN(acoustic);
    else if(k==2)RUN(vintage_fuzz);
    else if(k==3)RUN(univibe);
    else if(k==4)RUN(muff);
    else if(k==5)by_block((BenchBlock)frost_dm2_block,1.0f);
    else if(k==7)RUN(hlpf);
    else if(k==8)RUN(gainboost);
    else if(k==9)by_block(frost_rat_block,1.0f);
    else if(k==10)by_block(frost_bluesbreaker_block,1.0f);
    else if(k==11){
#ifdef BENCH_TIMMY
        by_block(frost_timmy_block,1.0f);
#endif
    }else if(k>=14 && k<=16){
#ifdef BENCH_MOMENTARY
        by_block(k==14?frost_stutter_block:k==15?frost_tapestop_block:frost_glitch_block,1.0f);
#endif
    }else if(k==17 || k==18){
#ifdef BENCH_AIRWINDOWS
        if(k==18)frost_side_pos=0u;
        by_block(k==17?frost_fracture_block:frost_autopan_block,1.0f);
#endif
    }else if(k>=19 && k<=21){
#ifdef BENCH_MOMENTARY2
        by_block(k==19?frost_ricochet_block:k==20?frost_filtramp_block:frost_havoc_block,1.0f);
#endif
    }else if(k>=25 && k<=27){
#ifdef BENCH_DYN3
        by_block(k==25?frost_point_block:k==26?frost_gatelope_block:frost_powersag_block,1.0f);
#endif
    }else if(k>=29 && k<=31){
#ifdef BENCH_ROUND3
        by_block(k==29?frost_nasty_block:k==30?frost_ensemble_block:frost_flutter_block,1.0f);
#endif
    }else if(k==37){
#ifdef BENCH_HARMNY
        by_block(frost_harmny_block,1.0f);
#endif
    }else if(k==38){
#ifdef BENCH_BASSEQ
        by_block(frost_basseq_block,1.0f);
#endif
    }else if(k==36){
#ifdef BENCH_PAD
        by_block(frost_pad_block,1.0f);
#endif
    }else if(k==35){
#ifdef BENCH_GRAIN
        by_block(frost_grain_block,1.0f);
#endif
    }else if(k==34){
#ifdef BENCH_WHAMMY
        by_block(frost_whammy_block,1.0f);
#endif
    }else if(k==33){
#ifdef BENCH_SYNTH
        by_block(frost_synth_block,1.0f);
#endif
    }else if(k==32){
#ifdef BENCH_STEPS
        by_block(frost_steps_block,1.0f);
#endif
    }else if(k==28){
#ifdef BENCH_FORMANT
        by_block(frost_formant_block,1.0f);
#endif
    }else if(k==24){
#ifdef BENCH_FREQOUT
        by_block(frost_freqout_block,1.0f);
#endif
    }else if(k==22 || k==23){
#ifdef BENCH_AIRWINDOWS2
        by_block(k==22?frost_pitchdly_block:frost_bassdrv_block,1.0f);
#endif
    }else if(k==12 || k==13){
#ifdef BENCH_VOICE
        by_block(k==12?frost_deess_block:frost_exciter_block,1.0f);
#endif
    }
    else by_block(spring_entry,1.0f);
}
void _start(void){for(;;);}
