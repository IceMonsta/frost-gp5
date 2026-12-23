#include "dynamics.h"
#include "../common/frost_dsp.h"
#include "../common/frost_bass.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
static float time_coef(float ms){return 1.0f/(1.0f+ms*0.001f*FROST_FS);}

/* Dyna Comp-style: OTA gain cell inside a FEEDBACK loop. The detector reads
 * the cell's own output (rectified, fast attack ~2 ms, slow ~0.5 s release),
 * giving the characteristic squash/pump. SENS raises the drive into the cell
 * (more compression); OUTPUT 50 = unity make-up, 100 = +12 dB. INSTR BASS:
 * the detector hears the cell's output above 100 Hz only, attacks in 15 ms
 * instead of 2, and the gain follows a 20 ms average of it, so low notes
 * neither pump nor buzz. */
void frost_dynacomp_reset(FrostDynaComp *s){s->env=s->lp=s->sc=s->sm=0.0f;}
FROST_HOT FROST_NOINLINE FROST_OVL(dynacomp) float frost_dynacomp_sample(FrostDynaComp *s,float x,const float *p)
{
    float sens=p[1]*0.01f,k=6.0f*s->env,y,r;
    if(frost_bass_on(p[2])){
        k=6.0f*s->sm;y=x*(1.0f+15.0f*sens*sens)/(1.0f+k*k);
        r=frost_absf(frost_bass_split(&s->sc,y,frost_onepole(100.0f)));
        s->env+=(r-s->env)*(r>s->env?time_coef(15.0f):time_coef(500.0f));
        s->sm+=(s->env-s->sm)*time_coef(20.0f);
    }else{
    y=x*(1.0f+15.0f*sens*sens)/(1.0f+k*k);
    r=frost_absf(y);s->env+=(r-s->env)*(r>s->env?time_coef(2.0f):time_coef(500.0f));
    }
    y=frost_lp(&s->lp,y,frost_onepole(8000.0f));
    return frost_rail(0.8f*y*frost_level(p[0]),8.0f);
}
/* Compressor Plus-style: feed-forward smooth-knee compressor (SUSTAIN sets
 * threshold and ratio together), parallel BLEND with the dry signal, TONE high
 * shelf at ~2 kHz (+/-9 dB, higher = brighter) and LEVEL make-up. PICKUP
 * selects detector timing: SINGLE 3/250 ms, HUMBKR 8/400 ms with a pad, BASS
 * 20/600 ms without one (a slower attack lets the pluck through and a release
 * longer than a low E's period keeps the gain from following the waveform,
 * which on bass is heard as pumping and a buzzy low end); BASS also keeps the
 * lows under 100 Hz out of the detector, so a low B does not duck the rest. */
void frost_compplus_reset(FrostCompPlus *s){s->env=s->tone=s->shelf=s->sc=0.0f;s->gain=1.0f;s->n=0;}
FROST_HOT FROST_NOINLINE FROST_OVL(compplus) float frost_compplus_sample(FrostCompPlus *s,float x,const float *p)
{
    float blend=p[2]*0.01f,c,hi;
    unsigned mode=p[4]>1.5f?2u:p[4]>0.5f?1u:0u;float in=mode==1u?0.7f*x:x,r=mode==2u?frost_absf(frost_bass_split(&s->sc,in,frost_onepole(100.0f))):frost_absf(in);
    s->env+=(r-s->env)*(r>s->env?(mode==2u?time_coef(20.0f):mode==1u?time_coef(8.0f):time_coef(3.0f))
                                 :(mode==2u?time_coef(600.0f):mode==1u?time_coef(400.0f):time_coef(250.0f)));
    /* Gain computer and shelf factor at a 4-sample control rate. */
    if(!(s->n++&3u)){
        float sus=p[0]*0.01f,thr=-12.0f-30.0f*sus,ratio=2.0f+8.0f*sus,over=frost_gain_to_db(s->env)-thr,gdb;
        if(over<=-3.0f)gdb=0.0f;
        else if(over<3.0f){float q=over+3.0f;gdb=(1.0f/ratio-1.0f)*q*q*(1.0f/12.0f);}
        else gdb=(1.0f/ratio-1.0f)*over;
        gdb+=-thr*(1.0f-1.0f/ratio)*0.35f;
        s->gain=frost_db_to_gain(gdb);s->shelf=frost_db_to_gain(18.0f*(p[3]*0.01f-0.5f))-1.0f;
    }
    c=in*s->gain;
    hi=c-frost_lp(&s->tone,c,frost_onepole(2000.0f));
    c+=s->shelf*hi;
    return frost_rail(((1.0f-blend)*x+blend*c)*frost_level(p[1]),8.0f);
}
/* Nine octave bands, 62.5 Hz..16 kHz, plus +/-15 dB output level.
 * Regalia-Mitra sections: H = (1+K)/2 + (1-K)/2 * A(z), using fixed
 * one-octave lattice allpasses. Each isolated band gives exactly its dB
 * setting at its centre. The nine-band state fits the existing slot union:
 * band gains are cached; output gain is computed once per block. */
const float frost_ge9_centres[FROST_GE9_BANDS]={62.5f,125.0f,250.0f,500.0f,1000.0f,2000.0f,4000.0f,8000.0f,16000.0f};
static const float ge9_k[FROST_GE9_BANDS][2]={
    {-0.999966534f,0.994231665f},
    {-0.999866138f,0.988496412f},
    {-0.999464587f,0.977123644f},
    {-0.997858923f,0.954758777f},
    {-0.991444861f,0.911473725f},
    {-0.965925826f,0.830118681f},
    {-0.866025404f,0.684545062f},
    {-0.5f,0.440777309f},
    {0.5f,0.0449479067f}};
void frost_ge9_reset(FrostGE9 *s)
{unsigned i;for(i=0;i<FROST_GE9_BANDS;++i)s->s[i][0]=s->s[i][1]=0.0f;for(i=0;i<FROST_GE9_BANDS;++i){s->db[i]=0.0f;s->k[i]=1.0f;}}
/* 9-slot work: one call per block. The knob check runs once, then each band runs over
 * the whole block with its state and coefficients in registers (the bands are a plain
 * cascade, so the order of operations per sample is unchanged: bit-identical). The
 * per-sample entry is a one-sample block (one copy of the model in the overlay). */
FROST_HOT FROST_NOINLINE FROST_OVL(ge9) void frost_ge9_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostGE9 *s=(FrostGE9 *)state;unsigned i,f;(void)p_start;
    for(i=0;i<FROST_GE9_BANDS;++i){union {float f;uint32_t u;} a,b;a.f=p[i];b.f=s->db[i];
        if(a.u!=b.u){s->db[i]=p[i];s->k[i]=frost_db_to_gain(p[i]);}}
    for(f=0;f<n;++f)y[f]=x[f];
    for(i=0;i<FROST_GE9_BANDS;++i){
        const float k1=ge9_k[i][0],k2=ge9_k[i][1],K=s->k[i],g0=0.5f*(1.0f+K),g1=0.5f*(1.0f-K);float s0=s->s[i][0],s1=s->s[i][1];
        for(f=0;f<n;++f){
            float xv=y[f],v,u,a;
            v=xv-k2*s1;u=v-k1*s0;
            a=k2*v+s1;
            s1=k1*u+s0;s0=u;
            y[f]=g0*xv+g1*a;
        }
        s->s[i][0]=s0;s->s[i][1]=s1;
    }
    {const float kl=frost_db_to_gain(p[FROST_GE9_BANDS]);for(f=0;f<n;++f)y[f]=frost_rail(y[f]*kl,12.0f);}
}
FROST_HOT FROST_NOINLINE FROST_OVL(ge9) float frost_ge9_sample(FrostGE9 *s,float x,const float *p)
{float y;frost_ge9_block(s,&x,&y,1u,p,0);return y;}
/* NS-2-style suppressor with an internal sidechain: the detector reads a
 * 100 Hz high-passed copy of the block input (rumble does not hold it open),
 * fast peak attack / 15 ms detector release, open/close hysteresis (close at
 * 0.6 x threshold), a steep 1:5 downward expansion below the closing point
 * instead of a hard chop, 0.5 ms gain attack and DECAY 5 ms..2 s release.
 * THRESH 0..100 spans -80..-20 dBFS. MODE MUTE: enabling the block silences
 * the output (tuning mute); bypassing it returns the dry signal. */
void frost_ns2_reset(FrostNS2 *s){s->hp=s->env=0.0f;s->gain=1.0f;s->open=1;}
FROST_HOT FROST_NOINLINE FROST_OVL(ns2) float frost_ns2_sample(FrostNS2 *s,float x,const float *p)
{
    float sc=frost_absf(frost_hp(&s->hp,x,frost_onepole(100.0f))),thr,target,close;
    if(p[2]>0.5f)return 0.0f;
    /* 9-slot work: threshold and release follow THRESH/DECAY only (cached). */
    if(frost_knobs_changed(&s->kc,p,2u)){s->thr=frost_db_to_gain(-80.0f+0.6f*p[0]);s->close=0.6f*s->thr;s->rel=time_coef(5.0f*frost_exp2(p[1]*0.0864f));}
    s->env+=(sc-s->env)*(sc>s->env?0.5f:time_coef(15.0f));
    thr=s->thr;close=s->close;
    if(s->open){if(s->env<close)s->open=0;}else if(s->env>thr)s->open=1;
    if(s->open)target=1.0f;else{float r=s->env/close;r*=r;target=r*r;if(target>1.0f)target=1.0f;}
    s->gain+=(target-s->gain)*(target>s->gain?time_coef(0.5f):s->rel);
    return x*s->gain;
}
#include "../../engine/overlay_far_off.h"
