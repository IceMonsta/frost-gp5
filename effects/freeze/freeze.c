#include "freeze.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/stereo.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define FZ_M (FROST_FREEZE_LEN-1u)
#define FZ_GM (FROST_FREEZE_GRAIN-1u)
#define FZ_GH (FROST_FREEZE_GRAIN/2u)
#define FZ_GQ (FROST_FREEZE_GRAIN/4u)
#define FZ_B_AP1 (2u*FROST_FREEZE_LEN)
#define FZ_B_AP2 (FZ_B_AP1+FROST_FREEZE_AP1)
#define FZ_G 0.65f                      /* allpass coefficient */
#define FZ_FB 0.40f                     /* the cloud: TONE's output back into the first allpass */
#define FZ_SWING 10.0f                  /* the second allpass's delay swings +/- this many samples */
#define FZ_LFO (0.45f/FROST_FS)         /* at 0.45 Hz */
#define FZ_NORM 0.70710678f             /* four grains whose squared windows add up to 2 */
#define FZ_WIDTH 0.6f                   /* STEREO: side level */
#define FZ_STACK 0.8f                   /* STACK: how much of the sounding pad goes into the next one */
#define FZ_MS (1.0f/4800.0f)            /* mean-square followers, 100 ms */
#define FZ_QUIET 1.0e-5f                /* an envelope under this is silent (-100 dB) */
#define FZ_TAIL 32768u                  /* samples the cloud rings on after the grains stop */
#define FZ_CLEAR 1024u                  /* samples to clear the workspace in after a reset */
#define FZ_CLEAR_STEP 9u                /* 32-bit words a sample: 9 x 1,024 covers FROST_FREEZE_WORDS / 2 */
typedef char FzClearCovers[(FZ_CLEAR*FZ_CLEAR_STEP*2u>=FROST_FREEZE_WORDS)?1:-1];

/* HOLD starts as "on", so a preset loaded with HOLD already ON does not freeze silence.
 * The cleared rings are valid (silent), so the first HOLD need not wait for a full ring. */
void frost_freeze_reset(FrostFreeze *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->hold=1u;s->fill=FROST_FREEZE_LEN;s->gain=1.0f;s->rng=1u;
 if(r){r->position=r->valid=0;}}

/* Store: truncated toward zero and saturated (as SHIMMER: +/- 4.0 full scale). */
static inline __attribute__((always_inline)) void fz_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at]=(int16_t)q;}
/* Short allpass on its own small ring (position *a, length len). */
static inline __attribute__((always_inline)) float fz_ap(int16_t *b,unsigned base,unsigned *a,unsigned len,float x)
{unsigned i=*a;float d=frost_unpcm16(b[base+i]),w=x+FZ_G*d;fz_wr(b,base+i,w);*a=i+1u==len?0u:i+1u;return d-FZ_G*w;}
/* The same with a fractional delay (linear interpolation), for the swept one. */
static inline __attribute__((always_inline)) float fz_ap_mod(int16_t *b,unsigned base,unsigned *a,unsigned len,float delay,float x)
{
    unsigned i=*a,n=(unsigned)delay,j=i+len-n,k;float f=delay-(float)n,d,w;
    if(j>=len)j-=len;
    k=j?j-1u:len-1u;                 /* one sample older */
    d=frost_unpcm16(b[base+j]);d+=f*(frost_unpcm16(b[base+k])-d);
    w=x+FZ_G*d;fz_wr(b,base+i,w);*a=i+1u==len?0u:i+1u;
    return d-FZ_G*w;
}

FROST_HOT FROST_NOINLINE FROST_OVL(freeze) void frost_freeze_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostFreeze *s=(FrostFreeze *)state;int16_t *b=s->ring->line.pcm;unsigned i;
    const unsigned hold=p[0]>=0.5f,stack=p[6]>=0.5f;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    /* RISE 10 ms .. 2 s and FALL 20 ms .. 4 s (both a factor 200, exponential over the knob);
     * one-pole follower coefficient 1 / (1 + tau * fs) */
    const float rise_s=0.010f*frost_exp2(p[1]*0.076439f),fall_s=0.020f*frost_exp2(p[2]*0.076439f),
        a_rise=1.0f/(1.0f+rise_s*FROST_FS),a_fall=1.0f/(1.0f+fall_s*FROST_FS),
        a_tone=frost_onepole(800.0f*frost_exp2(p[3]*0.043219f)),   /* 800 Hz .. 16 kHz */
        a_hp=frost_onepole(100.0f),
        level=frost_clampf(p[4]*0.01f,0.0f,1.0f),
        /* the old pad's linear fade when a new one takes over: 3 x RISE, 50 .. 250 ms. Short and
         * bounded, because nothing can be recorded until it has finished. */
        o_rate=1.0f/(frost_clampf(3.0f*rise_s,0.05f,0.25f)*FROST_FS);
    unsigned rec=s->rec,play=s->play,seam=s->seam,oseam=s->oseam,gph=s->gph,a1=s->a1,a2=s->a2,
        last=s->hold,pend=s->pend,fill=s->fill,tail=s->tail,rng=s->rng;
    float env=s->env,oenv=s->oenv,ostep=s->ostep,tone=s->tone,hp=s->hp,side=s->side,lfo=s->lfo,
        ref=s->ref,want=s->want,power=s->power,gain=s->gain,aim=s->aim,fb=s->fb;
    (void)p_start;
    /* After a reset the workspace holds another effect's words: clear it in pieces, dry only. */
    if(s->clear<FZ_CLEAR){
        uint32_t *w=(uint32_t *)(void *)b;unsigned c=s->clear+n,from,to;
        if(c>FZ_CLEAR)c=FZ_CLEAR;
        from=s->clear*FZ_CLEAR_STEP;to=c*FZ_CLEAR_STEP;if(to>FROST_FREEZE_WORDS/2u)to=FROST_FREEZE_WORDS/2u;
        for(i=from;i<to;++i)w[i]=0u;
        s->clear=c;s->hold=hold;
        for(i=0;i<n;++i){y[i]=x[i];if(st)frost_side_write(0.0f);}
        return;
    }
    for(i=0;i<n;++i){
        float xi=x[i],mid=0.0f,wide=0.0f,v,wet;unsigned on;
        if(hold && !last)pend=FROST_FREEZE_WAIT;   /* HOLD ON: capture a moment later, past the pick attack */
        if(!hold)pend=0u;
        last=hold;
        /* record into the other ring, unless the old pad still plays from it */
        if(oenv==0.0f){
            float in=stack?xi+FZ_STACK*fb:xi;
            fz_wr(b,((play^1u)*FROST_FREEZE_LEN)+rec,in);
            ref+=FZ_MS*(in*in-ref);
            if(fill<FROST_FREEZE_LEN)++fill;
        }
        rec=(rec+1u)&FZ_M;
        if(pend && !--pend && fill>=FROST_FREEZE_LEN){
            /* freeze the ring just recorded; a pad still sounding fades out as the old one.
             * Without a full new ring (HOLD pressed again right away) the latest pad simply
             * comes back: the other ring only holds an older capture. */
            if(env>FZ_QUIET){oseam=seam;oenv=env*gain;ostep=oenv*o_rate;}
            play^=1u;seam=rec;env=0.0f;fill=0u;
            want=ref;power=ref;gain=aim=1.0f;
        }
        on=hold && !pend;
        env+=on?a_rise*(1.0f-env):-a_fall*env;
        if(!on && env<FZ_QUIET)env=0.0f;
        if(env>0.0f || oenv>0.0f){
            /* four grains a quarter apart, each from a random place in the frozen ring that
             * never crosses its seam; 0 and 2 read forwards, 1 and 3 backwards. Written out
             * in pairs half a grain apart, which share one window ramp (the pedal's cycles). */
            const int16_t *now=b+play*FROST_FREEZE_LEN;
            const unsigned t0=gph,t1=(gph+FZ_GQ)&FZ_GM,h0=t0&(FZ_GH-1u),h1=t1&(FZ_GH-1u);
            unsigned i0,i1,i2,i3;float u,v0,v1,v2,v3,g[2],o[2]={0.0f,0.0f},raw,old=0.0f;
            if(!(gph&(FZ_GQ-1u))){   /* one grain starts over: its window is zero here */
                rng=rng*1664525u+1013904223u;
                s->start[(0u-gph/FZ_GQ)&3u]=(uint16_t)(rng>>(32u-FROST_FREEZE_SPREAD_BITS));
            }
            /* equal power: each grain's window against the one half a length away */
            u=(float)h0*(1.0f/(float)FZ_GH);if(t0>=FZ_GH)u=1.0f-u;
            v0=u*(1.8284f-0.8284f*u);v2=(1.0f-u)*(1.0f+0.8284f*u);
            u=(float)h1*(1.0f/(float)FZ_GH);if(t1>=FZ_GH)u=1.0f-u;
            v1=u*(1.8284f-0.8284f*u);v3=(1.0f-u)*(1.0f+0.8284f*u);
            i0=s->start[0]+t0;i2=s->start[2]+(t0^FZ_GH);
            i1=s->start[1]+FZ_GM-t1;i3=s->start[3]+FZ_GM-(t1^FZ_GH);
            g[0]=v0*(float)now[(seam+i0)&FZ_M]+v2*(float)now[(seam+i2)&FZ_M];
            g[1]=v1*(float)now[(seam+i1)&FZ_M]+v3*(float)now[(seam+i3)&FZ_M];
            if(oenv>0.0f){   /* the old pad: the same grains on the other ring */
                const int16_t *was=b+(play^1u)*FROST_FREEZE_LEN;
                o[0]=v0*(float)was[(oseam+i0)&FZ_M]+v2*(float)was[(oseam+i2)&FZ_M];
                o[1]=v1*(float)was[(oseam+i1)&FZ_M]+v3*(float)was[(oseam+i3)&FZ_M];
                old=(FZ_NORM/8192.0f)*(o[0]+o[1]);
            }
            raw=(FZ_NORM/8192.0f)*(g[0]+g[1]);
            gph=(gph+1u)&FZ_GM;
            /* even volume: grains add up differently from note to note, so the pad is pulled
             * towards the level of what was captured (at most 6 dB either way) */
            power+=FZ_MS*(raw*raw-power);
            if(!(gph&63u))aim=frost_clampf(__builtin_sqrtf(want/(power+1.0e-9f)),0.5f,2.0f);
            gain+=0.000918787338f*(aim-gain);
            mid=env*gain*raw+oenv*old;
            if(st)wide=(FZ_NORM/8192.0f)*(env*gain*(g[0]-g[1])+oenv*(o[0]-o[1]));
            if(oenv>0.0f){oenv-=ostep;if(oenv<FZ_QUIET)oenv=0.0f;}
            tail=FZ_TAIL;
        }else if(!tail){
            fb=0.0f;y[i]=xi;if(st)frost_side_write(0.0f);continue;   /* no pad: the dry signal only */
        }else if(!--tail){tone=hp=side=0.0f;}
        fb=mid;
        /* the cloud: two allpasses (the second one slowly swept) with TONE's output fed back */
        lfo+=FZ_LFO;if(lfo>=1.0f)lfo-=1.0f;
        v=lfo<0.5f?4.0f*lfo-1.0f:3.0f-4.0f*lfo;           /* triangle -1 .. 1 */
        v*=1.5f-0.5f*v*v;                                 /* rounded off */
        wet=fz_ap(b,FZ_B_AP1,&a1,FROST_FREEZE_AP1,mid+FZ_FB*tone);
        wet=fz_ap_mod(b,FZ_B_AP2,&a2,FROST_FREEZE_AP2,(float)FROST_FREEZE_AP2_DELAY+FZ_SWING*v,wet);
        tone+=a_tone*(wet-tone);
        hp+=a_hp*(tone-hp);                               /* nothing under 100 Hz: room for the guitar */
        y[i]=xi+level*(tone-hp);
        /* side (STEREO only): left + right stays the mono output */
        if(st){side+=a_tone*(wide-side);frost_side_write(level*FZ_WIDTH*side);}
    }
    if(!(tone>-8.0f && tone<8.0f))tone=hp=0.0f;
    s->rec=rec;s->play=play;s->seam=seam;s->oseam=oseam;s->gph=gph;s->a1=a1;s->a2=a2;
    s->hold=last;s->pend=pend;s->fill=fill;s->tail=tail;s->rng=rng;
    s->env=env;s->oenv=oenv;s->ostep=ostep;s->tone=tone;s->hp=hp;s->side=side;s->lfo=lfo;
    s->ref=ref;s->want=want;s->power=power;s->gain=gain;s->aim=aim;s->fb=fb;
}
FROST_HOT FROST_NOINLINE FROST_OVL(freeze) float frost_freeze_sample(FrostFreeze *s,float x,const float *p)
{float y;frost_freeze_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
