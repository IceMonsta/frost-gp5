#include "deess.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

/* tiny filter states to exact zero, so silence stays silence */
static inline __attribute__((always_inline)) float ds_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}

void frost_deess_reset(FrostDeess *s){s->z0=s->z1=s->env=0.0f;}
/* One block: the knob-derived values are computed once (the only division
 * and the only frost_exp2 / frost_onepole calls live here). The per-sample
 * entry is a one-sample block, so both paths use the same arithmetic. Hot
 * state lives in locals and is written back at the end. */
FROST_HOT FROST_NOINLINE FROST_OVL(deess) void frost_deess_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostDeess *s=(FrostDeess *)state;unsigned i;
    const float fc=4000.0f*frost_exp2(1.32193f*frost_clampf(p[0],0.0f,100.0f)*0.01f),   /* FREQ: 4 .. 10 kHz */
        a_det=frost_onepole(fc),a_split=frost_onepole(0.5f*fc),
        thr=frost_exp2((-10.0f-0.4f*frost_clampf(p[1],0.0f,100.0f))*0.16609640f),   /* THRESH: -10 .. -50 dBFS */
        max_cut=0.75f*frost_clampf(p[2],0.0f,100.0f)*0.01f,
        slope=max_cut/thr,   /* a full cut 6 dB over the threshold */
        att=1.0f/(0.0015f*FROST_FS),rel=1.0f/(0.035f*FROST_FS);   /* 1.5 ms attack, 35 ms release at 48 kHz */
    const unsigned wide=p[3]>0.5f;   /* MODE: 0 SPLIT, 1 WIDE */
    float z0=s->z0,z1=s->z1,env=s->env;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i];
        float det,e,gr,hi;
        z0+=a_det*(xi-z0);det=xi-z0;
        e=__builtin_fabsf(det);
        env+=(e-env)*(e>env?att:rel);
        gr=frost_clampf((env-thr)*slope,0.0f,max_cut);
        z1+=a_split*(xi-z1);hi=xi-z1;   /* the split filter runs in both modes, so MODE changes do not click */
        y[i]=gr==0.0f?xi:wide?xi*(1.0f-gr):xi-gr*hi;   /* gr == 0 (DEPTH 0) keeps the input bit for bit */
    }
    s->z0=ds_flush(z0);s->z1=ds_flush(z1);s->env=ds_flush(env);
}
FROST_HOT FROST_NOINLINE FROST_OVL(deess) float frost_deess_sample(FrostDeess *s,float x,const float *p)
{float y;frost_deess_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
