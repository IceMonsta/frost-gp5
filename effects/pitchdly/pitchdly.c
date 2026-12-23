/* ========================================
 *  PITCHDLY: adapted from Airwindows PitchDelay
 *  Copyright (c) 2016 airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "pitchdly.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define PD_N FROST_PITCHDLY_WORDS
#define PD_M (PD_N-1u)
#define PD_SCALE 8192.0f            /* +/- 4.0 full scale: the input plus up to 3x the clipped regen */
#define PD_CLEAR 1024u
#define PD_CLEAR_STEP 8u            /* 32-bit words a sample: 8 x 1,024 x 2 = the ring */
typedef char PdClearCovers[(PD_CLEAR*PD_CLEAR_STEP*2u>=PD_N)?1:-1];
#define PD_KMAX 10.8843537f               /* the original's window: 20 |v| speed at 44.1 kHz = 10 |v| speed here */
#define PD_KCAP 80.2f               /* 95 % of the ring / (2 pi x 30.9): caps the window at fast speeds */

void frost_pitchdly_reset(FrostPitchdly *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->head=(float)(PD_N-1u);
 if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

static inline __attribute__((always_inline)) float pd_rd(const int16_t *b,unsigned at){return (float)b[at&PD_M]*(1.0f/PD_SCALE);}
static inline __attribute__((always_inline)) void pd_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*PD_SCALE);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at&PD_M]=(int16_t)q;}
/* sin(2 pi phase), phase in [0, 1) (the frost_sin01 polynomial). */
static inline __attribute__((always_inline)) float pd_sin01(float phase)
{float t=phase<0.25f?4.0f*phase:phase<0.75f?2.0f-4.0f*phase:4.0f*phase-4.0f,t2=t*t;
 return t*(1.57079633f+t2*(-0.64596409f+t2*(0.07969262f+t2*(-0.00468175f+t2*0.00015957f))));}
/* sin(x), x clamped to +/- pi/2 (the regeneration's soft clip; past that the original folds back). */
static inline __attribute__((always_inline)) float pd_sinclip(float x)
{float t,t2;if(x>1.57079633f)return 1.0f;if(x< -1.57079633f)return -1.0f;t=x*0.63661977f;t2=t*t;
 return t*(1.57079633f+t2*(-0.64596409f+t2*(0.07969262f+t2*(-0.00468175f+t2*0.00015957f))));}
static inline __attribute__((always_inline)) float pd_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
typedef char PdNPow2[((PD_N & (PD_N - 1u)) == 0u) ? 1 : -1];
/* tan(x) for 0 < x <= 1.32: Pade [3/2], within 2 %. Once a block. Always inline: a plain
 * static call from the overlay copy would be a short bl to Flash, out of range from SRAM. */
static inline __attribute__((always_inline)) float pd_tan(float x){float x2=x*x;return x*(15.0f-x2)/(15.0f-6.0f*x2);}
typedef struct { float b0,a1,a2; } PdBq;   /* band-pass: b1 = 0, b2 = -b0 */
static inline __attribute__((always_inline)) void pd_bp(PdBq *f,float fn,float q)
{float K=pd_tan(3.14159265f*fn),n=1.0f/(1.0f+K/q+K*K);f->b0=K/q*n;f->a1=2.0f*(K*K-1.0f)*n;f->a2=(1.0f-K/q+K*K)*n;}
static inline __attribute__((always_inline)) float pd_bq(const PdBq *f,float *z,float v)
{float t=v*f->b0+z[0];z[0]=-t*f->a1+z[1];z[1]=-v*f->b0-t*f->a2;return t;}

FROST_HOT FROST_NOINLINE FROST_OVL(pitchdly) void frost_pitchdly_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostPitchdly *s=(FrostPitchdly *)state;FrostDelay *m=s->ring;unsigned i;
    if(!m){for(i=0;i<n;++i)y[i]=x[i];return;}
    const float tk=1.0f-frost_clampf(p[0]*0.01f,0.0f,1.0f),t2=tk*tk,speed=frost_clampf(0.91875f+18.375f*t2*t2,1.0f,21.0f),inv=1.0f/speed;
    const float B=frost_clampf(p[1]*0.01f,0.0f,1.0f),C=frost_clampf(p[2]*0.01f,0.0f,1.0f),D=frost_clampf(p[3]*0.01f,0.0f,1.0f);
    const float v=(frost_clampf(p[4]*0.01f,0.0f,1.0f)-0.5f)*61.8f,av=v<0.0f?-v:v;
    const float mx=frost_clampf(p[5]*0.01f,0.0f,1.0f),wet=mx>0.5f?1.0f:2.0f*mx,dry=mx<0.5f?1.0f:2.0f-2.0f*mx;
    float k=PD_KMAX*speed>PD_KCAP?PD_KCAP*inv:PD_KMAX,win,step,fn,reso;PdBq rf,of;
    (void)p_start;
    if(k>PD_KMAX)k=PD_KMAX;
    win=6.28318531f*(k*av*speed+1.0f);           /* the taps' window, ring words */
    step=0.002f*v/(6.28318531f*k);                /* the sweep's phase step: pitch 1 + 0.002 v |v| */
    fn=1.8375f*(C*C*C*0.4f+0.0001f);if(fn>0.42f)fn=0.42f;   /* the original's frequency at 44.1 kHz, here at half rate */
    reso=D*D+0.01f;
    pd_bp(&rf,fn,reso);pd_bp(&of,fn,reso*1.61803399f);
    if(s->clear<PD_CLEAR){
        volatile int16_t *dst=(volatile int16_t *)m->line.pcm;unsigned c=s->clear+n,b,e;
        if(c>PD_CLEAR)c=PD_CLEAR;
        b=s->clear*(PD_CLEAR_STEP*2u);e=c*(PD_CLEAR_STEP*2u);
        if(b>PD_N)b=PD_N;
        if(e>PD_N)e=PD_N;
        for(i=b;i<e;++i)dst[i]=0;
        e=c-s->clear;s->clear=c;   /* the samples this clear covers: dry only; the rest of the block runs on */
        for(i=0;i<e;++i)y[i]=dry*x[i];
        if(e>=n)return;
        x+=e;y+=e;n-=e;
    }
    {int16_t *b=m->line.pcm;FrostDelayRate rt=m->rate;
     float head=s->head,prev=s->prev,regen=s->regen,ph=s->phase,rz[2],oz[2];
     const float fb=B;
     rz[0]=s->rz[0];rz[1]=s->rz[1];oz[0]=s->oz[0];oz[1]=s->oz[1];
    for(i=0;i<n;++i){
        float u=0.0f,w=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float ns,inc,nh,ta,tb,ca,o;unsigned pos,end;
            ns=pd_bq(&rf,rz,u+regen*fb*(3.0f-2.0f*(regen<0.0f?-regen:regen)));
            nh=head-speed;
            if(nh<0.0f)nh+=(float)PD_N;
            if(!(nh>=0.0f && nh<(float)PD_N))nh=0.0f;
            inc=(ns-prev)*inv;
            pos=(unsigned)head & PD_M;
            end=(unsigned)nh & PD_M;
            pd_wr(b,pos,prev);
            {unsigned guard=0u;
             while(pos!=end && guard++<24u){pd_wr(b,pos,prev);prev+=inc;pos=(pos-1u)&PD_M;}}
            prev=ns;head=nh;
            ph+=step;if(ph>=1.0f)ph-=1.0f;else if(ph<0.0f)ph+=1.0f;
            if(!(ph>=0.0f && ph<1.0f))ph=0.0f;
            ta=head-ph*win;if(ta<0.0f)ta+=(float)PD_N;
            {float q=ph+0.5f;if(q>=1.0f)q-=1.0f;tb=head-q*win;if(tb<0.0f)tb+=(float)PD_N;}
            ca=pd_sin01(ph<0.75f?ph+0.25f:ph-0.75f);   /* cos(2 pi ph) */
            o=pd_rd(b,(unsigned)ta)*0.25f*(1.0f-ca)+pd_rd(b,(unsigned)tb)*0.25f*(1.0f+ca);
            regen=pd_sinclip(o);
            w=pd_bq(&of,oz,o);
        }
        w=frost_dr_out(rt.a,w,odd);
        if(odd){   /* each step (not once a block, so the block entry matches the sample entry): states too small to hear go to exact zero */
            rt.a[0]=pd_flush(rt.a[0]);rt.a[1]=pd_flush(rt.a[1]);rt.a[2]=pd_flush(rt.a[2]);
            prev=pd_flush(prev);regen=pd_flush(regen);rz[0]=pd_flush(rz[0]);rz[1]=pd_flush(rz[1]);oz[0]=pd_flush(oz[0]);oz[1]=pd_flush(oz[1]);
        }
        y[i]=dry*xi+wet*w;
    }
    m->rate=rt;s->head=head;s->prev=prev;s->regen=regen;s->phase=ph;
    s->rz[0]=rz[0];s->rz[1]=rz[1];s->oz[0]=oz[0];s->oz[1]=oz[1];}
}
FROST_NOINLINE FROST_OVL(pitchdly) float frost_pitchdly_sample(FrostPitchdly *s,float x,const float *p)
{float y;frost_pitchdly_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
