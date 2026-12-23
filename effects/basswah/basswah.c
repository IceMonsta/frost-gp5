#include "basswah.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

static inline __attribute__((always_inline)) float bw_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
#define BW_FMAX 0.4134375f     /* frequency coefficient ceiling (about 3.2 kHz at 48 kHz) */

void frost_basswah_reset(FrostBassWah *s){s->env=s->lp=s->bp=0.0f;}
/* One block: the knob-derived values are computed once. The per-sample entry
 * is a one-sample block, so both paths use the same arithmetic. */
FROST_HOT FROST_NOINLINE FROST_OVL(basswah) void frost_basswah_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostBassWah *s=(FrostBassWah *)state;unsigned i;
    const float sens=p[0]*0.01f,
        kenv=3.675f*sens*sens,                                   /* envelope to coefficient */
        f0=2.0f*FROST_PI*frost_clampf(p[1],80.0f,600.0f)*(1.0f/FROST_FS),
        q=1.0f/(0.7f*frost_exp2(frost_clampf(p[2],0.0f,100.0f)*0.03f)),   /* damping 1/Q: Q 0.7 .. 5.6 */
        gin=0.6f+0.4f*q,                                       /* less input as Q rises */
        a_att=1.0f/(0.004f*FROST_FS),a_rel=1.0f/(0.001f*frost_clampf(p[3],40.0f,600.0f)*FROST_FS),
        blend=p[4]*0.01f;
    float env=s->env,lp=s->lp,bp=s->bp;
    (void)p_start;
    for(i=0;i<n;++i){
        float xi=x[i],ax=__builtin_fabsf(xi),f,hp;
        env+=(ax>env?a_att:a_rel)*(ax-env);
        f=f0+kenv*env;if(f>BW_FMAX)f=BW_FMAX;
        lp+=f*bp;hp=gin*xi-lp-q*bp;bp+=f*hp;
        y[i]=xi+blend*(lp-xi);
    }
    s->env=bw_flush(env);s->lp=bw_flush(lp);s->bp=bw_flush(bp);
}
FROST_HOT FROST_NOINLINE FROST_OVL(basswah) float frost_basswah_sample(FrostBassWah *s,float x,const float *p)
{float y;frost_basswah_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
