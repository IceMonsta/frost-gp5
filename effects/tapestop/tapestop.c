#include "tapestop.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define TS_LEN FROST_DELAY_WORDS                        /* half-rate samples: one second */
#define TS_LAG_MAX ((float)(2u*(FROST_DELAY_WORDS-8u))) /* the read head never falls further behind */
#define TS_IN (1.0f/144.0f)                             /* HOLD on: 3 ms */
#define TS_OUT (1.0f/240.0f)                            /* back to the live guitar: 5 ms */

/* Nothing is cleared: only samples recorded after the reset are ever read. */
void frost_tapestop_reset(FrostTapeStop *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;}}

FROST_HOT FROST_NOINLINE FROST_OVL(tapestop) void frost_tapestop_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostTapeStop *s=(FrostTapeStop *)state;int16_t *b=s->ring->line.pcm;unsigned i;
    const unsigned hold=p[0]>=0.5f,linear=p[4]>=0.5f,instant=p[2]<39.5f;
    const float du=1.0f/(FROST_KHZ*frost_clampf(p[1],40.0f,1200.0f)),           /* STOP */
        ds=1.0f/(FROST_KHZ*frost_clampf(p[2],40.0f,1000.0f)),                   /* START */
        t=frost_clampf(p[3],0.0f,100.0f)*0.01f,dark=t*(2.0f-t);             /* TONE */
    float x1=s->x1,lag=s->lag,u=s->u,g=s->g,z=s->z;
    unsigned w=s->w,ph=s->ph,count=s->count,armed=s->armed|!hold;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i];
        float v,r,d,f,a,c,gain;int at,prev;
        /* record at half rate, always: braking reads what comes in after the press */
        if(ph){
            int32_t q=(int32_t)(0.5f*(x1+xi)*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
            __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
            if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
            b[w]=(int16_t)q;w=w+1u==TS_LEN?0u:w+1u;if(count<TS_LEN)++count;ph=0u;
        }else{x1=xi;ph=1u;}
        if(hold && armed && count>=4u){
            g+=TS_IN;if(g>1.0f)g=1.0f;
            u+=du;if(u>1.0f)u=1.0f;
        }else if(g>0.0f){
            if(instant){g-=TS_OUT;}
            else{
                if(u>=1.0f)lag=0.0f;   /* fully stopped (silent): spin up from the live input */
                if(u>0.0f){u-=ds;if(u<0.0f)u=0.0f;}
                else g-=TS_OUT;        /* up to speed: cross to the live guitar */
            }
            if(g<0.0f)g=0.0f;
        }
        if(g==0.0f){u=lag=z=0.0f;y[i]=xi;continue;}
        v=1.0f-u;r=linear?v:v*v;
        /* read `lag` samples (and 4 more, for the recording's pair) behind */
        d=0.5f*(lag+(ph?2.5f:3.5f));
        at=(int)d;f=d-(float)at;
        at=(int)w-1-at;if(at<0)at+=(int)TS_LEN;
        prev=at?at-1:(int)TS_LEN-1;
        a=frost_unpcm16(b[at]);c=frost_unpcm16(b[prev]);a+=f*(c-a);
        z+=(1.0f-dark*(1.0f-r*r))*(a-z);
        if(!(w&63u) && z<1e-20f && z>-1e-20f)z=0.0f;   /* by the ring index, never by the block */
        gain=r*(1.0f/0.15f);if(gain>1.0f)gain=1.0f;
        y[i]=xi+g*(z*gain-xi);
        lag+=1.0f-r;if(lag>TS_LAG_MAX)lag=TS_LAG_MAX;
    }
    s->x1=x1;s->lag=lag;s->u=u;s->g=g;s->z=z;s->w=w;s->ph=ph;s->count=count;s->armed=armed;
}
FROST_HOT FROST_NOINLINE FROST_OVL(tapestop) float frost_tapestop_sample(FrostTapeStop *s,float x,const float *p)
{float y;frost_tapestop_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
