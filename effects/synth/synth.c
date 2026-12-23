/* SYNTH: a tracking mono synth for the Frost GP-5, written for this firmware (see synth.h). */
#include "synth.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define SY_TOP 8000.0f        /* no cutoff above this */
#define SY_OCTAVES 5.0f       /* ENV 100 */
#define SY_ENVGAIN 0.8f       /* voice level against the guitar envelope (host-calibrated, tests/test_synth.py) */
/* Each wave scaled to the RMS of the saw, so WAVE does not change the level: SQR 1, PULSE (25 %, centred) 0.866,
 * SINE 0.7071, TRI the saw's. */
#define SY_SQR 0.57735f
#define SY_PULSE 0.66667f
#define SY_SINE 0.81650f      /* sine: RMS 0.7071 -> the saw's 0.5774 (TRI's RMS is the saw's already) */
#define SY_TOUCH 4.0f         /* an envelope of 0.25 opens the filter all the way (ENV) */

static inline __attribute__((always_inline)) float sy_exp2(float x)   /* 2^x, x in [-20, 20], inline (as STEPS) */
{
    union {float f;uint32_t u;} v;int i;float fr;
    if(x<-20.0f)x=-20.0f;else if(x>20.0f)x=20.0f;
    i=(int)(x+32.0f)-32;fr=x-(float)i;v.u=(uint32_t)(i+127)<<23;
    return v.f*(1.0f+fr*(0.6960656f+fr*(0.2244002f+fr*0.0794938f)));
}
static inline __attribute__((always_inline)) float sy_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
/* PolyBLEP correction for a step of +1 .. -1 at phase 0; t in [0,1), r = 1 / step. */
static inline __attribute__((always_inline)) float sy_blep(float t,float dt,float r)
{
    if(t<dt){t*=r;return t+t-t*t-1.0f;}
    if(t>1.0f-dt){t=(t-1.0f)*r;return t*t+t+t+1.0f;}
    return 0.0f;
}

void frost_synth_reset(FrostSynth *s)
{
    frost_nt_reset(&s->lo);frost_nt_reset(&s->hi);
    s->hp=0.0f;s->ff1=s->ff2=-1.0f;
    s->inc=1.0f/435.0f;s->phase=0.0f;s->env=0.0f;
    s->low=s->band=s->f=0.0f;s->tick=0;
}

/* One block. Knob-derived values once a call (inline arithmetic, cheap enough to redo on every sample
 * entry call); tracking, oscillator, envelope and filter per sample; the coefficient every 8 samples by
 * the state's count. The per-sample entry is a one-sample block, so block == sample. */
FROST_HOT FROST_NOINLINE FROST_OVL(synth) void frost_synth_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostSynth *s=(FrostSynth *)state;unsigned i;
    const unsigned wave=p[0]<0.5f?0u:p[0]<1.5f?1u:p[0]<2.5f?2u:p[0]<3.5f?3u:4u,   /* SQR SAW PULSE SINE TRI */
        oct=p[1]<0.5f?0u:p[1]<1.5f?1u:p[1]<2.5f?2u:3u;          /* -2 -1 0 +1 */
    const float mult=oct==0u?0.25f:oct==1u?0.5f:oct==2u?1.0f:2.0f,
        base=100.0f*sy_exp2(frost_clampf(p[2],0.0f,100.0f)*0.0643856f),          /* 100 Hz .. 8 kHz */
        q=1.4142136f*sy_exp2(frost_clampf(p[3],0.0f,100.0f)*-0.045f),            /* damping 1.41 .. 0.062 */
        envoct=frost_clampf(p[4],0.0f,100.0f)*(SY_OCTAVES/100.0f),
        a_att=1.0f/(0.002f*FROST_FS),
        a_rel=1.0f/(0.02f*sy_exp2(frost_clampf(p[5],0.0f,100.0f)*0.0664386f)*FROST_FS),   /* 20 .. 2000 ms */
        gl=frost_clampf(p[6],0.0f,100.0f),
        a_gl=gl<=0.0f?1.0f:1.0f/(0.003f*gl*FROST_FS),                         /* 0 .. 300 ms */
        gain=q>=0.7071068f?1.0f:q*1.4142136f,                                   /* tamed resonance, as STEPS */
        mix=frost_clampf(p[7],0.0f,100.0f)*0.01f,
        level=frost_clampf(p[8],0.0f,100.0f)*0.02f,
        a_hp=0.00326181807f;                                                         /* frost_onepole(25 Hz) */
    float hp=s->hp,ff1=s->ff1,ff2=s->ff2,inc=s->inc,phase=s->phase,env=s->env,low=s->low,band=s->band,f=s->f;
    unsigned tick=s->tick;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i],ax=xi<0.0f?-xi:xi;
        float d,h,v,dt,t,wet,target,inv;unsigned hi;
        /* tracking (effects/common/note_track.h) */
        hp+=a_hp*(xi-hp);d=xi-hp;
        if(FROST_NT_LOW(&s->lo,d)){ff1=-ff1;if(ff1>0.0f)ff2=-ff2;}
        (void)FROST_NT_HIGH(&s->hi,d);
        hi=frost_nt_use_high(&s->lo,&s->hi);
        {const FrostNoteTrack *tr=hi?&s->hi:&s->lo;target=tr->target;inv=tr->inv;}
        /* oscillator */
        inc+=a_gl*(target-inc);
        dt=inc*mult;if(dt>0.45f)dt=0.45f;
        phase+=dt;if(phase>=1.0f)phase-=1.0f;
        {const float r=inv/mult;   /* 1 / dt, from the target (exact once the glide settles) */
         if(wave==0u && oct!=3u && !hi)v=SY_SQR*(oct==2u?s->lo.sq:oct==1u?ff1:ff2);
         else if(wave==1u){v=2.0f*phase-1.0f;v-=sy_blep(phase,dt,r);}
         else if(wave==0u){v=phase<0.5f?1.0f:-1.0f;v+=sy_blep(phase,dt,r);t=phase+0.5f;if(t>=1.0f)t-=1.0f;v-=sy_blep(t,dt,r);v*=SY_SQR;}
         else if(wave==2u){v=phase<0.25f?1.0f:-1.0f;v+=sy_blep(phase,dt,r);t=phase+0.75f;if(t>=1.0f)t-=1.0f;v-=sy_blep(t,dt,r);v=SY_PULSE*(v+0.5f);}
         else if(wave==3u){   /* sine: a parabola per half cycle, then one correction step (about 0.1 %), no libm */
             t=1.0f-2.0f*phase;v=4.0f*t*(1.0f-__builtin_fabsf(t));v=SY_SINE*(v+0.225f*(v*__builtin_fabsf(v)-v));}
         else v=1.0f-4.0f*__builtin_fabsf(phase-0.5f);}   /* triangle: no step, so no PolyBLEP */
        /* envelope, filter */
        env+=(ax>env?a_att:a_rel)*(ax-env);
        if(!(tick&7u)){
            float o=env*SY_TOUCH;if(o>1.0f)o=1.0f;
            {float fc=base*sy_exp2(envoct*o);if(fc>SY_TOP)fc=SY_TOP;f=2.0f*frost_sin01_inl(fc*(0.5f/(2.0f*FROST_FS)));}
        }
        v*=env*SY_ENVGAIN;
        low+=f*band;h=v-low-q*band;band+=f*h;
        low+=f*band;h=v-low-q*band;band+=f*h;
        wet=gain*low;
        y[i]=level*(xi+mix*(wet-xi));
        if(!(++tick&63u)){hp=sy_flush(hp);frost_nt_flush_all(&s->lo);frost_nt_flush_all(&s->hi);env=sy_flush(env);low=sy_flush(low);band=sy_flush(band);}
    }
    s->hp=hp;s->ff1=ff1;s->ff2=ff2;s->inc=inc;s->phase=phase;
    s->env=env;s->low=low;s->band=band;s->f=f;s->tick=tick;
}
FROST_HOT FROST_NOINLINE FROST_OVL(synth) float frost_synth_sample(FrostSynth *s,float x,const float *p)
{float y;frost_synth_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
