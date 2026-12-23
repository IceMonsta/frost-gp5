/* ========================================
 *  ENSEMBLE: adapted from Airwindows ChorusEnsemble
 *  Copyright (c) airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "ensemble.h"
#include <stdint.h>
#include "../common/frost_dsp.h"
#include "../common/frost_bass.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define EN_MASK 2047u

void frost_ensemble_reset(FrostEnsemble *s)
{
    unsigned i;
    s->wr=0u;s->c=0.0f;s->s=1.0f;   /* the original's sweep starts at pi / 2 */
    s->air_prev=s->air_even=s->air_odd=s->blp=0.0f;s->count=0u;
    if(s->buf)for(i=0;i<=EN_MASK;++i)s->buf[i]=0;
}

/* One voice: the original's 3-point read at offset (taps offset - 1, offset, offset + 1
 * samples back from the newest), with its curvature term. */
static inline __attribute__((always_inline)) float en_voice(const int16_t *buf,unsigned wr,float off)
{
    unsigned n0;float f,a,b,c;
    off=off<1.0f?1.0f:off>2040.0f?2040.0f:off;
    n0=(unsigned)off;f=off-(float)n0;
    a=frost_unpcm16(buf[(wr-n0+1u)&EN_MASK]);
    b=frost_unpcm16(buf[(wr-n0)&EN_MASK]);
    c=frost_unpcm16(buf[(wr-n0-1u)&EN_MASK]);
    return a*(1.0f-f)+b+c*f-((a-b)-(b-c))*0.02f;
}

/* INSTR BASS: the voices chorus the highs above a 150 Hz split; the lows pass clean. */
FROST_HOT FROST_NOINLINE FROST_OVL(ensemble) void frost_ensemble_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostEnsemble *s=(FrostEnsemble *)state;unsigned i,cnt=s->count,wr=s->wr;
    int16_t *buf=s->buf;
    const float A=frost_clampf(p[0]*0.01f,0.0f,1.0f),B=frost_clampf(p[1]*0.01f,0.0f,1.0f),
        wet=frost_clampf(p[2]*0.01f,0.0f,1.0f),
        w=A*A*A*0.00091875f,w2=w*w,                       /* the original's speed, radians per sample */
        rc=1.0f-w2*(0.5f-w2*(1.0f/24.0f)),rs=w*(1.0f-w2*(1.0f/6.0f)),
        range=frost_clampf(B*B*B*435.37415f,0.0f,408.0f),mod=range*wet,
        r1=range,r2=2.0f*range,r3=3.0f*range,r4=4.0f*range,
        dry=1.0f-wet,gw=wet*0.125f;
    const unsigned bass=frost_bass_on(p[3]);const float gx=bass?frost_onepole(150.0f):0.0f;
    float c=s->c,sn=s->s,ap=s->air_prev,ae=s->air_even,ao=s->air_odd,blp=s->blp;
    (void)p_start;
    if(!buf){for(i=0;i<n;++i)y[i]=x[i];return;}
    for(i=0;i<n;++i){
        const float xi=x[i];float af,v,t,in=xi;
        if(bass)in=frost_bass_split(&blp,xi,gx);
        /* air: the highs the interpolated reads lose, added back before the ring */
        af=ap-xi;
        if(!(cnt&1u)){ae+=af;ao-=af;af=ae;}else{ao+=af;ae-=af;af=ao;}
        ao=(ao-(ao-ae)*0.00358943751f)*0.999908134f;
        ae=(ae-(ae-ao)*0.00358943751f)*0.999908134f;
        ap=xi;
        buf[wr]=frost_pcm16(in+af*wet);
        /* sin(sweep + k) = sin cos k + cos sin k */
        t=en_voice(buf,wr,r1+mod*sn);
        t+=en_voice(buf,wr,r2+mod*(sn*0.540302306f+c*0.841470985f));
        t+=en_voice(buf,wr,r3+mod*(sn*-0.416146837f+c*0.909297427f));
        t+=en_voice(buf,wr,r4+mod*(sn*-0.989992497f+c*0.141120008f));
        y[i]=bass?blp+gw*t+dry*in:gw*t+dry*xi;
        v=c*rc-sn*rs;sn=sn*rc+c*rs;c=v;
        wr=(wr+1u)&EN_MASK;
        if(!(++cnt&63u)){
            const float g=1.5f-0.5f*(c*c+sn*sn);c*=g;sn*=g;
            ae=(ae<1e-15f && ae>-1e-15f)?0.0f:ae;ao=(ao<1e-15f && ao>-1e-15f)?0.0f:ao;
        }
    }
    s->wr=wr;s->c=c;s->s=sn;s->air_prev=ap;s->air_even=ae;s->air_odd=ao;s->count=cnt;
    if(bass)s->blp=blp;
}
FROST_NOINLINE FROST_OVL(ensemble) float frost_ensemble_sample(FrostEnsemble *s,float x,const float *p)
{float y;frost_ensemble_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
