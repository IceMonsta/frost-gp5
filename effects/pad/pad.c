/* PAD: FREEZE's pad at half rate, with AUTO and SWEEP, for the Frost GP-5 (see pad.h). */
#include "pad.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/stereo.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define SPD_FS (0.5f*FROST_FS)            /* the core rate */
#define SPD_M (FROST_PAD_LEN-1u)
#define SPD_GM (FROST_PAD_GRAIN-1u)
#define SPD_GH (FROST_PAD_GRAIN/2u)
#define SPD_GQ (FROST_PAD_GRAIN/4u)
#define SPD_B_AP1 (2u*FROST_PAD_LEN)
#define SPD_B_AP2 (SPD_B_AP1+FROST_PAD_AP1)
#define SPD_G 0.65f                       /* allpass coefficient */
#define SPD_FB 0.40f                      /* the cloud: TONE's output back into the first allpass */
#define SPD_SWING 5.0f                    /* the second allpass swings +/- this many core samples */
#define SPD_LFO (0.45f/FROST_HALF_FS)          /* at 0.45 Hz */
#define SPD_NORM 0.70710678f              /* four grains whose squared windows add up to 2 */
#define SPD_WIDTH 0.6f                    /* STEREO: side level */
#define SPD_STACK 0.8f                    /* STACK: how much of the sounding pad goes into the next one */
#define SPD_MS (1.0f/2400.0f)             /* mean-square followers, 100 ms */
#define SPD_QUIET 1.0e-5f                 /* an envelope under this is silent (-100 dB) */
#define SPD_TAIL 16384u                   /* core samples the cloud rings on after the grains stop */
#define SPD_ATT (1.0f/(1.0f+0.001f*FROST_HALF_FS))   /* AUTO: fast follower, 1 ms up */
#define SPD_REL (1.0f/(1.0f+0.020f*FROST_HALF_FS))   /* 20 ms down */
#define SPD_SLOW (1.0f/(1.0f+0.200f*FROST_HALF_FS))  /* slow follower, 200 ms */
#define SPD_GATE 0.01f                    /* an attack must also beat this (-40 dB) */
#define SPD_SW_TOP 0.785398163f               /* SWEEP: 2 pi 3 kHz / 24,000, the top of the sweep */
#define SPD_CLEAR 1024u                   /* output samples to clear the workspace in after a reset */
#define SPD_CLEAR_STEP 9u                 /* 32-bit words a sample: 9 x 1,024 covers FROST_PAD_WORDS / 2 */
typedef char SpdClearCovers[(SPD_CLEAR*SPD_CLEAR_STEP*2u>=FROST_PAD_WORDS)?1:-1];

/* HOLD starts as "on", so a preset loaded with HOLD (or AUTO) already ON does not freeze silence.
 * Cold, at the tail of dsp-data flash (resident DSP flash is nearly full). */
FROST_XCODE_TAIL_APPEND FROST_COLD void frost_pad_reset(FrostPad *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->hold=1u;s->fill=FROST_PAD_LEN;s->gain=1.0f;s->rng=1u;s->armed=1u;
 if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Store: truncated toward zero and saturated (+/- 4.0 full scale, as FREEZE). */
static inline __attribute__((always_inline)) void spd_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at]=(int16_t)q;}
static inline __attribute__((always_inline)) float spd_ap(int16_t *b,unsigned base,unsigned *a,unsigned len,float x)
{unsigned i=*a;float d=frost_unpcm16(b[base+i]),w=x+SPD_G*d;spd_wr(b,base+i,w);*a=i+1u==len?0u:i+1u;return d-SPD_G*w;}
static inline __attribute__((always_inline)) float spd_ap_mod(int16_t *b,unsigned base,unsigned *a,unsigned len,float delay,float x)
{
    unsigned i=*a,n=(unsigned)delay,j=i+len-n,k;float f=delay-(float)n,d,w;
    if(j>=len)j-=len;
    k=j?j-1u:len-1u;
    d=frost_unpcm16(b[base+j]);d+=f*(frost_unpcm16(b[base+k])-d);
    w=x+SPD_G*d;spd_wr(b,base+i,w);*a=i+1u==len?0u:i+1u;
    return d-SPD_G*w;
}

FROST_HOT FROST_NOINLINE FROST_OVL(pad) void frost_pad_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostPad *s=(FrostPad *)state;FrostDelay *m=s->ring;int16_t *b=m->line.pcm;unsigned i;
    const unsigned hold=p[0]>=0.5f,stack=p[6]>=0.5f,autoon=p[7]>=0.5f,he=hold|autoon;
    const unsigned st=frost_side_on();
    /* at the core rate: RISE 10 ms .. 2 s, FALL 20 ms .. 4 s; one-pole 1 / (1 + tau * fs) */
    const float rise_s=0.010f*frost_exp2(p[1]*0.076439f),fall_s=0.020f*frost_exp2(p[2]*0.076439f),
        a_rise=1.0f/(1.0f+rise_s*SPD_FS),a_fall=1.0f/(1.0f+fall_s*SPD_FS),
        a_tone=frost_onepole(1600.0f*frost_exp2(p[3]*0.043219f)),   /* 800 Hz .. 16 kHz at half rate (the doubled frequency) */
        a_hp=frost_onepole(200.0f),                                  /* 100 Hz at half rate */
        level=frost_clampf(p[4]*0.01f,0.0f,1.0f),
        o_rate=1.0f/(frost_clampf(3.0f*rise_s,0.05f,0.25f)*SPD_FS),
        /* SWEEP: the coefficient from SPD_SW_TOP down to 2^-(5 SWEEP) of it along a cube of the LFO (close to
         * exponential over five octaves); damping 1.3 .. 0.4 */
        sweep=frost_clampf(p[8]*0.01f,0.0f,1.0f),
        sw_lo=SPD_SW_TOP*frost_exp2(-5.0f*sweep),sw_span=SPD_SW_TOP-sw_lo,sw_q=1.3f-0.9f*sweep,
        sw_inc=sweep>0.0f?(0.05f/FROST_HALF_FS)*frost_exp2(frost_clampf(p[9],0.0f,100.0f)*0.0664386f):0.0f;   /* 0.05 .. 5 Hz */
    unsigned rec=s->rec,play=s->play,seam=s->seam,oseam=s->oseam,gph=s->gph,a1=s->a1,a2=s->a2,
        last=s->hold,pend=s->pend,fill=s->fill,tail=s->tail,rng=s->rng,armed=s->armed;
    float env=s->env,oenv=s->oenv,ostep=s->ostep,tone=s->tone,hp=s->hp,side=s->side,lfo=s->lfo,
        ref=s->ref,want=s->want,power=s->power,gain=s->gain,aim=s->aim,fb=s->fb,
        fast=s->fast,slow=s->slow,slp=s->slp,sbp=s->sbp,slfo=s->slfo;
    (void)p_start;
    if(s->clear<SPD_CLEAR){   /* after a reset: clear the workspace in pieces, dry only (per sample, so block == sample) */
        uint32_t *w=(uint32_t *)(void *)b;unsigned k=SPD_CLEAR-s->clear,from,to;
        if(k>n)k=n;
        from=s->clear*SPD_CLEAR_STEP;to=(s->clear+k)*SPD_CLEAR_STEP;if(to>FROST_PAD_WORDS/2u)to=FROST_PAD_WORDS/2u;
        for(i=from;i<to;++i)w[i]=0u;
        s->clear+=k;s->hold=he;
        for(i=0;i<k;++i){y[i]=x[i];if(st)frost_side_write(0.0f);}
        if(k==n)return;
        x+=k;y+=k;n-=k;
    }
    for(i=0;i<n;++i){
        const float xi=x[i];float u=0.0f,out=0.0f,wide=0.0f;
        const unsigned odd=frost_dr_in(&m->rate,xi,&u);
        if(odd){   /* one core sample, input u */
            float mid=0.0f,v,wet,cw=0.0f;unsigned on;
            if(he && !last)pend=FROST_PAD_WAIT;
            if(!he)pend=0u;
            last=he;
            if(autoon){   /* a new pick attack captures again, unless HOLD keeps the pad */
                const float a=__builtin_fabsf(u);
                fast+=(a>fast?SPD_ATT:SPD_REL)*(a-fast);slow+=SPD_SLOW*(a-slow);
                if(!armed)armed=fast<=1.25f*slow;
                else if(fast>2.0f*slow+SPD_GATE && !hold && !pend && fill+FROST_PAD_WAIT>=FROST_PAD_LEN){pend=FROST_PAD_WAIT;armed=0u;}
            }
            if(oenv==0.0f){   /* record into the other ring, unless the old pad still plays from it */
                float in=stack?u+SPD_STACK*fb:u;
                spd_wr(b,((play^1u)*FROST_PAD_LEN)+rec,in);
                ref+=SPD_MS*(in*in-ref);
                if(fill<FROST_PAD_LEN)++fill;
            }
            rec=(rec+1u)&SPD_M;
            if(pend && !--pend && fill>=FROST_PAD_LEN){
                if(env>SPD_QUIET){oseam=seam;oenv=env*gain;ostep=oenv*o_rate;}
                play^=1u;seam=rec;env=0.0f;fill=0u;
                want=ref;power=ref;gain=aim=1.0f;
            }
            on=he && (autoon || !pend);   /* AUTO keeps the pad sounding while the next capture waits */
            env+=on?a_rise*(1.0f-env):-a_fall*env;
            if(!on && env<SPD_QUIET)env=0.0f;
            if(env>0.0f || oenv>0.0f){   /* FREEZE's four grains */
                const int16_t *now=b+play*FROST_PAD_LEN;
                const unsigned t0=gph,t1=(gph+SPD_GQ)&SPD_GM,h0=t0&(SPD_GH-1u),h1=t1&(SPD_GH-1u);
                unsigned i0,i1,i2,i3;float uu,v0,v1,v2,v3,g[2],o[2]={0.0f,0.0f},raw,old=0.0f;
                if(!(gph&(SPD_GQ-1u))){
                    rng=rng*1664525u+1013904223u;
                    s->start[(0u-gph/SPD_GQ)&3u]=(uint16_t)(rng>>(32u-FROST_PAD_SPREAD_BITS));
                }
                uu=(float)h0*(1.0f/(float)SPD_GH);if(t0>=SPD_GH)uu=1.0f-uu;
                v0=uu*(1.8284f-0.8284f*uu);v2=(1.0f-uu)*(1.0f+0.8284f*uu);
                uu=(float)h1*(1.0f/(float)SPD_GH);if(t1>=SPD_GH)uu=1.0f-uu;
                v1=uu*(1.8284f-0.8284f*uu);v3=(1.0f-uu)*(1.0f+0.8284f*uu);
                i0=s->start[0]+t0;i2=s->start[2]+(t0^SPD_GH);
                i1=s->start[1]+SPD_GM-t1;i3=s->start[3]+SPD_GM-(t1^SPD_GH);
                g[0]=v0*(float)now[(seam+i0)&SPD_M]+v2*(float)now[(seam+i2)&SPD_M];
                g[1]=v1*(float)now[(seam+i1)&SPD_M]+v3*(float)now[(seam+i3)&SPD_M];
                if(oenv>0.0f){
                    const int16_t *was=b+(play^1u)*FROST_PAD_LEN;
                    o[0]=v0*(float)was[(oseam+i0)&SPD_M]+v2*(float)was[(oseam+i2)&SPD_M];
                    o[1]=v1*(float)was[(oseam+i1)&SPD_M]+v3*(float)was[(oseam+i3)&SPD_M];
                    old=(SPD_NORM/8192.0f)*(o[0]+o[1]);
                }
                raw=(SPD_NORM/8192.0f)*(g[0]+g[1]);
                gph=(gph+1u)&SPD_GM;
                power+=SPD_MS*(raw*raw-power);
                if(!(gph&63u))aim=frost_clampf(__builtin_sqrtf(want/(power+1.0e-9f)),0.5f,2.0f);
                gain+=0.0018376494f*(aim-gain);
                mid=env*gain*raw+oenv*old;
                if(st)cw=(SPD_NORM/8192.0f)*(env*gain*(g[0]-g[1])+oenv*(o[0]-o[1]));
                if(oenv>0.0f){oenv-=ostep;if(oenv<SPD_QUIET)oenv=0.0f;}
                tail=SPD_TAIL;
            }else if(!tail){fb=0.0f;goto core_done;}   /* no pad: nothing to add */
            else if(!--tail){tone=hp=side=slp=sbp=0.0f;}
            fb=mid;
            lfo+=SPD_LFO;if(lfo>=1.0f)lfo-=1.0f;
            v=lfo<0.5f?4.0f*lfo-1.0f:3.0f-4.0f*lfo;
            v*=1.5f-0.5f*v*v;
            wet=spd_ap(b,SPD_B_AP1,&a1,FROST_PAD_AP1,mid+SPD_FB*tone);
            wet=spd_ap_mod(b,SPD_B_AP2,&a2,FROST_PAD_AP2,(float)FROST_PAD_AP2_DELAY+SPD_SWING*v,wet);
            tone+=a_tone*(wet-tone);
            wet=tone;
            if(sw_inc>0.0f){   /* SWEEP: the resonant low-pass on the LFO */
                float t,f;
                slfo+=sw_inc;if(slfo>=1.0f)slfo-=1.0f;
                t=slfo<0.5f?2.0f*slfo:2.0f-2.0f*slfo;
                f=sw_lo+sw_span*t*t*t;
                sbp+=f*(wet-slp-sw_q*sbp);slp+=f*sbp;wet=slp;
            }
            hp+=a_hp*(wet-hp);
            out=level*(wet-hp);
            if(st){side+=a_tone*(cw-side);wide=level*SPD_WIDTH*side;}
        }
        core_done:
        y[i]=xi+frost_dr_out(m->rate.a,out,odd);
        if(st)frost_side_write(frost_dr_out(m->rate.b,wide,odd));
    }
    if(!(tone>-8.0f && tone<8.0f))tone=hp=0.0f;
    if(!(slp>-8.0f && slp<8.0f))slp=sbp=0.0f;
    s->rec=rec;s->play=play;s->seam=seam;s->oseam=oseam;s->gph=gph;s->a1=a1;s->a2=a2;
    s->hold=last;s->pend=pend;s->fill=fill;s->tail=tail;s->rng=rng;s->armed=armed;
    s->env=env;s->oenv=oenv;s->ostep=ostep;s->tone=tone;s->hp=hp;s->side=side;s->lfo=lfo;
    s->ref=ref;s->want=want;s->power=power;s->gain=gain;s->aim=aim;s->fb=fb;
    s->fast=fast;s->slow=slow;s->slp=slp;s->sbp=sbp;s->slfo=slfo;
}
FROST_HOT FROST_NOINLINE FROST_OVL(pad) float frost_pad_sample(FrostPad *s,float x,const float *p)
{float y;frost_pad_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
