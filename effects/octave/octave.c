#include "octave.h"
#include <stddef.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
#define FROST_PS_PREFIX pog
#define FROST_PS_FN FROST_HOT FROST_NOINLINE FROST_OVL(pog) static
#define FROST_PS_SMALL FROST_COLD
#define FROST_PS_LINEAR 1
#ifndef FROST_OCT_COARSE_W
#define FROST_OCT_COARSE_W 32u   /* 256 samples: as good as 40 here (harness), cheaper */
#endif
#define FROST_PS_COARSE_W FROST_OCT_COARSE_W
#include "../common/pitch_shift_impl.h"
#undef FROST_PS_PREFIX
#undef FROST_PS_FN
#undef FROST_PS_LINEAR
typedef char frost_octave_history_fits[(sizeof(FrostPsHistory)==sizeof(FrostModulation))?1:-1];
typedef char frost_octave_state_fits[(sizeof(FrostOctave)<=120u)?1:-1];
#ifndef FROST_OCT_GOOD
#define FROST_OCT_GOOD 0.97f
#endif
#ifndef FROST_OCT_UP_FADE
#define FROST_OCT_UP_FADE 256u
#endif
#define FROST_OCT_UP_START (FROST_OCT_UP_MIN+(float)FROST_OCT_UP_FADE+536.0f)   /* first grain: 12 ms */
#ifndef FROST_OCT_UP_EVERY
#define FROST_OCT_UP_EVERY 2u
#endif
#ifndef FROST_OCT_SUB_EVERY
#define FROST_OCT_SUB_EVERY 4u
#endif
#ifndef FROST_OCT_SUB_FADE
#define FROST_OCT_SUB_FADE 1024u
#endif
void frost_octave_reset(FrostOctave *s)
{
    /* Zero history, filters and idle splicers; then each head's start delay. */
    if(s->ring)frost_ps_zero(s->ring,sizeof(FrostPsHistory));
    frost_ps_zero(&s->in,sizeof *s-offsetof(FrostOctave,in));
    s->up.d=s->up.d_old=FROST_OCT_UP_START;s->down.d=s->down.d_old=FROST_OCT_SUB_MIN;
}
/* sub: 0.5x, the head falls behind and jumps forward a whole number of
 * periods; up: 2x, the head approaches the input and jumps back. Built per
 * block with field stores: the constants stay in this module's code (DSP
 * code flash has no room for const tables). */
static inline __attribute__((always_inline)) void oct_config(FrostPsConfig *c,float ratio,float dmin,float dmax,unsigned jmax,unsigned every,unsigned phase,unsigned fade_min,unsigned fade_max)
{c->ratio=ratio;c->dmin=dmin;c->dmax=dmax;c->jmin=64u;c->jmax=jmax;c->good=FROST_OCT_GOOD;c->every=every;c->phase=phase;c->refresh=0u;c->fade_min=fade_min;c->fade_max=fade_max;}
FROST_HOT FROST_NOINLINE FROST_COLD FROST_OVL(pog) void frost_octave_block(void *state,const float *x,float *y,unsigned count,const float *p,const float *p_start)
{
    FrostOctave *s=(FrostOctave *)state;FrostPsHistory *h=(FrostPsHistory *)(void *)s->ring;FrostPsConfig down,up;unsigned i;
    const float dry=p[0]*0.01f,sub_level=p[1]*0.01f,up_level=p[2]*0.01f;const unsigned sub_on=p[1]!=0.0f,up_on=p[2]!=0.0f;
    (void)p_start;
    oct_config(&down,0.5f,FROST_OCT_SUB_MIN,1600.0f,1400u,FROST_OCT_SUB_EVERY,1u,128u,FROST_OCT_SUB_FADE);
    oct_config(&up,2.0f,FROST_OCT_UP_MIN,1650.0f,1336u,FROST_OCT_UP_EVERY,0u,64u,FROST_OCT_UP_FADE);
    for(i=0;i<count;++i){
        float u=0.0f,d=0.0f;const float in=x[i];
        if(pog_ps_input(&s->in,h,in,1u,FROST_OCT_HOLD)){if(s->down.d>FROST_OCT_SUB_MIN+32.0f)frost_ps_jump(&s->down,FROST_OCT_SUB_MIN,48u);s->up.best=0;}   /* new note: the up voice rescans from the minimum jump */
        /* A voice at level 0 is off (no work) and restarts at its minimum delay. */
        if(sub_on || s->down.fade)d=pog_ps_splice(&s->down,h,&down,!h->hold);
        else frost_ps_splicer_reset(&s->down,FROST_OCT_SUB_MIN);
        if(up_on || s->up.fade)u=pog_ps_splice(&s->up,h,&up,1u);
        else frost_ps_splicer_reset(&s->up,FROST_OCT_UP_START);
        d=frost_lp(&s->sub_lp,d,frost_onepole(2500.0f));
        u=frost_hp(&s->up_hp,u,frost_onepole(150.0f));
        y[i]=frost_rail(dry*in+sub_level*d+up_level*u,8.0f);
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(pog) float frost_octave_sample(FrostOctave *s,float x,const float *p)
{float y;frost_octave_block(s,&x,&y,1u,p,0);return y;}
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
/* Inlining the pitch input stage shrinks this module by 52 bytes. Preserve
 * the following XFLASH addresses without copying the padding into LARGE. */
__attribute__((section(".ovl_gap.pog"),used,noinline,naked))
void frost_octave_layout_gap(void){__asm__ volatile(".space 52");}
#endif
#include "../../engine/overlay_far_off.h"
