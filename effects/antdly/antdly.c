#include "antdly.h"
#include "../shimmer/shimmer.h"
#include "../freeze/freeze.h"
#include "../reverse/reverse.h"
#include "../lofi/lofi.h"
#include "../duckverb/duckverb.h"
#include "../pitchdly/pitchdly.h"
#include "../verbity2/verbity2.h"
#include "../clearcoat/clearcoat.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
/* engine/metadata.h lists the partners by hand (the controller has no kernel headers): each must
 * leave the tail unused. SHIMMER: its two 8,192-word rings, then the 2,048-word diffuser ring. */
typedef char AdAfterShimmer[(FROST_SHIMMER_WORDS+2048u==FROST_ANTDLY_OFF)?1:-1];
typedef char AdAfterFreeze[(FROST_FREEZE_WORDS<=FROST_ANTDLY_OFF)?1:-1];
typedef char AdAfterReverse[(FROST_REVERSE_WORDS<=FROST_ANTDLY_OFF)?1:-1];
typedef char AdAfterLofi[(FROST_LOFI_WORDS<=FROST_ANTDLY_OFF)?1:-1];
typedef char AdAfterDuckverb[(FROST_DUCKVERB_WORDS<=FROST_ANTDLY_OFF)?1:-1];
typedef char AdAfterPitchdly[(FROST_PITCHDLY_WORDS<=FROST_ANTDLY_OFF)?1:-1];
/* 2026-12-20: the tail delays' room (engine/metadata.h frost_ring_tail_start) starts where each owner's words end. */
typedef char RtShimmer[(FROST_SHIMMER_WORDS+2048u==18432u && FROST_FREEZE_WORDS==17634u && FROST_REVERSE_WORDS==16384u &&
                        FROST_PITCHDLY_WORDS==16384u && FROST_LOFI_WORDS==8192u && FROST_DUCKVERB_WORDS==4096u &&
                        FROST_VERBITY2_WORDS==20520u && FROST_CLEARCOAT_WORDS+1u==FROST_RING_CC_HQ)?1:-1];
void frost_antdly_reset(FrostAntDelay *s)
{s->distance=0.0f;s->lp[0]=s->lp[1]=0.0f;s->pos=s->valid=0;frost_dr_reset(&s->rate);}
/* TIME in half-rate samples, clamped to the ring (40..150 ms). */
static inline __attribute__((always_inline)) float ad_desired(const float *p)
{float d=p[0]*FROST_HALF_KHZ;if(d<960.0f)d=960.0f;if(d>FROST_ANTDLY_MAX_MS*FROST_HALF_KHZ)d=FROST_ANTDLY_MAX_MS*FROST_HALF_KHZ;return d;}
/* DD-3's glide (~0.2 s, at least 0.25 sample per step); the first call snaps. */
static inline __attribute__((always_inline)) float ad_glide(float distance,float desired)
{
    float d=desired-distance,step=d*0.00179457607f;
    if(distance==0.0f)return desired;
    if(step<0.25f && step>-0.25f)step=d>0.25f?0.25f:d< -0.25f?-0.25f:d;
    return distance+step;
}
/* Ring store: ssat at +/- 4.0, scale 8192, truncated toward zero, so a feedback loop with gain < 1
 * always decays to exact zero (rounding would hold a one-LSB limit cycle at REPEAT > 50 %). */
static inline __attribute__((always_inline)) int16_t ad_pcm16(float v)
{int32_t q=(int32_t)(frost_rail(v,3.9998f)*8192.0f);return (int16_t)q;}
/* One half-rate step: read the echo at distance (linear interpolation), filter, write u + fb*echo. */
static inline __attribute__((always_inline)) float ad_step(FrostAntDelay *s,int16_t *b,float u,float desired,float fb,float a)
{
    unsigned d,i,j,pos=s->pos;float f,e0,e1,echo;
    s->distance=ad_glide(s->distance,desired);
    d=(unsigned)s->distance;f=s->distance-(float)d;
    /* a word at distance d (>= 882) is valid once d words were written; unwritten ones read 0 */
    if(d>s->valid){echo=0.0f;}
    else{
        i=pos>=d?pos-d:pos+FROST_ANTDLY_WORDS-d;j=i?i-1u:FROST_ANTDLY_WORDS-1u;
        e0=frost_unpcm16(b[i]);e1=d<s->valid?frost_unpcm16(b[j]):0.0f;echo=e0+f*(e1-e0);
    }
    echo=frost_lp(&s->lp[1],frost_lp(&s->lp[0],echo,a),a);
    b[pos]=ad_pcm16(u+fb*echo);
    /* silence stays silence: the loop filters flushed to exact zero every 64 steps (keyed on the
     * ring position, so the sample and block entries agree bit for bit) */
    if(!(pos&63u)){if(s->lp[0]<1e-20f && s->lp[0]>-1e-20f)s->lp[0]=0.0f;if(s->lp[1]<1e-20f && s->lp[1]>-1e-20f)s->lp[1]=0.0f;}
    if(++pos==FROST_ANTDLY_WORDS)pos=0;
    s->pos=pos;if(s->valid<FROST_ANTDLY_WORDS)++s->valid;
    return echo;
}
/* Knobs once per call (bit-identical between the sample and the block entry). */
typedef struct { float desired,fb,lv,a; } AdKnobs;
static inline __attribute__((always_inline)) AdKnobs ad_knobs(const float *p)
{
    AdKnobs k;float tone=frost_clampf(p[3]*0.01f,0.0f,1.0f);
    k.desired=ad_desired(p);
    k.lv=frost_clampf(p[1]*0.01f,0.0f,1.0f);
    k.fb=0.6f*frost_clampf(p[2]*0.01f,0.0f,1.0f);
    /* 1.5..8 kHz, squared taper (most of the knob in the darker, tape-like range) */
    k.a=FROST_DR_POLE(frost_onepole(1500.0f+6500.0f*tone*tone));
    return k;
}
FROST_HOT FROST_NOINLINE FROST_OVL(antdly) void frost_antdly_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    /* the state in a local copy (registers, not memory, across the loop), written back once */
    FrostAntDelay *s=(FrostAntDelay *)state,w=*s;int16_t *b;
    const AdKnobs k=ad_knobs(p);unsigned i;(void)p_start;
    if(!w.ring){for(i=0;i<n;++i)y[i]=x[i];return;}
    b=w.ring->line.pcm+FROST_ANTDLY_OFF;
    for(i=0;i<n;++i){
        float u=0.0f,echo=0.0f;unsigned odd=frost_dr_in(&w.rate,x[i],&u);
        if(odd)echo=ad_step(&w,b,u,k.desired,k.fb,k.a);
        y[i]=frost_rail(x[i]+k.lv*frost_dr_out(w.rate.a,echo,odd),8.0f);
    }
    *s=w;
}
FROST_NOINLINE FROST_OVL(antdly) float frost_antdly_sample(FrostAntDelay *s,float x,const float *p)
{float y;frost_antdly_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
