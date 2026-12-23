/* ========================================
 *  NASTY: adapted from Airwindows PitchNasty
 *  Copyright (c) airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "nasty.h"
#include <stdint.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define NA_RING 2048u

void frost_nasty_reset(FrostNasty *s)
{
    unsigned i;
    s->in=1u;s->out=1.0f;s->sw=0.0f;s->fb=0.0f;s->transition=0;s->count=0u;
    if(s->buf)for(i=0;i<NA_RING;++i)s->buf[i]=0;
}

/* 1 / x for x in [1, 4]: first guess from the float's bits, two Newton steps (2e-4). */
static inline __attribute__((always_inline)) float na_rcp(float x)
{union{float f;uint32_t u;}v;float r;v.f=x;v.u=0x7EF311C7u-v.u;r=v.f;r=r*(2.0f-x*r);return r*(2.0f-x*r);}
/* 2026-12-19, FEEDBACK clipped (Discord): with feedback the loop kept up to ~1.3 x 4 of level (peaks 1.26 at LEVEL
 * 50 from a 0.3 input, 1.7 from 0.8). Above 0.5 the fed-back value goes through a soft knee, 0.5 + 0.5 s(2 (|v| - 0.5)),
 * s(u) = u (27 + u^2) / (27 + 9 u^2) (frost_soft_clip), so it never passes 1.0. FEEDBACK 0 is unchanged bit for bit. */
static inline __attribute__((always_inline)) float na_knee(float v)
{
    float a=v<0.0f?-v:v,u,s;
    if(a<=0.5f)return v;
    u=2.0f*(a-0.5f);if(u>3.0f)u=3.0f;
    s=u*(1.0f+u*u*(1.0f/27.0f))*na_rcp(1.0f+u*u*(1.0f/3.0f));
    a=0.5f+0.5f*s;return v<0.0f?-a:a;
}
/* Store +/-4.0 as 16 bits, cut toward zero (a fed-back tail reaches exact zero). */
static inline __attribute__((always_inline)) int16_t na_store(float x)
{return (int16_t)(frost_rail(x,3.9998f)*8192.0f);}

FROST_HOT FROST_NOINLINE FROST_OVL(nasty) void frost_nasty_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostNasty *s=(FrostNasty *)state;unsigned i,cnt=s->count;
    int16_t *buf=s->buf;
    const int note=(int)(frost_clampf(p[0],-12.0f,12.0f)+(p[0]<0.0f?-0.5f:0.5f));
    const float bend=frost_clampf(p[1],-100.0f,100.0f)*0.12f,
        speed=frost_exp2(((float)note+bend)*(1.0f/12.0f)),
        grind=frost_clampf(p[2]*0.01f,0.0f,1.0f),
        fbk=frost_clampf(p[3]*0.01f,0.0f,1.0f)*0.98f,
        wet=frost_clampf(p[4]*0.01f,0.0f,1.0f),
        level=frost_level(p[5]),gw=level*wet,gd=level*(1.0f-wet);
    /* the original's width: samples per middle-C cycle over 2^(whole semitones / 12) */
    const unsigned width=(unsigned)(183.486239f*frost_exp2(-(float)((int)(grind*72.0f)-36)*(1.0f/12.0f)));
    const float fwidth=(float)width;
    unsigned in=s->in;float out=s->out,sw=s->sw,fb=s->fb;int tr=s->transition;
    (void)p_start;
    if(!buf){for(i=0;i<n;++i)y[i]=x[i];return;}
    if(in>=width)in=0u;
    if(out>=fwidth)out=0.0f;
    for(i=0;i<n;++i){
        const float xi=x[i];float v,f,a,b,head,d;unsigned c,c1;
        v=xi+fb*fbk;
        if(fb>1.0f)v*=na_rcp(fb);else if(fb< -1.0f)v*=na_rcp(-fb);
        if(fbk>0.0f)v=na_knee(v);
        buf[in]=na_store(v);
        ++in;out+=speed;
        if(tr && out>(float)in){sw=1.0f;tr=0;}
        if(in>=width)in-=width;
        if(out>=fwidth){out-=fwidth;tr=1;}
        c=(unsigned)out;f=out-(float)c;
        if(c>=width)c-=width;
        c1=c+1u;if(c1>=width)c1-=width;
        a=frost_unpcm16(buf[c]);b=frost_unpcm16(buf[c1]);
        v=a+(b-a)*f;
        head=frost_unpcm16(buf[in]);
        d=v-head;d=d<0.0f?-d:d;
        if(sw>d*2.0f)sw=sw*0.5f+d;
        v=head*sw+v*(1.0f-sw);
        fb=v;
        y[i]=gw*v+gd*xi;
        if(!(++cnt&63u)){sw=sw<1e-15f?0.0f:sw;fb=(fb<1e-15f && fb>-1e-15f)?0.0f:fb;}
    }
    s->in=in;s->out=out;s->sw=sw;s->fb=fb;s->transition=tr;s->count=cnt;
}
FROST_NOINLINE FROST_OVL(nasty) float frost_nasty_sample(FrostNasty *s,float x,const float *p)
{float y;frost_nasty_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
