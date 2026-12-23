#include "dualecho.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"

void frost_dualecho_reset(FrostDualEcho *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

#define DE_CLEAR_STEP 8u                                   /* 32-bit words cleared a sample */
#define DE_CLEAR (DE_LINE_WORDS/DE_CLEAR_STEP)             /* samples: both lines are DE_LINE_WORDS 32-bit words */
typedef char DeClearCovers[(DE_CLEAR*DE_CLEAR_STEP==DE_LINE_WORDS)?1:-1];
#define DE_MAX ((float)(DE_LINE_WORDS-2u))                 /* + the interpolation neighbour */
#define DE_TINY 1.0e-7f
#define DE_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))        /* a full-rate pole at quarter rate */

/* Knob-derived, once a block. want: TIME in core samples; fb: 0 .. 0.95; a: TONE pole. */
typedef struct { float want[2],fb[2],a,slmax; } DeK;

static inline __attribute__((always_inline)) float de_flush(float v)
{return v<DE_TINY && v>-DE_TINY?0.0f:v;}
/* One core step of line c (its half of the ring at b): glide, read, TONE, record u. */
static inline __attribute__((always_inline)) float de_line(FrostDualEcho *s,int16_t *b,unsigned c,float u,const DeK *k)
{
    float dist=s->dist[c],diff=k->want[c]-dist,echo=0.0f,lp;unsigned d;int32_t q;
    /* As TAPE, no final snap: the float glide may rest a fraction of a sample short, never steps. */
    diff*=0.00179457607f;if(diff>k->slmax)diff=k->slmax;else if(diff< -k->slmax)diff=-k->slmax;
    dist+=diff;s->dist[c]=dist;d=(unsigned)dist;
    if(d<=s->valid){
        unsigned i=s->pos>=d?s->pos-d:s->pos+DE_LINE_WORDS-d,j=i?i-1u:DE_LINE_WORDS-1u;
        float older=d+1u<=s->valid?frost_unpcm16(b[j]):0.0f;
        echo=frost_unpcm16(b[i]);echo+=(dist-(float)d)*(older-echo);
    }
    lp=s->lp[c];lp=de_flush(lp+k->a*(echo-lp));s->lp[c]=lp;
    q=(int32_t)((u+k->fb[c]*lp)*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
    __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
    if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
    b[s->pos]=(int16_t)q;
    return lp;
}
/* Both lines one core step: mid = (A + B) / 2, side = (A - B) / 2. */
static inline __attribute__((always_inline)) void de_step(FrostDualEcho *s,int16_t *b,float u,const DeK *k,float *mid,float *side)
{
    const float a=de_line(s,b,0u,u,k),c=de_line(s,b+DE_LINE_WORDS,1u,u,k);
    *mid=0.5f*(a+c);*side=0.5f*(a-c);
    if(++s->pos==DE_LINE_WORDS)s->pos=0;
    if(s->valid<DE_LINE_WORDS)++s->valid;
}

FROST_HOT FROST_NOINLINE FROST_OVL(dualecho) void frost_dualecho_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostDualEcho *s=(FrostDualEcho *)state;FrostDelay *m=s->ring;unsigned i=0,c;DeK k;
    const unsigned hq=p[7]>0.5f,stereo=frost_side_on();   /* QUALITY: 0 STD, 1 HQ */
    const float mix=p[5]*0.01f,rate=hq?FROST_HALF_KHZ:FROST_QUARTER_KHZ;
    (void)p_start;
    if(hq!=s->hq){FROST_FAR(frost_dualecho_reset)(s);s->hq=hq;}     /* QUALITY changed: empty lines */
    /* The ring holds another effect's words after a reset: clear it first, dry meanwhile. */
    if(s->clear<DE_CLEAR){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned len=DE_CLEAR-s->clear,b,end;
        if(len>n)len=n;
        b=s->clear*DE_CLEAR_STEP;end=b+len*DE_CLEAR_STEP;
        for(;b<end;++b)w[b]=0u;
        s->clear+=len;
        for(;i<len;++i){y[i]=x[i]-mix*x[i];if(stereo)frost_side_write(0.0f);}
        if(i==n)return;
    }
    for(c=0;c<2u;++c){
        float want=p[c]*rate;
        if(want>DE_MAX)want=DE_MAX;
        if(want<1.0f)want=1.0f;
        k.want[c]=want;k.fb[c]=0.0095f*p[2u+c];
        if(s->dist[c]<=0.0f)s->dist[c]=want;
    }
    k.a=frost_onepole(1200.0f+(hq?78.0f:33.0f)*p[4]);
    k.a=hq?FROST_DR_POLE(k.a):DE_QPOLE(k.a);
    k.slmax=hq?2.0f:1.0f;
    if(!stereo){m->rate.b[0]=m->rate.b[1]=m->rate.b[2]=0.0f;s->zi[1]=0.0f;}
    {int16_t *b=m->line.pcm;FrostDelayRate rt=m->rate;
    if(hq){
        for(;i<n;++i){
            float u=0.0f,wet=0.0f,side=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
            if(odd)de_step(s,b,u,&k,&wet,&side);
            wet=frost_dr_out(rt.a,wet,odd);
            y[i]=xi+mix*(wet-xi);
            if(stereo)frost_side_write(mix*frost_dr_out(rt.b,side,odd));
        }
    }
    else{
        const float ain=FROST_DR_POLE(frost_onepole(3800.0f)),img=FROST_DR_POLE(frost_onepole(5000.0f));
        for(;i<n;++i){
            float u=0.0f,wet=0.0f,side=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
            if(odd){
                s->za[0]=de_flush(s->za[0]+ain*(u-s->za[0]));s->za[1]=de_flush(s->za[1]+ain*(s->za[0]-s->za[1]));
                if(s->ph){
                    float mid,sd;
                    de_step(s,b,0.5f*(s->uh+s->za[1]),&k,&mid,&sd);
                    wet=0.5f*(s->ol[0]+mid);s->ol[0]=mid;side=0.5f*(s->ol[1]+sd);s->ol[1]=sd;
                }
                else{wet=s->ol[0];side=s->ol[1];s->uh=s->za[1];}
                s->ph^=1u;
                wet=s->zi[0]=de_flush(s->zi[0]+img*(wet-s->zi[0]));
                if(stereo)side=s->zi[1]=de_flush(s->zi[1]+img*(side-s->zi[1]));
            }
            wet=frost_dr_out(rt.a,wet,odd);
            y[i]=xi+mix*(wet-xi);
            if(stereo)frost_side_write(mix*frost_dr_out(rt.b,side,odd));
        }
    }
    m->rate=rt;}
}
FROST_NOINLINE FROST_OVL(dualecho) float frost_dualecho_sample(FrostDualEcho *s,float x,const float *p)
{float y;frost_dualecho_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
