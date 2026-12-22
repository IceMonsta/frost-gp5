/* Experimental 48 kHz native NAM build: the native NAM block on the old block's place. All work is in firmware/dsp/nam_link.h. */
#include "fcm_effect.h"
#include "../../firmware/protocol/fcm_wire.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
void (*frost_nam_fn)(const float *x,float *y);
#ifdef FROST_OVERLAYS
FrostFcmBlockFn frost_fcm_block_kernel=0;
#else
FrostFcmBlockFn frost_fcm_block_kernel=frost_fcm_block;
#endif
void frost_fcm_reset(FrostFcm *s){(void)s;}
/* p[1] input drive, p[2] level; ramped across the block like every other block. The NAM needs whole blocks. */
FROST_HOT FROST_OVL(fcm) void frost_fcm_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    float t[64],g=frost_db_to_gain(p[1]),l=frost_level(p[2]),g0=g,l0=l,dg,dl;unsigned i;(void)state;
    if(n!=64u || !frost_nam_fn){for(i=0;i<n;++i)y[i]=0.0f;return;}
    if(p_start){g0=frost_db_to_gain(p_start[1]);l0=frost_level(p_start[2]);}
    dg=(g-g0)*(1.0f/64.0f);dl=(l-l0)*(1.0f/64.0f);
    for(i=0;i<64u;++i){g0+=dg;t[i]=x[i]*g0;}
    frost_nam_fn(t,y);
    for(i=0;i<64u;++i){l0+=dl;y[i]*=l0;}
}
FROST_HOT FROST_NOINLINE FROST_OVL(fcm) float frost_fcm_sample(FrostFcm *s,float x,const float *p)
{(void)s;(void)x;(void)p;return 0.0f;}
#include "../../engine/overlay_far_off.h"
