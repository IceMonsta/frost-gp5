#include "extras.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
/* 32l effects. Parameters arrive in the library's human units (engine/library.h):
 * knobs 0..100, rates in Hz, times in ms, gains in dB, switches 0/1. */

/* ROTARY: rotating-speaker style. An 800 Hz split sends the lows to a slow
 * "drum" (amplitude modulation) and the highs to a "horn" (amplitude
 * modulation plus a short Doppler delay). SPEED switches SLOW/FAST; both
 * rotors glide to the new speed with inertia (horn ~0.6 s, drum ~2.5 s).
 * BALANCE 50 = equal drum and horn; LEVEL 50 = unity. INSTR BASS: the drum
 * leaves the lows below 120 Hz steady and swirls only the rest of its band. */
void frost_rotary_reset(FrostRotary *s){memset(s,0,sizeof(*s));s->horn_rate=0.8f;s->drum_rate=0.67f;s->drum_phase=0.25f;}
/* One call a block (2026-12-15): knob values once, rotors and filters in locals, the two sines
 * inlined (they were two far calls a sample). The per-sample entry is a one-sample block
 * (bit-identical). */
FROST_HOT FROST_NOINLINE FROST_OVL(rotary) void frost_rotary_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostRotary *s=(FrostRotary *)state;unsigned m,pos=s->pos;
    const unsigned bass=frost_bass_on(p[4]);
    const float fast=p[0]>0.5f?1.0f:0.0f,depth=p[1]*0.01f,bal=p[2]*0.01f,level=frost_level(p[3]),gs=bass?frost_onepole(120.0f):0.0f;
    const float horn_to=0.8f+6.0f*fast,drum_to=0.67f+5.23f*fast,swing=5.44217687f*depth,horn_am=0.45f*depth,drum_am=0.30f*depth;
    float horn_rate=s->horn_rate,drum_rate=s->drum_rate,horn_phase=s->horn_phase,drum_phase=s->drum_phase,split=s->split,tone=s->tone,sub=s->sub;
    float wh=bal*2.0f,wd=(1.0f-bal)*2.0f;
    if(wh>1.0f)wh=1.0f;if(wd>1.0f)wd=1.0f;
    (void)p_start;
    for(m=0;m<n;++m){
        const float xm=x[m];float lo,hi,sh,sd,d,f,a,b;unsigned i,j,k;
        horn_rate+=(horn_to-horn_rate)*3.472875e-05f;
        drum_rate+=(drum_to-drum_rate)*8.360625e-06f;
        horn_phase=frost_phase_advance(horn_phase,horn_rate);
        drum_phase=frost_phase_advance(drum_phase,drum_rate);
        sh=frost_sin01_inl(horn_phase);sd=frost_sin01_inl(drum_phase);
        lo=frost_lp(&split,xm,0.0947930501f);                    /* frost_onepole(800) */
        hi=xm-lo;
        s->line[pos]=hi;
        d=6.53061224f+swing*sh;                                        /* 1..11 samples (~0.25 ms swing) */
        i=(unsigned)d;f=d-(float)i;
        j=(pos+FROST_ROTARY_LINE-i)&(FROST_ROTARY_LINE-1u);k=(j+FROST_ROTARY_LINE-1u)&(FROST_ROTARY_LINE-1u);
        a=s->line[j];b=s->line[k];
        pos=(pos+1u)&(FROST_ROTARY_LINE-1u);
        hi=(a+f*(b-a))*(1.0f-horn_am*(0.5f+0.5f*sh));
        hi=frost_lp(&tone,hi,0.439900846f);                     /* frost_onepole(6000): horn top roll-off */
        if(bass){float up=frost_bass_split(&sub,lo,gs);lo=sub+up*(1.0f-drum_am*(0.5f+0.5f*sd));}
        else lo*=1.0f-drum_am*(0.5f+0.5f*sd);
        out[m]=(wd*lo+wh*hi)*level;
    }
    s->horn_rate=horn_rate;s->drum_rate=drum_rate;s->horn_phase=horn_phase;s->drum_phase=drum_phase;
    s->split=split;s->tone=tone;s->pos=pos;
    if(bass)s->sub=sub;
}
FROST_HOT FROST_NOINLINE FROST_OVL(rotary) float frost_rotary_sample(FrostRotary *s,float x,const float *p)
{float y;frost_rotary_block(s,&x,&y,1u,p,0);return y;}

/* RING: classic ring modulator, the input times a sine carrier of FREQ Hz,
 * blended with the dry signal by MIX. */
void frost_ringmod_reset(FrostRingMod *s){s->phase=0.0f;}
/* One call a block (2026-12-15), the sine inlined; the per-sample entry is a one-sample block. */
FROST_HOT FROST_NOINLINE FROST_OVL(ringmod) void frost_ringmod_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostRingMod *s=(FrostRingMod *)state;unsigned i;
    const float m=p[1]*0.01f,rate=p[0];float phase=s->phase;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i],c=frost_sin01_inl(phase);
        phase=frost_phase_advance(phase,rate);
        out[i]=xi+m*(xi*c-xi);
    }
    s->phase=phase;
}
FROST_HOT FROST_NOINLINE FROST_OVL(ringmod) float frost_ringmod_sample(FrostRingMod *s,float x,const float *p)
{float y;frost_ringmod_block(s,&x,&y,1u,p,0);return y;}

/* CRUSH: bit crusher. BITS sets the amplitude resolution (2..16 bits over
 * the +-1 range), RATE the sample-and-hold rate in kHz, MIX the wet share. */
void frost_crusher_reset(FrostCrusher *s){s->held=0.0f;s->acc=1.0f;}
FROST_HOT FROST_NOINLINE FROST_OVL(crusher) float frost_crusher_sample(FrostCrusher *s,float x,const float *p)
{
    s->acc+=p[1]*(1000.0f/FROST_FS);                        /* RATE in kHz */
    if(s->acc>=1.0f){
        float q=frost_exp2(p[0]-1.0f),v=frost_clampf(x,-1.0f,1.0f)*q;
        int n=(int)(v<0.0f?v-0.5f:v+0.5f);
        s->held=(float)n/q;s->acc-=(float)(int)s->acc;
    }
    return x+p[2]*0.01f*(s->held-x);
}

/* H-TREM: harmonic tremolo. A ~650 Hz two-pole split; lows and highs are
 * amplitude-modulated in opposite phase, giving the phasey "brownface" pulse.
 * DEPTH 100 swings each band fully; gains are smoothed (~0.7 ms). */
void frost_harmtrem_reset(FrostHarmTrem *s){memset(s,0,sizeof(*s));s->gl=s->gh=1.0f;}
/* One call a block (2026-12-15), the sine inlined; the per-sample entry is a one-sample block. */
FROST_HOT FROST_NOINLINE FROST_OVL(harmtrem) void frost_harmtrem_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostHarmTrem *s=(FrostHarmTrem *)state;unsigned i;
    const float dep=p[1]*0.01f,rate=p[0],level=frost_level(p[2]);
    float phase=s->phase,gl=s->gl,gh=s->gh,lo1=s->lo1,lo2=s->lo2;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i],lfo=frost_sin01_inl(phase);float lo,hi;
        phase=frost_phase_advance(phase,rate);
        gl+=(1.0f-dep*(0.5f+0.5f*lfo)-gl)*0.0294386683f;
        gh+=(1.0f-dep*(0.5f-0.5f*lfo)-gh)*0.0294386683f;
        lo=frost_lp(&lo2,frost_lp(&lo1,xi,0.0784130429f),0.0784130429f);   /* frost_onepole(650) twice */
        hi=xi-lo;
        out[i]=(lo*gl+hi*gh)*1.25f*level;
    }
    s->phase=phase;s->gl=gl;s->gh=gh;s->lo1=lo1;s->lo2=lo2;
}
FROST_HOT FROST_NOINLINE FROST_OVL(harmtrem) float frost_harmtrem_sample(FrostHarmTrem *s,float x,const float *p)
{float y;frost_harmtrem_block(s,&x,&y,1u,p,0);return y;}

/* BIG PI (internal id MUFF): two cascaded clipping stages (anti-aliased soft clip) and a passive
 * tone stack: TONE blends a ~450 Hz low-pass with a ~1.2 kHz high-pass, so the
 * middle of the knob scoops the mids. SUSTAIN sets the gain (about +17 to
 * +45 dB); VOLUME 50 is near unity at full sustain. */
void frost_muff_reset(FrostMuff *s){memset(s,0,sizeof(*s));}
/* One call a block (2026-12-12): knob values once, states in locals. The per-sample entry is a
 * one-sample block (bit-identical). */
/* INSTR = BASS (effects/common/frost_bass.h): crossover, output low-pass, sign and loudness trim. */
#define MUFF_XOVER 200.0f
#define MUFF_LPF 5000.0f
#define MUFF_SIGN (-1.0f)
#define MUFF_TRIM 1.0f
static inline __attribute__((always_inline)) float muff_step(float x,float drive,float gl,float gh,float *in_hp,float *mid,float *out_hp,float *tl,float *th,float *a0,float *a2)
{
    float y=frost_hp(in_hp,x,0.00520871499f),lo,hi;        /* frost_onepole(40) */
    y=frost_soft_clip_aa(a0,drive*y);
    y=frost_lp(mid,y,0.395587232f);                      /* frost_onepole(5000) */
    y=frost_soft_clip_aa(a2,6.0f*y);
    y=frost_hp(out_hp,y,0.0077927773f);                   /* frost_onepole(60) */
    lo=frost_lp(tl,y,0.0556280969f);                      /* frost_onepole(450) */
    hi=frost_hp(th,y,0.135755248f);                      /* frost_onepole(1200) */
    return gl*lo+gh*hi;
}
FROST_HOT FROST_NOINLINE FROST_OVL(muff) void frost_muff_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostMuff *s=(FrostMuff *)state;
    const float g=p[0]*0.01f,t=p[1]*0.01f,drive=7.0f+170.0f*g*g,level=0.5f*frost_level(p[2]),gl=(1.0f-t)*1.6f*level,gh=t*1.3f*level;
    float in_hp=s->in_hp,mid=s->mid_lp,out_hp=s->out_hp,tl=s->tone_lp,th=s->tone_hp,a0=s->aa[0],a2=s->aa[2];
    (void)p_start;
    {
        float lg=frost_level(p[2]);
        FROST_BASS_LOOP(frost_bass_on(p[3]),&s->bass.lp,&s->bass.sub,&s->bass.aux,x,out,n,MUFF_XOVER,20.0f,MUFF_LPF,lg,MUFF_SIGN,MUFF_TRIM,muff_step(h_,drive,gl,gh,&in_hp,&mid,&out_hp,&tl,&th,&a0,&a2));
    }
    s->in_hp=in_hp;s->mid_lp=mid;s->out_hp=out_hp;s->tone_lp=tl;s->tone_hp=th;s->aa[0]=a0;s->aa[2]=a2;
}
FROST_HOT FROST_NOINLINE FROST_OVL(muff) float frost_muff_sample(FrostMuff *s,float x,const float *p)
{float y;frost_muff_block(s,&x,&y,1u,p,0);return y;}

/* BOOST (type 57) deprecated: merged into GAIN (type 0); old presets map on load. */

/* SWELL: automatic volume swell. When the input envelope falls below half the
 * threshold (silence between notes) the gain resets to zero; the next note
 * then fades in over ATTACK ms (squared ramp). SENS 0..100 lowers the
 * threshold from -30 to -60 dBFS. LEVEL 50 = unity. */
void frost_swell_reset(FrostSwell *s){s->env=0.0f;s->gain=0.0f;}
/* One call a block (2026-12-15): the threshold (a far exp2 call), the ramp step (a divide) and LEVEL
 * once a block instead of once a sample. The per-sample entry is a one-sample block (bit-identical). */
FROST_HOT FROST_NOINLINE FROST_OVL(swell) void frost_swell_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostSwell *s=(FrostSwell *)state;unsigned i;
    const float th=frost_db_to_gain(-30.0f-0.3f*p[1]),half=0.5f*th,step=1000.0f/(FROST_FS*p[0]),level=frost_level(p[2]);
    float env=s->env,gain=s->gain;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i],a=frost_absf(xi);
        env+=(a-env)*(a>env?0.0204147938f:0.00034913039f);               /* ~1 ms attack, ~60 ms release */
        if(env<half)gain=0.0f;
        else if(gain<1.0f){gain+=step;if(gain>1.0f)gain=1.0f;}
        out[i]=xi*gain*gain*level;
    }
    s->env=env;s->gain=gain;
}
FROST_HOT FROST_NOINLINE FROST_OVL(swell) float frost_swell_sample(FrostSwell *s,float x,const float *p)
{float y;frost_swell_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
