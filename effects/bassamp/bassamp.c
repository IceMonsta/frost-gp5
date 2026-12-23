#include "bassamp.h"
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

static inline __attribute__((always_inline)) float ba_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
#define BA_BIAS 0.15f     /* clipper offset: the negative half is also 4.4 dB softer, so even harmonics */
#define BA_PRE 0.7f       /* the lows below ~80 Hz go into the clipper 10.5 dB down ... */
#ifndef BA_MAKEUP_A
#define BA_MAKEUP_A -0.832f   /* makeup dB = A + B*DRIVE + C*DRIVE^2 */
#define BA_MAKEUP_B -0.3292f
#define BA_MAKEUP_C 0.0020516f
#endif

void frost_bassamp_reset(FrostBassAmp *s)
{
    unsigned i;
    s->hp=s->pre=s->post=s->dcx=s->dcy=s->lp1=s->lp2=0.0f;s->aa=BA_BIAS;   /* the clipper rests at its bias */
    for(i=0;i<6u;++i)s->z[i]=0.0f;
    for(i=0;i<15u;++i)s->c[i]=0.0f;
    s->eq.tag=0u;
}
/* RBJ shelves (S = 1) and peak; g = gain in dB, f = Hz. Runs only when a tone knob moves. */
static FROST_NOINLINE FROST_OVL(bassamp) void ba_band(float *c,unsigned kind,float f,float g)
{
    float A=frost_db_to_gain(0.5f*g),sa=frost_db_to_gain(0.25f*g),ph=f*(1.0f/FROST_FS),
        cs=frost_sin01(ph+0.25f),sn=frost_sin01(ph),b0,b1,b2,a0,a1,a2,r;
    if(kind==1u){float al=sn*(1.0f/(2.0f*0.8f));   /* MID: Q 0.8, wide enough for a bass */
        b0=1.0f+al*A;b1=-2.0f*cs;b2=1.0f-al*A;a0=1.0f+al/A;a1=b1;a2=1.0f-al/A;}
    else{float al=2.0f*sa*sn*0.70710678f,ap=A+1.0f,am=A-1.0f;
        if(kind==0u){b0=A*(ap-am*cs+al);b1=2.0f*A*(am-ap*cs);b2=A*(ap-am*cs-al);a0=ap+am*cs+al;a1=-2.0f*(am+ap*cs);a2=ap+am*cs-al;}
        else{b0=A*(ap+am*cs+al);b1=-2.0f*A*(am+ap*cs);b2=A*(ap+am*cs-al);a0=ap-am*cs+al;a1=2.0f*(am-ap*cs);a2=ap-am*cs-al;}}
    r=1.0f/a0;c[0]=b0*r;c[1]=b1*r;c[2]=b2*r;c[3]=a1*r;c[4]=a2*r;
}
/* One block: the knob-derived values are computed once. The per-sample entry
 * is a one-sample block, so both paths use the same arithmetic. */
FROST_HOT FROST_NOINLINE FROST_OVL(bassamp) void frost_bassamp_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostBassAmp *s=(FrostBassAmp *)state;unsigned i;
    float c0,zz=BA_BIAS;
    const float drive=1.5f*frost_exp2(p[0]*0.06f),            /* 1.5 .. 96 */
#ifdef BA_RAW
        makeup=1.0f,
#else
        /* Loudness makeup, fitted on a synthetic finger and slap bass line and 41 / 82 Hz sines (2026-12-14; build with
         * -DBA_RAW to refit): the wet path stays within about 3 dB of the dry one over DRIVE. */
        makeup=frost_exp2(0.16609640f*(BA_MAKEUP_A+BA_MAKEUP_B*p[0]+BA_MAKEUP_C*p[0]*p[0])),
#endif
        blend=p[1]*0.01f,level=frost_level(p[5]),
        a_hp=frost_onepole(30.0f),a_pre=frost_onepole(80.0f),a_lp=frost_onepole(6500.0f),
        k_post=1.0f/(1.0f-BA_PRE*a_pre),k_prev=BA_PRE*(1.0f-a_pre);   /* the exact inverse of the pre-emphasis */
    const unsigned on0=p[2]!=50.0f,on1=p[3]!=50.0f,on2=p[4]!=50.0f;
    float hp=s->hp,pre=s->pre,aa=s->aa,post=s->post,dcx=s->dcx,dcy=s->dcy,lp1=s->lp1,lp2=s->lp2;
    (void)p_start;
    if(frost_knobs_changed(&s->eq,p+2,3u)){
        ba_band(s->c,0u,80.0f,0.3f*(p[2]-50.0f));ba_band(s->c+5,1u,500.0f,0.3f*(p[3]-50.0f));ba_band(s->c+10,2u,3200.0f,0.3f*(p[4]-50.0f));
    }
    c0=frost_soft_clip_aa(&zz,BA_BIAS);                          /* the clipper's rest value: silence stays silence */
    for(i=0;i<n;++i){
        float xi=x[i],d,u,v,w;
        hp+=a_hp*(xi-hp);d=xi-hp;                                  /* dry: subsonic high-pass */
        pre+=a_pre*(d-pre);u=drive*(d-BA_PRE*pre)+BA_BIAS;
        if(u<0.0f)u*=0.6f;
        v=frost_soft_clip_aa(&aa,u)-c0;
        v=k_post*(v+k_prev*post);post+=a_pre*(v-post);             /* the lows back: y = v + 0.7 LP(y) */
        w=v-dcx+0.999081213f*dcy;dcx=v;dcy=w;
        lp1+=a_lp*(w-lp1);lp2+=a_lp*(lp1-lp2);
        w=d+blend*(makeup*lp2-d);
        if(on0)w=frost_biquad(s->z,w,s->c);
        if(on1)w=frost_biquad(s->z+2,w,s->c+5);
        if(on2)w=frost_biquad(s->z+4,w,s->c+10);
        y[i]=w*level;
    }
    for(i=0;i<6u;++i)s->z[i]=ba_flush(s->z[i]);
    if(!on0)s->z[0]=s->z[1]=0.0f;                               /* a band back at 50 starts clean when it returns */
    if(!on1)s->z[2]=s->z[3]=0.0f;
    if(!on2)s->z[4]=s->z[5]=0.0f;
    s->hp=ba_flush(hp);s->pre=ba_flush(pre);s->aa=aa;s->post=ba_flush(post);s->dcx=dcx;s->dcy=ba_flush(dcy);s->lp1=ba_flush(lp1);s->lp2=ba_flush(lp2);
}
FROST_HOT FROST_NOINLINE FROST_OVL(bassamp) float frost_bassamp_sample(FrostBassAmp *s,float x,const float *p)
{float y;frost_bassamp_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
