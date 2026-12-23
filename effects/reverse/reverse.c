#include "reverse.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_reverse_reset(FrostReverse *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Lengths in core samples, primes. HQ at 24,000 Hz, STD at 12,000 Hz (the same times). */
#define RV_HP1 113u                /* HQ: before the line 5, 10 ms; after the taps 6, 13 ms */
#define RV_HP2 229u
#define RV_HQ1 131u
#define RV_HQ2 277u
#define RV_SP1 59u                 /* STD: before the line 5, 10 ms; after the taps 6 ms */
#define RV_SP2 113u
#define RV_SQ1 67u
#define RV_G 0.68f                 /* every allpass */
/* One ring, one pointer (as SHIMMER): a word written at step t sits at (base-t); d steps
 * later it is read at (base+d-t). Each line reserves its longest read plus two words. */
#define RB_HP1 0u
#define RB_HP2 (RB_HP1+RV_HP1+2u)
#define RB_HQ1 (RB_HP2+RV_HP2+2u)
#define RB_HQ2 (RB_HQ1+RV_HQ1+2u)
#define RB_HL (RB_HQ2+RV_HQ2+2u)
#define RB_SP1 0u
#define RB_SP2 (RB_SP1+RV_SP1+2u)
#define RB_SQ1 (RB_SP2+RV_SP2+2u)
#define RB_SL (RB_SQ1+RV_SQ1+2u)
#define RV_M (FROST_REVERSE_WORDS-1u)
/* 2026-12-20 (option 1): STD keeps its allpasses and its 700 ms line in the first 8,192 words (one mask, as before),
 * so a tail delay fits after it (engine/metadata.h FROST_RING_RV_STD); the audio is the same. */
#define RV_SM (FROST_RING_RV_STD-1u)
typedef char RvStdFits[(FROST_RING_RV_STD-RB_SL-2u>=7800u && (FROST_RING_RV_STD&RV_SM)==0u)?1:-1];   /* 700 ms, a power of two */
#define RV_STAPS 12u
typedef char RvLineFits[(FROST_REVERSE_WORDS-RB_HL-2u>=15600u && FROST_REVERSE_WORDS-RB_SL-2u>=7800u)?1:-1];   /* 700 ms */
#define RV_GLIDE 16.0f                          /* TIME moves at most this many half-rate samples a block */
#define RV_CLEAR 1024u
#define RV_CLEAR_STEP 8u                        /* 32-bit words a sample: 8 x 1,024 x 2 = the ring */
#ifndef RV_GAIN
#define RV_GAIN 1.41f                           /* +3 dB: the slower path and TONE take some top off */
#endif
typedef char RvClearCovers[(RV_CLEAR*RV_CLEAR_STEP*2u>=FROST_REVERSE_WORDS)?1:-1];
/* Tap positions in 1/1024ths of TIME, unevenly spaced (no flutter at one rate), the last at
 * TIME itself, where the wash stops. HQ: six over the first half, ten over the second (where
 * the gains are highest, so the swell has no holes). Signs: a fixed irregular pattern
 * (bit k set = tap k negative), applied once a block. */
static const uint16_t rv_frac_hq[FROST_REVERSE_TAPS] FROST_XDATA={80,163,249,333,421,512,561,616,663,718,766,821,869,924,971,1024};
static const uint16_t rv_frac_std[RV_STAPS] FROST_XDATA={82,164,251,338,420,512,599,681,768,850,937,1024};
#define RV_NEG_HQ 0x34B2u          /* taps 1 4 5 7 10 12 13 */
#define RV_NEG_STD 0x04B2u         /* taps 1 4 5 7 10 */

static inline __attribute__((always_inline)) float rv_rd(const int16_t *b,unsigned at)
{return frost_unpcm16(b[at&RV_M]);}
/* Store: truncated toward zero and saturated (+/- 4.0 full scale, as SHIMMER). */
static inline __attribute__((always_inline)) void rv_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at&RV_M]=(int16_t)q;}
static inline __attribute__((always_inline)) float rv_ap(int16_t *b,unsigned base,unsigned t,unsigned len,float x)
{float d=rv_rd(b,base+len-t),w=x+RV_G*d;rv_wr(b,base-t,w);return d-RV_G*w;}
/* STD: the same, on its 8,192-word window (the masked index of a word in the window is the same in both). */
#define rv_rds(b,at) rv_rd((b),(at)&RV_SM)
#define rv_wrs(b,at,v) rv_wr((b),(at)&RV_SM,(v))
static inline __attribute__((always_inline)) float rv_aps(int16_t *b,unsigned base,unsigned t,unsigned len,float x)
{float d=rv_rds(b,base+len-t),w=x+RV_G*d;rv_wrs(b,base-t,w);return d-RV_G*w;}
/* 1/sqrt(x), x > 0: the bit trick and three Newton steps (once a block). */
static inline float rv_rsqrt(float x)
{union{float f;uint32_t u;}v;float y;v.f=x;v.u=0x5f3759dfu-(v.u>>1);y=v.f;
 y*=1.5f-0.5f*x*y*y;y*=1.5f-0.5f*x*y*y;y*=1.5f-0.5f*x*y*y;return y;}
#define RV_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))   /* a full-rate pole at quarter rate */

/* 2026-12-20 (option 1, ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the code below is module
 * reverse_ring, loaded only beside a tail delay; the small module after it is main's code, text unchanged, so its size
 * stays main's. Host builds have only this code (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
#define REVERSE_OVL FROST_OVL(reverse_ring)
#define frost_reverse_block frost_reverse_ring_block
#define frost_reverse_sample frost_reverse_ring_sample
#else
#define REVERSE_OVL FROST_OVL(reverse)
#endif
FROST_HOT FROST_NOINLINE REVERSE_OVL void frost_reverse_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostReverse *s=(FrostReverse *)state;FrostDelay *m=s->ring;unsigned i,k;
    const unsigned hq=p[4]>0.5f;          /* QUALITY: 0 STD, 1 HQ */
    const unsigned nt=hq?FROST_REVERSE_TAPS:RV_STAPS,neg=hq?RV_NEG_HQ:RV_NEG_STD,base=hq?RB_HL:RB_SL;
    const uint16_t *fr=hq?rv_frac_hq:rv_frac_std;
    const float mix=p[2]*0.01f,shape=p[1]*0.01f,rate=hq?FROST_HALF_KHZ:FROST_QUARTER_KHZ;
    const float tone=hq?FROST_DR_POLE(frost_onepole(1000.0f+80.0f*p[3])):RV_QPOLE(frost_onepole(1000.0f+80.0f*p[3]));
    const float dmin=100.0f*rate,dmax=650.0f*rate,glide=hq?RV_GLIDE:0.5f*RV_GLIDE;
    float want=p[0]*rate,g[FROST_REVERSE_TAPS],e=0.0f,norm;unsigned tp[FROST_REVERSE_TAPS],ti;
    (void)p_start;
    if(hq!=s->hq){s->hq=hq;s->clear=0;}   /* QUALITY changed: clear again (23 ms without wet) */
    if(want<dmin)want=dmin;
    if(want>dmax)want=dmax;
    if(s->time<=0.0f || !s->clear)s->time=want;
    else{float d=want-s->time;if(d>glide)d=glide;else if(d< -glide)d=-glide;s->time+=d;}
    ti=(unsigned)s->time;
    /* SHAPE: from equal gains (a gated reverb) to 0.2 f + 0.8 f^2 (the reverse swell) */
    for(k=0;k<nt;++k){
        float f=(float)fr[k]*(1.0f/1024.0f);
        g[k]=1.0f-shape+shape*f*(0.2f+0.8f*f);e+=g[k]*g[k];
        tp[k]=base+((ti*fr[k])>>10);
    }
    norm=RV_GAIN*rv_rsqrt(e);
    for(k=0;k<nt;++k)g[k]*=(neg>>k)&1u?-norm:norm;
    /* After a reset the ring holds another effect's words: clear it in pieces over the first
     * 1,024 samples (16 blocks, 23 ms), dry meanwhile; the path's filters start from zero. */
    if(s->clear<RV_CLEAR){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,end;
        if(!s->clear){frost_dr_reset(&m->rate);s->n=s->ph=0;s->lp=s->za[0]=s->za[1]=s->uh=s->ol=s->zi=0.0f;}
        if(c>RV_CLEAR)c=RV_CLEAR;
        b=s->clear*RV_CLEAR_STEP;end=c*RV_CLEAR_STEP;
        if(!hq && end>FROST_RING_RV_STD/2u)end=FROST_RING_RV_STD/2u;   /* STD: its window only (a tail delay may follow) */
        for(i=b;i<end;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i)y[i]=x[i]-mix*x[i];
        return;
    }
    {int16_t *b=m->line.pcm;unsigned t=s->n;float lp=s->lp;FrostDelayRate rt=m->rate;
    if(hq){
        for(i=0;i<n;++i){
            float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
            if(odd){
                float v=rv_ap(b,RB_HP1,t,RV_HP1,u),w;
                v=rv_ap(b,RB_HP2,t,RV_HP2,v);
                rv_wr(b,RB_HL-t,v);
                w=g[0]*rv_rd(b,tp[0]-t);
                for(k=1;k<FROST_REVERSE_TAPS;++k)w+=g[k]*rv_rd(b,tp[k]-t);
                w=rv_ap(b,RB_HQ1,t,RV_HQ1,w);
                w=rv_ap(b,RB_HQ2,t,RV_HQ2,w);
                lp+=tone*(w-lp);wet=lp;
                ++t;
            }
            wet=frost_dr_out(rt.a,wet,odd);
            y[i]=xi+mix*(wet-xi);
        }
    }
    else{
        /* STD: the half-rate stream band-limited (two poles at 3.8 kHz), each pair's mean into
         * the core at 12,000 Hz; the core's output back by linear interpolation and one pole
         * at 5 kHz (the interpolation's images). */
        const float ain=FROST_DR_POLE(frost_onepole(3800.0f)),img=FROST_DR_POLE(frost_onepole(5000.0f));
        unsigned ph=s->ph;float za0=s->za[0],za1=s->za[1],uh=s->uh,ol=s->ol,zi=s->zi;
        for(i=0;i<n;++i){
            float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
            if(odd){
                za0+=ain*(u-za0);za1+=ain*(za0-za1);
                if(ph){
                    float v=rv_aps(b,RB_SP1,t,RV_SP1,0.5f*(uh+za1)),w;
                    v=rv_aps(b,RB_SP2,t,RV_SP2,v);
                    rv_wrs(b,RB_SL-t,v);
                    w=g[0]*rv_rds(b,tp[0]-t);
                    for(k=1;k<RV_STAPS;++k)w+=g[k]*rv_rds(b,tp[k]-t);
                    w=rv_aps(b,RB_SQ1,t,RV_SQ1,w);
                    lp+=tone*(w-lp);
                    wet=0.5f*(ol+lp);ol=lp;
                    ++t;
                }
                else{wet=ol;uh=za1;}
                ph^=1u;
                zi+=img*(wet-zi);wet=zi;
            }
            wet=frost_dr_out(rt.a,wet,odd);
            y[i]=xi+mix*(wet-xi);
        }
        s->ph=ph;s->za[0]=za0;s->za[1]=za1;s->uh=uh;s->ol=ol;s->zi=zi;
    }
    m->rate=rt;s->n=t;s->lp=lp;}
}
FROST_NOINLINE REVERSE_OVL float frost_reverse_sample(FrostReverse *s,float x,const float *p)
{float y;frost_reverse_block(s,&x,&y,1u,p,0);return y;}

#undef REVERSE_OVL
#undef frost_reverse_block
#undef frost_reverse_sample

#if FROST_RING_PARTS
FROST_HOT FROST_NOINLINE FROST_OVL(reverse) void frost_reverse_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostReverse *s=(FrostReverse *)state;FrostDelay *m=s->ring;unsigned i,k;
    const unsigned hq=p[4]>0.5f;          /* QUALITY: 0 STD, 1 HQ */
    const unsigned nt=hq?FROST_REVERSE_TAPS:RV_STAPS,neg=hq?RV_NEG_HQ:RV_NEG_STD,base=hq?RB_HL:RB_SL;
    const uint16_t *fr=hq?rv_frac_hq:rv_frac_std;
    const float mix=p[2]*0.01f,shape=p[1]*0.01f,rate=hq?FROST_HALF_KHZ:FROST_QUARTER_KHZ;
    const float tone=hq?FROST_DR_POLE(frost_onepole(1000.0f+80.0f*p[3])):RV_QPOLE(frost_onepole(1000.0f+80.0f*p[3]));
    const float dmin=100.0f*rate,dmax=650.0f*rate,glide=hq?RV_GLIDE:0.5f*RV_GLIDE;
    float want=p[0]*rate,g[FROST_REVERSE_TAPS],e=0.0f,norm;unsigned tp[FROST_REVERSE_TAPS],ti;
    (void)p_start;
    if(hq!=s->hq){s->hq=hq;s->clear=0;}   /* QUALITY changed: clear again (23 ms without wet) */
    if(want<dmin)want=dmin;
    if(want>dmax)want=dmax;
    if(s->time<=0.0f || !s->clear)s->time=want;
    else{float d=want-s->time;if(d>glide)d=glide;else if(d< -glide)d=-glide;s->time+=d;}
    ti=(unsigned)s->time;
    /* SHAPE: from equal gains (a gated reverb) to 0.2 f + 0.8 f^2 (the reverse swell) */
    for(k=0;k<nt;++k){
        float f=(float)fr[k]*(1.0f/1024.0f);
        g[k]=1.0f-shape+shape*f*(0.2f+0.8f*f);e+=g[k]*g[k];
        tp[k]=base+((ti*fr[k])>>10);
    }
    norm=RV_GAIN*rv_rsqrt(e);
    for(k=0;k<nt;++k)g[k]*=(neg>>k)&1u?-norm:norm;
    /* After a reset the ring holds another effect's words: clear it in pieces over the first
     * 1,024 samples (16 blocks, 23 ms), dry meanwhile; the path's filters start from zero. */
    if(s->clear<RV_CLEAR){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,end;
        if(!s->clear){frost_dr_reset(&m->rate);s->n=s->ph=0;s->lp=s->za[0]=s->za[1]=s->uh=s->ol=s->zi=0.0f;}
        if(c>RV_CLEAR)c=RV_CLEAR;
        b=s->clear*RV_CLEAR_STEP;end=c*RV_CLEAR_STEP;
        for(i=b;i<end;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i)y[i]=x[i]-mix*x[i];
        return;
    }
    {int16_t *b=m->line.pcm;unsigned t=s->n;float lp=s->lp;FrostDelayRate rt=m->rate;
    if(hq){
        for(i=0;i<n;++i){
            float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
            if(odd){
                float v=rv_ap(b,RB_HP1,t,RV_HP1,u),w;
                v=rv_ap(b,RB_HP2,t,RV_HP2,v);
                rv_wr(b,RB_HL-t,v);
                w=g[0]*rv_rd(b,tp[0]-t);
                for(k=1;k<FROST_REVERSE_TAPS;++k)w+=g[k]*rv_rd(b,tp[k]-t);
                w=rv_ap(b,RB_HQ1,t,RV_HQ1,w);
                w=rv_ap(b,RB_HQ2,t,RV_HQ2,w);
                lp+=tone*(w-lp);wet=lp;
                ++t;
            }
            wet=frost_dr_out(rt.a,wet,odd);
            y[i]=xi+mix*(wet-xi);
        }
    }
    else{
        /* STD: the half-rate stream band-limited (two poles at 3.8 kHz), each pair's mean into
         * the core at 12,000 Hz; the core's output back by linear interpolation and one pole
         * at 5 kHz (the interpolation's images). */
        const float ain=FROST_DR_POLE(frost_onepole(3800.0f)),img=FROST_DR_POLE(frost_onepole(5000.0f));
        unsigned ph=s->ph;float za0=s->za[0],za1=s->za[1],uh=s->uh,ol=s->ol,zi=s->zi;
        for(i=0;i<n;++i){
            float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
            if(odd){
                za0+=ain*(u-za0);za1+=ain*(za0-za1);
                if(ph){
                    float v=rv_ap(b,RB_SP1,t,RV_SP1,0.5f*(uh+za1)),w;
                    v=rv_ap(b,RB_SP2,t,RV_SP2,v);
                    rv_wr(b,RB_SL-t,v);
                    w=g[0]*rv_rd(b,tp[0]-t);
                    for(k=1;k<RV_STAPS;++k)w+=g[k]*rv_rd(b,tp[k]-t);
                    w=rv_ap(b,RB_SQ1,t,RV_SQ1,w);
                    lp+=tone*(w-lp);
                    wet=0.5f*(ol+lp);ol=lp;
                    ++t;
                }
                else{wet=ol;uh=za1;}
                ph^=1u;
                zi+=img*(wet-zi);wet=zi;
            }
            wet=frost_dr_out(rt.a,wet,odd);
            y[i]=xi+mix*(wet-xi);
        }
        s->ph=ph;s->za[0]=za0;s->za[1]=za1;s->uh=uh;s->ol=ol;s->zi=zi;
    }
    m->rate=rt;s->n=t;s->lp=lp;}
}
FROST_NOINLINE FROST_OVL(reverse) float frost_reverse_sample(FrostReverse *s,float x,const float *p)
{float y;frost_reverse_block(s,&x,&y,1u,p,0);return y;}

#endif
#include "../../engine/overlay_far_off.h"
