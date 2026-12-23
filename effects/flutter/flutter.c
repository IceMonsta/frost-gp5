/* ========================================
 *  FLUTTER: adapted from Airwindows Flutter2
 *  Copyright (c) airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "flutter.h"
#include <stdint.h>
#include "../common/frost_dsp.h"
#include "../common/frost_bass.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define FL_MASK 2047u

void frost_flutter_reset(FrostFlutter *s)
{
    unsigned i;
    s->wr=0u;s->phase=0.5f;s->nextmax=0.5f;s->rng=0x9E3779B9u;s->blp=0.0f;   /* the original's sweep starts at pi */
    if(s->buf)for(i=0;i<=FL_MASK;++i)s->buf[i]=0;
}

/* INSTR BASS: below a 150 Hz split the wobbled signal reads the line at the sweep's fixed centre,
 * so the low notes keep their pitch: wet + LP(centre - wet). */
FROST_HOT FROST_NOINLINE FROST_OVL(flutter) void frost_flutter_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostFlutter *s=(FrostFlutter *)state;unsigned i,wr=s->wr;
    int16_t *buf=s->buf;
    const float A=frost_clampf(p[0]*0.01f,0.0f,1.0f),B=frost_clampf(p[1]*0.01f,0.0f,1.0f),
        A2=A*A,depth=A2*A2*97.9591837f,                          /* up to 2 x 90 samples */
        freq=B*B*B*(0.018375f/6.28318531f),                    /* the original's 0.02 B^3 radians, in cycles */
        wet=frost_clampf(p[2]*0.01f,0.0f,1.0f),dry=1.0f-wet;
    const unsigned bass=frost_bass_on(p[3]),c0=(unsigned)depth;const float cf=depth-(float)c0,gx=bass?frost_onepole(150.0f):0.0f;
    float ph=s->phase,nm=s->nextmax,bl=s->blp;uint32_t r=s->rng;
    (void)p_start;
    if(!buf){for(i=0;i<n;++i)y[i]=x[i];return;}
    for(i=0;i<n;++i){
        const float xi=x[i];float off,f,a,b;unsigned n0;
        buf[wr]=frost_pcm16(xi);
        off=depth+depth*frost_sin01_inl(ph);
        ph+=nm*freq;
        if(ph>=1.0f){
            ph-=1.0f;
            r^=r<<13;r^=r>>17;r^=r<<5;
            nm=0.24f+(float)(r>>8)*(0.74f/16777216.0f);
        }
        n0=(unsigned)off;f=off-(float)n0;
        a=frost_unpcm16(buf[(wr-n0)&FL_MASK]);
        b=frost_unpcm16(buf[(wr-n0-1u)&FL_MASK]);
        a+=(b-a)*f;
        if(bass){
            const float ca=frost_unpcm16(buf[(wr-c0)&FL_MASK]),cb=frost_unpcm16(buf[(wr-c0-1u)&FL_MASK]);
            bl+=gx*((ca+(cb-ca)*cf-a)-bl);a+=bl;
        }
        y[i]=wet*a+dry*xi;
        wr=(wr+1u)&FL_MASK;
    }
    s->wr=wr;s->phase=ph;s->nextmax=nm;s->rng=r;
    if(bass)s->blp=bl;
}
FROST_NOINLINE FROST_OVL(flutter) float frost_flutter_sample(FrostFlutter *s,float x,const float *p)
{float y;frost_flutter_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
