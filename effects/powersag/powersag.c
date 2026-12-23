/* ========================================
 *  POWERSAG: adapted from Airwindows PowerSag2
 *  Copyright (c) airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "powersag.h"
#include <stdint.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_powersag_reset(FrostPowersag *s){s->avg=0.0f;s->count=0u;}

/* 1 / x for x in [1/128, 1]: the float's bits give a first guess within 12 %, two Newton
 * steps bring it within 2e-4. No division. */
static inline __attribute__((always_inline)) float ps_rcp(float x)
{union{float f;uint32_t u;}v;float r;v.f=x;v.u=0x7EF311C7u-v.u;r=v.f;r=r*(2.0f-x*r);return r*(2.0f-x*r);}

FROST_HOT FROST_NOINLINE FROST_OVL(powersag) void frost_powersag_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostPowersag *s=(FrostPowersag *)state;unsigned i,cnt=s->count;
    const float A=frost_clampf(p[0]*0.01f,0.0f,1.0f),A2=A*A,
        win=(float)((int)(A2*A2*16383.0f)+1),          /* the original's offset: 1..16384 samples */
        coef=2.0f/(1.08843537f*win+1.0f),
        floor_=frost_exp2(-0.5f*frost_log2(win)),     /* 1 / sqrt(window): where the sag starts */
        wet=frost_clampf(p[1]*0.01f,-1.0f,1.0f),
        level=frost_level(p[2]),
        gdry=level*(wet<0.0f?1.0f+wet:1.0f);          /* out = dry - (dry - sagged) wet */
    float avg=s->avg;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i],a=xi<0.0f?-xi:xi;float g;
        avg+=coef*(a-avg);avg=avg>1.0f?1.0f:avg;
        g=avg>floor_?floor_*ps_rcp(avg):1.0f;          /* sqrt(window) / sum, held to 1 */
        g=g>1.0f?1.0f:g;
        y[i]=gdry*xi-level*wet*(xi-g*xi);
        if(!(++cnt&63u))avg=avg<1e-15f?0.0f:avg;
    }
    s->avg=avg;s->count=cnt;
}
FROST_NOINLINE FROST_OVL(powersag) float frost_powersag_sample(FrostPowersag *s,float x,const float *p)
{float y;frost_powersag_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
