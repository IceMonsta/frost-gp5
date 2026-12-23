#include "duckverb.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"
#if FROST_RING_PARTS   /* the pedal: from here to the small module, this is module duckverb_ring (see below) */
#define DUCKVERB_OVL FROST_OVL(duckverb_ring)
#define frost_duckverb_block frost_duckverb_ring_block
#define frost_duckverb_sample frost_duckverb_ring_sample
#else
#define DUCKVERB_OVL FROST_OVL(duckverb)
#endif

/* The LFO starts at 0 rising; the ring is cleared by the block entry. */
void frost_duckverb_reset(FrostDuckverb *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->dir=1.0f;
 if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Lengths in half-rate samples (24,000 Hz), primes. */
#define DV_A1 113u                 /* input allpasses: 5.1, 7.6 ms */
#define DV_A2 181u
#define DV_L0 743u                 /* tank lines: 31, 37, 42, 48 ms */
#define DV_L1 881u
#define DV_L2 1013u
#define DV_L3 1151u
/* One ring, one pointer (as LOFI): a word written at step t sits at (base-t); d steps later it
 * is read at (base+d-t). Each line reserves its longest read plus two words. */
#define DB_A1 0u
#define DB_A2 (DB_A1+DV_A1+2u)
#define DB_0 (DB_A2+DV_A2+2u)
#define DB_1 (DB_0+DV_L0+2u)
#define DB_2 (DB_1+DV_L1+2u)
#define DB_3 (DB_2+DV_L2+2u)
#define DB_END (DB_3+DV_L3+2u)
#define DV_M (FROST_DUCKVERB_WORDS-1u)
typedef char DvTankFits[(DB_END<=FROST_DUCKVERB_WORDS)?1:-1];
#define DV_CLEAR 512u
#define DV_CLEAR_STEP 4u           /* 32-bit words a sample: 4 x 512 x 2 = the ring */
typedef char DvClearCovers[(DV_CLEAR*DV_CLEAR_STEP*2u>=FROST_DUCKVERB_WORDS)?1:-1];
#define DV_MODC 6.0f               /* modulated taps read at length - 6 +/- 5 (as REVERB STD) */
#define DV_MOD 5.0f
#define DV_LFO (4.0f*0.6f/FROST_HALF_FS)   /* triangle step: 0.6 Hz */
#define DV_ATT 0.0082993659f            /* follower attack: 5 ms at 24,000 Hz */
#define DV_REL0 (1.0f/1440.0f)     /* follower release at RELEASE 0: 60 ms (1 / (tau fs), tau fs >= 1,323) */
#define DV_RELX 0.04643856f        /* log2(25) / 100: RELEASE 100 = 25 x 60 ms = 1.5 s */
#define DV_SENS 20.0f              /* full ducking from a dry peak of 0.05 (-26 dBFS) */
#define DV_DEPTH 0.0092f           /* DUCK 100: depth 0.92 (the wet never goes under 0.08) */
#define DV_RT 0.00103810253f           /* 3 log2(10) / (24,000 x 0.4 s): RT60 0.4 s at DECAY 0 */
#define DV_RTX 0.05f               /* RT60 x 2^(5 DECAY/100): 12.8 s at 100 */
#define DV_TONE0 1200.0f           /* TONE: damping 1.2 .. 11.8 kHz */
#define DV_TONEX 0.033f
#define DV_IN 0.25f                /* excitation into each line (REVERB's) */
#ifndef DV_OUTG
#define DV_OUTG 3.0f               /* wet level: the tank is quiet (0.25 in, 0.25 out); the tail ends up about 0.5 x a steady phrase at DECAY 60 */
#endif
#define DV_SCALE 8192.0f           /* +/- 4.0 full scale */

static inline __attribute__((always_inline)) float dv_rd(const int16_t *b,unsigned at){return (float)b[at&DV_M]*(1.0f/DV_SCALE);}
/* Store: truncated toward zero (the tail ends in exact zero) and saturated. */
static inline __attribute__((always_inline)) void dv_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*DV_SCALE);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at&DV_M]=(int16_t)q;}
static inline __attribute__((always_inline)) float dv_ap(int16_t *b,unsigned base,unsigned t,unsigned len,float x,float g)
{float d=dv_rd(b,base+len-t),w=x+g*d;dv_wr(b,base-t,w);return d-g*w;}
/* Read d (fractional) steps back, linear interpolation. */
static inline __attribute__((always_inline)) float dv_rdf(const int16_t *b,unsigned base,unsigned t,float d)
{unsigned i=(unsigned)d;float f=d-(float)i,a=dv_rd(b,base+i-t);return a+f*(dv_rd(b,base+i+1u-t)-a);}
static inline __attribute__((always_inline)) float dv_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}

FROST_HOT FROST_NOINLINE DUCKVERB_OVL void frost_duckverb_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostDuckverb *s=(FrostDuckverb *)state;FrostDelay *m=s->ring;unsigned i;int16_t *words;FrostDelayRate *rate;
    const float mix=p[4]*0.01f,depth=DV_DEPTH*p[2];
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    (void)p_start;
    /* 2026-12-20 (option 2): beside another delay-memory block and with no REVERB, SPACE or SPRING, the chain plays
     * DUCKVERB from the reverb's memory (engine/chain.h frost_ring_bind): its words there, its resampler in its state. */
    if(m){words=m->line.pcm;rate=&m->rate;}
    else if(frost_duckverb_rev){words=frost_duckverb_rev;rate=&s->rate;}
    else{for(i=0;i<n;++i)y[i]=x[i];return;}
    /* After a reset the ring holds another effect's words: clear it in pieces over the first
     * 512 samples (8 blocks, 12 ms), dry only meanwhile. */
    if(s->clear<DV_CLEAR){
        uint32_t *w=(uint32_t *)(void *)words;unsigned c=s->clear+n,b,e;
        if(c>DV_CLEAR)c=DV_CLEAR;
        b=s->clear*DV_CLEAR_STEP;e=c*DV_CLEAR_STEP;
        for(i=b;i<e;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}
        return;
    }
    {const float k=DV_RT*frost_exp2(-DV_RTX*p[0]);   /* per-sample log2 decay of one step */
     const float g0=frost_exp2(-k*(float)DV_L0),g1=frost_exp2(-k*(float)DV_L1),g2=frost_exp2(-k*(float)DV_L2),g3=frost_exp2(-k*(float)DV_L3);
     const float damp=FROST_DR_POLE(frost_onepole(DV_TONE0*frost_exp2(DV_TONEX*p[1])));
     const float rel=DV_REL0*frost_exp2(-DV_RELX*p[3]),hpc=FROST_DR_POLE(frost_onepole(180.0f));
     int16_t *b=words;FrostDelayRate rt=*rate;unsigned t=s->n,sq=frost_side_pos;
     float lfo=s->lfo,dir=s->dir,h0=s->hp[0],h1=s->hp[1],lp0=s->lp[0],lp1=s->lp[1],lp2=s->lp[2],lp3=s->lp[3],env=s->env;
     float *sd=frost_side;
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,sw=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float a=u<0.0f?-u:u,g,in,l,md,d0,d1,d2,d3,f0,f1,f2,f3,c,e;
            /* the duck: peak follower on the dry input, 5 ms up, RELEASE down */
            env+=(a>env?DV_ATT:rel)*(a-env);
            g=env*DV_SENS;if(g>1.0f)g=1.0f;g=DV_OUTG*(1.0f-depth*g);
            /* excitation: two 180 Hz high-pass poles, two allpasses */
            h0+=hpc*(u-h0);in=u-h0;h1+=hpc*(in-h1);in-=h1;
            in=dv_ap(b,DB_A1,t,DV_A1,in,0.6f);
            in=DV_IN*dv_ap(b,DB_A2,t,DV_A2,in,-0.6f);
            /* taps 0 and 2 through the parabolic LFO, opposite signs */
            l=lfo+dir*DV_LFO;if(l>1.0f){l=2.0f-l;dir=-dir;}else if(l< -1.0f){l=-2.0f-l;dir=-dir;}
            lfo=l;md=DV_MOD*l*(1.5f-0.5f*l*l);
            d0=dv_rdf(b,DB_0,t,(float)DV_L0-DV_MODC+md);d1=dv_rd(b,DB_1+DV_L1-t);
            d2=dv_rdf(b,DB_2,t,(float)DV_L2-DV_MODC-md);d3=dv_rd(b,DB_3+DV_L3-t);
            /* TONE damping, line gains, Hadamard 4x4 (scale 0.5, orthogonal) */
            lp0+=damp*(d0-lp0);lp1+=damp*(d1-lp1);lp2+=damp*(d2-lp2);lp3+=damp*(d3-lp3);
            f0=g0*lp0;f1=g1*lp1;f2=g2*lp2;f3=g3*lp3;
            a=f0+f1;d0=f0-f1;c=f2+f3;e=f2-f3;
            dv_wr(b,DB_0-t,0.5f*(a+c)+in);
            dv_wr(b,DB_1-t,0.5f*(d0+e)-in);
            dv_wr(b,DB_2-t,0.5f*(a-c)+in);
            dv_wr(b,DB_3-t,0.5f*(d0-e)-in);
            ++t;
            /* out: mid 0.25 (d0 - d1 + d2 - d3), side 0.25 (d0 + d1 - d2 - d3), both ducked */
            g*=0.25f;
            wet=g*((lp0-lp1)+(lp2-lp3));
            sw=g*((lp0+lp1)-(lp2+lp3));
            /* every 64 steps: filter states too small to hear go to exact zero (a one-pole
             * decaying in float can hold the smallest denormal forever) */
            if(!(t&63u)){
                h0=dv_flush(h0);h1=dv_flush(h1);env=dv_flush(env);
                lp0=dv_flush(lp0);lp1=dv_flush(lp1);lp2=dv_flush(lp2);lp3=dv_flush(lp3);
            }
        }
        wet=frost_dr_out(rt.a,wet,odd);
        y[i]=xi+mix*(wet-xi);
        /* side (STEREO only), the same half-band interpolation on rate.b; left + right stays
         * the mono output */
        if(st){sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*frost_dr_out(rt.b,sw,odd);++sq;}
    }
    if(st){frost_side_pos=sq;frost_side_used=1;}
    *rate=rt;s->n=t;s->lfo=lfo;s->dir=dir;s->hp[0]=h0;s->hp[1]=h1;
    s->lp[0]=lp0;s->lp[1]=lp1;s->lp[2]=lp2;s->lp[3]=lp3;s->env=env;}
}
FROST_NOINLINE DUCKVERB_OVL float frost_duckverb_sample(FrostDuckverb *s,float x,const float *p)
{float y;frost_duckverb_block(s,&x,&y,1u,p,0);return y;}

#undef DUCKVERB_OVL
#undef frost_duckverb_block
#undef frost_duckverb_sample

/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the code above is the part that can
 * play from the reverb's memory (module duckverb_ring), loaded only while the chain puts DUCKVERB there; the small
 * module duckverb below is main's code, text unchanged, so its size stays main's whatever the compiler. Host builds
 * have only the code above (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
FROST_HOT FROST_NOINLINE FROST_OVL(duckverb) void frost_duckverb_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostDuckverb *s=(FrostDuckverb *)state;FrostDelay *m=s->ring;unsigned i;
    const float mix=p[4]*0.01f,depth=DV_DEPTH*p[2];
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    (void)p_start;
    /* After a reset the ring holds another effect's words: clear it in pieces over the first
     * 512 samples (8 blocks, 12 ms), dry only meanwhile. */
    if(s->clear<DV_CLEAR){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,e;
        if(c>DV_CLEAR)c=DV_CLEAR;
        b=s->clear*DV_CLEAR_STEP;e=c*DV_CLEAR_STEP;
        for(i=b;i<e;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}
        return;
    }
    {const float k=DV_RT*frost_exp2(-DV_RTX*p[0]);   /* per-sample log2 decay of one step */
     const float g0=frost_exp2(-k*(float)DV_L0),g1=frost_exp2(-k*(float)DV_L1),g2=frost_exp2(-k*(float)DV_L2),g3=frost_exp2(-k*(float)DV_L3);
     const float damp=FROST_DR_POLE(frost_onepole(DV_TONE0*frost_exp2(DV_TONEX*p[1])));
     const float rel=DV_REL0*frost_exp2(-DV_RELX*p[3]),hpc=FROST_DR_POLE(frost_onepole(180.0f));
     int16_t *b=m->line.pcm;FrostDelayRate rt=m->rate;unsigned t=s->n,sq=frost_side_pos;
     float lfo=s->lfo,dir=s->dir,h0=s->hp[0],h1=s->hp[1],lp0=s->lp[0],lp1=s->lp[1],lp2=s->lp[2],lp3=s->lp[3],env=s->env;
     float *sd=frost_side;
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,sw=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float a=u<0.0f?-u:u,g,in,l,md,d0,d1,d2,d3,f0,f1,f2,f3,c,e;
            /* the duck: peak follower on the dry input, 5 ms up, RELEASE down */
            env+=(a>env?DV_ATT:rel)*(a-env);
            g=env*DV_SENS;if(g>1.0f)g=1.0f;g=DV_OUTG*(1.0f-depth*g);
            /* excitation: two 180 Hz high-pass poles, two allpasses */
            h0+=hpc*(u-h0);in=u-h0;h1+=hpc*(in-h1);in-=h1;
            in=dv_ap(b,DB_A1,t,DV_A1,in,0.6f);
            in=DV_IN*dv_ap(b,DB_A2,t,DV_A2,in,-0.6f);
            /* taps 0 and 2 through the parabolic LFO, opposite signs */
            l=lfo+dir*DV_LFO;if(l>1.0f){l=2.0f-l;dir=-dir;}else if(l< -1.0f){l=-2.0f-l;dir=-dir;}
            lfo=l;md=DV_MOD*l*(1.5f-0.5f*l*l);
            d0=dv_rdf(b,DB_0,t,(float)DV_L0-DV_MODC+md);d1=dv_rd(b,DB_1+DV_L1-t);
            d2=dv_rdf(b,DB_2,t,(float)DV_L2-DV_MODC-md);d3=dv_rd(b,DB_3+DV_L3-t);
            /* TONE damping, line gains, Hadamard 4x4 (scale 0.5, orthogonal) */
            lp0+=damp*(d0-lp0);lp1+=damp*(d1-lp1);lp2+=damp*(d2-lp2);lp3+=damp*(d3-lp3);
            f0=g0*lp0;f1=g1*lp1;f2=g2*lp2;f3=g3*lp3;
            a=f0+f1;d0=f0-f1;c=f2+f3;e=f2-f3;
            dv_wr(b,DB_0-t,0.5f*(a+c)+in);
            dv_wr(b,DB_1-t,0.5f*(d0+e)-in);
            dv_wr(b,DB_2-t,0.5f*(a-c)+in);
            dv_wr(b,DB_3-t,0.5f*(d0-e)-in);
            ++t;
            /* out: mid 0.25 (d0 - d1 + d2 - d3), side 0.25 (d0 + d1 - d2 - d3), both ducked */
            g*=0.25f;
            wet=g*((lp0-lp1)+(lp2-lp3));
            sw=g*((lp0+lp1)-(lp2+lp3));
            /* every 64 steps: filter states too small to hear go to exact zero (a one-pole
             * decaying in float can hold the smallest denormal forever) */
            if(!(t&63u)){
                h0=dv_flush(h0);h1=dv_flush(h1);env=dv_flush(env);
                lp0=dv_flush(lp0);lp1=dv_flush(lp1);lp2=dv_flush(lp2);lp3=dv_flush(lp3);
            }
        }
        wet=frost_dr_out(rt.a,wet,odd);
        y[i]=xi+mix*(wet-xi);
        /* side (STEREO only), the same half-band interpolation on rate.b; left + right stays
         * the mono output */
        if(st){sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*frost_dr_out(rt.b,sw,odd);++sq;}
    }
    if(st){frost_side_pos=sq;frost_side_used=1;}
    m->rate=rt;s->n=t;s->lfo=lfo;s->dir=dir;s->hp[0]=h0;s->hp[1]=h1;
    s->lp[0]=lp0;s->lp[1]=lp1;s->lp[2]=lp2;s->lp[3]=lp3;s->env=env;}
}
FROST_NOINLINE FROST_OVL(duckverb) float frost_duckverb_sample(FrostDuckverb *s,float x,const float *p)
{float y;frost_duckverb_block(s,&x,&y,1u,p,0);return y;}

#endif
#include "../../engine/overlay_far_off.h"
