#include "havoc.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

static inline __attribute__((always_inline)) float hv_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
#define HV_MASK 4095u

void frost_havoc_reset(FrostHavoc *s)
{
    int16_t *buf=s->buf; unsigned i;
    s->wr=0u; s->hp_z=0.0f; s->lp_z=0.0f; s->aa=0.0f; s->env=0.0f; s->armed=0;
    if(buf)for(i=0;i<4096u;++i)buf[i]=0;
}

FROST_HOT FROST_NOINLINE FROST_OVL(havoc) void frost_havoc_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostHavoc *s=(FrostHavoc *)state; unsigned i;
    int hold;
    float time_ms=frost_clampf(p[0],20.0f,90.0f);
    float chaos=frost_clampf(p[1],0.0f,100.0f), tone=frost_clampf(p[2],0.0f,100.0f), tail=frost_clampf(p[3],0.0f,100.0f);
    unsigned delay_samp=(unsigned)(time_ms*FROST_KHZ+0.5f);
    float fb_hold=1.03f+0.15f*(chaos*0.01f), fb_tail=0.25f+0.67f*(tail*0.01f);
    float tone_hz=900.0f*frost_exp2(tone*0.01f*2.8524428f);
    float a_lp=frost_onepole(tone_hz), a_hp=frost_onepole(140.0f);
    float a_att=1.0f/(0.005f*FROST_FS), a_rel=1.0f/(0.040f*FROST_FS);
    int16_t *buf=s->buf;
    unsigned wr=s->wr;
    float hp_z=s->hp_z, lp_z=s->lp_z, aa=s->aa, env=s->env;
    float fb_range=fb_hold-fb_tail;
    (void)p_start;
    if(p[4]<=0.5f)s->armed=1;
    hold=p[4]>0.5f && s->armed;
    if(!buf){for(i=0;i<n;++i)y[i]=x[i]; return;}
    if(delay_samp>4095u)delay_samp=4095u; if(delay_samp==0u)delay_samp=1u;
    for(i=0;i<n;++i){
        float xi=x[i], tap, hp_out, fb, raw, loopv;
        unsigned rd;
        env+=(hold?a_att:a_rel)*((hold?1.0f:0.0f)-env);
        rd=(wr-delay_samp)&HV_MASK;
        tap=frost_unpcm16(buf[rd]);
        hp_z+=a_hp*(tap-hp_z); hp_out=tap-hp_z;
        lp_z+=a_lp*(hp_out-lp_z);
        fb=fb_tail+fb_range*env;
        raw=lp_z*fb+env*xi;
        loopv=frost_clampf(FROST_FAR(frost_soft_clip_aa_call)(&aa,raw*(1.0f/0.85f))*0.85f,-1.0f,1.0f);
        buf[wr]=frost_pcm16(loopv);
        if(!(wr&63u)){hp_z=hv_flush(hp_z); lp_z=hv_flush(lp_z); aa=hv_flush(aa); env=hv_flush(env);}   /* by the ring index, never by the block */
        y[i]=xi+0.75f*loopv;
        wr=(wr+1u)&HV_MASK;
    }
    s->wr=wr; s->hp_z=hp_z; s->lp_z=lp_z; s->aa=aa; s->env=env;
}
FROST_HOT FROST_NOINLINE FROST_OVL(havoc) float frost_havoc_sample(FrostHavoc *s,float x,const float *p)
{float y;frost_havoc_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
