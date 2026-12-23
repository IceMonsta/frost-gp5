#include "lofi.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"

/* The wow starts rising from 0, the flutter falling from its top (a quarter cycle apart). */
void frost_lofi_reset(FrostLofi *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->lfo[1]=1.0f;s->lfo[2]=1.0f;s->lfo[3]=-1.0f;s->rng=0x2545F491u;
 if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Lengths in quarter-rate samples (12,000 Hz), primes. */
#define LF_I1 127u                 /* input diffusers: 10, 21 ms */
#define LF_I2 251u
#define LF_L0 1327u                /* tank lines at SIZE 100: 111, 132, 154, 175 ms */
#define LF_L1 1579u
#define LF_L2 1847u
#define LF_L3 2099u
#define LF_MODX 28u                /* room for the wow and flutter beyond each line's length */
/* One ring, one pointer (as SHIMMER): a word written at step t sits at (base-t); d steps
 * later it is read at (base+d-t). */
#define LB_I1 0u
#define LB_I2 (LB_I1+LF_I1+2u)
#define LB_0 (LB_I2+LF_I2+2u)
#define LB_1 (LB_0+LF_L0+LF_MODX+2u)
#define LB_2 (LB_1+LF_L1+LF_MODX+2u)
#define LB_3 (LB_2+LF_L2+LF_MODX+2u)
#define LB_END (LB_3+LF_L3+LF_MODX+2u)
#define LF_M (FROST_LOFI_WORDS-1u)
typedef char LfTankFits[(LB_END<=FROST_LOFI_WORDS)?1:-1];
#define LF_CLEAR 1024u
#define LF_CLEAR_STEP 4u           /* 32-bit words a sample: 4 x 1,024 x 2 = the ring */
typedef char LfClearCovers[(LF_CLEAR*LF_CLEAR_STEP*2u>=FROST_LOFI_WORDS)?1:-1];
#define LF_WOW 17.4f               /* wow excursion at WEAR 100, samples */
#define LF_FLUT 3.2653f               /* flutter excursion at WEAR 100, samples */
typedef char LfModFits[(18u*6u/5u+4u<LF_MODX-2u)?1:-1];   /* LF_WOW x 1.2 + LF_FLUT, rounded up */
#define LF_WOW_STEP (4.0f*0.43f/FROST_QUARTER_FS)
#define LF_FLUT_STEP (4.0f*4.7f/FROST_QUARTER_FS)
#define LF_WALK 0.000459384333f            /* the wow's random walk: noise low-passed at ~0.9 Hz */
#define LF_WALKG 20.0f
#define LF_OUTG 1.6f               /* the tail about as loud as the guitar at the default knobs */
#define LF_HISS 0.03f              /* hiss at WEAR 100 relative to the tail's level */
#define LF_ENV 0.00919124594f               /* level follower, quarter rate (~18 Hz) */
#define LF_QUIET 1.0e-6f           /* under this the hiss is off (silence stays silence) */
#define LF_DECR 0.56f              /* DECAY: 0.40 .. 0.96 */
#define LF_HPF 70.0f               /* the loop's low cut */
#define LF_DMUL 1.6f               /* the loop's damping sits this far above TONE (the output's low-pass) */
/* QUALITY STD (2026-12-10): the same rate and ring as HQ (switching never cuts the tail), cuts
 * one bit each (tools/shimmer_arm_bench.py --define LF_STD_CUTS=n measures them one by one;
 * ARM emulator, mono block maximum against the full tank's 8,613: C1 about -470, C2 (alone)
 * -138, C3 -874; all three 7,102 mono, 8,087 STEREO):
 *  C1 wow and flutter move two lines, 1 (-wow -flutter) and 3 (-wow +flutter); lines 0 and 2
 *     read whole samples. This pair keeps HQ's pitch wobble and STEREO width (0+3 halved the
 *     width, 1+2 lost the wobble).
 *  C2 symmetric saturation (no even part). Tried: the low cut in two lines instead of four
 *     (or once on the input) saved ~100 more but left low notes ringing 4..8 dB louder.
 *  C3 the LFOs and the wow's random walk once every 16 tank steps (once a 64-sample block),
 *     ramped in between; counted on the tank pointer, so the sample entry matches the block's.
 *     HQ uses it too (9 % less: 8,613 to 7,870 mono).
 * Tried and dropped: the STEREO side held at the tank rate (no interpolation) saved under 50
 * instructions and put the tank's images 25 dB up above 5.5 kHz (grainy). */
#define LF_C1 1u
#define LF_C2 2u
#define LF_C3 4u
#ifndef LF_STD_CUTS
#define LF_STD_CUTS (LF_C1|LF_C2|LF_C3)
#endif
#ifndef LF_HQ_CUTS
#define LF_HQ_CUTS LF_C3
#endif
#define LF_WALK16 0.00732487946f       /* 1 - (1 - LF_WALK)^16: the walk's pole over 16 steps */
#define LF_HPOLE(a) FROST_DR_POLE(a)                  /* a full-rate pole at half rate */
#define LF_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))   /* a full-rate pole at quarter rate */

#ifndef LF_SCALE
#define LF_SCALE 16384.0f          /* +/- 2.0 full scale: the saturator keeps the tank under 0.8 */
#endif
static inline __attribute__((always_inline)) float lf_rd(const int16_t *b,unsigned at){return (float)b[at&LF_M]*(1.0f/LF_SCALE);}
/* Store: truncated toward zero (the tail ends in exact zero) and saturated. */
static inline __attribute__((always_inline)) void lf_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*LF_SCALE);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at&LF_M]=(int16_t)q;}
static inline __attribute__((always_inline)) float lf_ap(int16_t *b,unsigned base,unsigned t,unsigned len,float x,float g)
{float d=lf_rd(b,base+len-t),w=x+g*d;lf_wr(b,base-t,w);return d-g*w;}
/* Read d (fractional) steps back, linear interpolation. */
static inline __attribute__((always_inline)) float lf_rdf(const int16_t *b,unsigned base,unsigned t,float d)
{unsigned i=(unsigned)d;float f=d-(float)i,a=lf_rd(b,base+i-t);return a+f*(lf_rd(b,base+i+1u-t)-a);}
/* Triangle phase bent into a parabolic wave (within 0.6 dB of a sine). */
static inline __attribute__((always_inline)) float lf_tri(float *lfo,float *dir,float step)
{float l=*lfo+*dir*step;if(l>1.0f){l=2.0f-l;*dir=-*dir;}else if(l< -1.0f){l=-2.0f-l;*dir=-*dir;}*lfo=l;return l*(2.0f-(l<0.0f?-l:l));}
static inline __attribute__((always_inline)) float lf_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
static inline __attribute__((always_inline)) unsigned lf_xs(unsigned *r){unsigned x=*r;x^=x<<13;x^=x>>17;x^=x<<5;*r=x;return x;}

/* Knob-derived, once per block. */
typedef struct { float dec,damp,tone,hpc,pre,post,asym,wow,flut,hiss,len[4]; } LfK;
/* The tape saturator: clipped cubic plus a little even part, back to unity for small signals. */
static inline __attribute__((always_inline)) float lf_sat(float v,const LfK *k)
{float s=k->pre*v;if(s>1.0f)s=1.0f;else if(s< -1.0f)s=-1.0f;return k->post*(s*(1.5f-0.5f*s*s)+k->asym*s*s);}
/* One line's loop: DECAY, damping, low cut, saturation, then into its delay. C2: no low cut
 * here (it is on the input) and the symmetric saturator. */
static inline __attribute__((always_inline)) void lf_line(int16_t *b,unsigned base,unsigned t,float v,float *lp,float *hp,const LfK *k,unsigned c2)
{float q;*lp+=k->damp*(v-*lp);v=*lp;*hp+=k->hpc*(v-*hp);v-=*hp;
 if(!c2){lf_wr(b,base-t,lf_sat(v,k));return;}
 q=k->pre*v;if(q>1.0f)q=1.0f;else if(q< -1.0f)q=-1.0f;lf_wr(b,base-t,k->post*q*(1.5f-0.5f*q*q));}

FROST_HOT FROST_NOINLINE FROST_OVL(lofi) void frost_lofi_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostLofi *s=(FrostLofi *)state;FrostDelay *m=s->ring;unsigned i;LfK k;
    const float q=p[0]*0.01f,wear=p[1]*0.01f,mix=p[3]*0.01f,size=0.55f+0.0045f*p[4];
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const unsigned cut=p[6]>0.5f?LF_HQ_CUTS:LF_STD_CUTS;   /* QUALITY: 0 STD, 1 HQ */
    const unsigned c1=cut&LF_C1,c2=cut&LF_C2,c3=(LF_STD_CUTS&LF_HQ_CUTS&LF_C3)?1u:cut&LF_C3;   /* both qualities step the LFOs: the per-step path compiles out */
    const float ain=LF_HPOLE(frost_onepole(3800.0f)),img=LF_HPOLE(frost_onepole(5000.0f)),hhz=LF_QPOLE(frost_onepole(3000.0f));
    (void)p_start;
    k.dec=0.40f+LF_DECR*q*(2.0f-q);                     /* 0.40 .. 0.96, most of the knob long */
    k.tone=LF_QPOLE(frost_onepole(700.0f+35.0f*p[2]));             /* TONE: 700 Hz .. 4.2 kHz */
    k.damp=LF_QPOLE(frost_onepole(LF_DMUL*(700.0f+35.0f*p[2])));
    k.hpc=LF_QPOLE(frost_onepole(LF_HPF));
    k.pre=1.0f+1.4f*wear;k.post=1.0f/(1.5f*k.pre);k.asym=0.06f*wear;
    k.wow=LF_WOW*wear;k.flut=LF_FLUT*wear;
    k.hiss=wear>0.3f?LF_HISS*(wear-0.3f)*(1.0f/0.7f):0.0f;
    k.len[0]=size*(float)LF_L0;k.len[1]=size*(float)LF_L1;k.len[2]=size*(float)LF_L2;k.len[3]=size*(float)LF_L3;
    {const unsigned il0=(unsigned)(k.len[0]+0.5f),il2=(unsigned)(k.len[2]+0.5f);   /* C1: whole-sample reads */
    /* After a reset the ring holds another effect's words: clear it in pieces over the first
     * 1,024 samples (16 blocks, 23 ms), silent wet meanwhile. */
    if(s->clear<LF_CLEAR){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,e;
        if(c>LF_CLEAR)c=LF_CLEAR;
        b=s->clear*LF_CLEAR_STEP;e=c*LF_CLEAR_STEP;
        for(i=b;i<e;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}
        return;
    }
    {int16_t *b=m->line.pcm;FrostDelayRate rt=m->rate;unsigned t=s->n,ph=s->ph,r=s->rng,sq=frost_side_pos;
     float tm=s->to[0],ts=s->to[1],za0=s->za[0],za1=s->za[1],uh=s->uh,ol=s->ol,sl=s->sl,zm=s->zi[0],zs=s->zi[1],sp=s->sp,env=s->env,hz=s->hz,walk=s->walk;
     float lp0=s->lp[0],lp1=s->lp[1],lp2=s->lp[2],lp3=s->lp[3],hp0=s->hp[0],hp1=s->hp[1],hp2=s->hp[2],hp3=s->hp[3];
     float *sd=frost_side,mw=s->mw,mf=s->mf,dmw=s->dmw,dmf=s->dmf;
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,xi=x[i],sv=sp;unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float sw;
            za0+=ain*(u-za0);za1+=ain*(za0-za1);u=za1;   /* anti-alias before the pair mean */
            if(ph){
                float in,w,f,d0,d1,d2,d3,a,bb,c,e,o,os;
                /* wow (wandering) and flutter */
                if(c3){
                    if(!(t&15u)){   /* C3: where the LFOs will be 16 steps on; ramp there */
                        float tw=lf_tri(&s->lfo[0],&s->lfo[1],16.0f*LF_WOW_STEP),tf=lf_tri(&s->lfo[2],&s->lfo[3],16.0f*LF_FLUT_STEP);
                        walk+=LF_WALK16*((float)(int32_t)lf_xs(&r)*(1.0f/2147483648.0f)-walk);
                        tw=0.8f*tw+LF_WALKG*walk;if(tw>1.2f)tw=1.2f;else if(tw< -1.2f)tw=-1.2f;
                        dmw=(tw-mw)*(1.0f/16.0f);dmf=(tf-mf)*(1.0f/16.0f);
                    }
                    mw+=dmw;mf+=dmf;w=k.wow*mw;f=k.flut*mf;
                }
                else{
                    w=lf_tri(&s->lfo[0],&s->lfo[1],LF_WOW_STEP);f=lf_tri(&s->lfo[2],&s->lfo[3],LF_FLUT_STEP);
                    walk+=LF_WALK*((float)(int32_t)lf_xs(&r)*(1.0f/2147483648.0f)-walk);
                    a=0.8f*w+LF_WALKG*walk;if(a>1.2f)a=1.2f;else if(a< -1.2f)a=-1.2f;
                    mw=a;mf=f;w=k.wow*a;f*=k.flut;
                }
                in=lf_ap(b,LB_I1,t,LF_I1,0.5f*(uh+u),0.65f);
                in=lf_ap(b,LB_I2,t,LF_I2,in,-0.60f);
                d3=lf_rdf(b,LB_3,t,k.len[3]-w+f);
                if(c1){d0=lf_rd(b,LB_0+il0-t);d1=lf_rdf(b,LB_1,t,k.len[1]-w-f);d2=lf_rd(b,LB_2+il2-t);}
                else{d0=lf_rdf(b,LB_0,t,k.len[0]+w+f);d1=lf_rdf(b,LB_1,t,k.len[1]-w);d2=lf_rdf(b,LB_2,t,k.len[2]+w-f);}
                /* Hadamard 4x4, scale 0.5 (orthogonal) */
                a=d0+d1;bb=d0-d1;c=d2+d3;e=d2-d3;
                lf_line(b,LB_0,t,k.dec*0.5f*(a+c)+in,&lp0,&hp0,&k,c2);
                lf_line(b,LB_1,t,k.dec*0.5f*(bb+e)-in,&lp1,&hp1,&k,c2);
                lf_line(b,LB_2,t,k.dec*0.5f*(a-c)+in,&lp2,&hp2,&k,c2);
                lf_line(b,LB_3,t,k.dec*0.5f*(bb-e)-in,&lp3,&hp3,&k,c2);
                ++t;
                /* out through TONE (the tape's dark top), mid and side alike */
                tm+=k.tone*(LF_OUTG*0.25f*(bb+e)-tm);o=tm;    /* d0 - d1 + d2 - d3 */
                ts+=k.tone*(LF_OUTG*0.25f*(a-c)-ts);os=ts;    /* d0 + d1 - d2 - d3 */
                /* hiss: filtered noise under the tail's own level, nothing in silence */
                env+=LF_ENV*((o<0.0f?-o:o)-env);
                hz+=hhz*((float)(int32_t)lf_xs(&r)*(1.0f/2147483648.0f)-hz);
                if(env>LF_QUIET)o+=k.hiss*env*hz;
                wet=0.5f*(ol+o);ol=o;sw=0.5f*(sl+os);sl=os;
            }
            else{wet=ol;uh=u;sw=sl;}
            ph^=1u;
            zm+=img*(wet-zm);wet=zm;                      /* the interpolation's images */
            if(st){zs+=img*(sw-zs);sv=zs;}
        }
        wet=frost_dr_out(rt.a,wet,odd);
        y[i]=xi+mix*(wet-xi);
        /* side (STEREO only): linear interpolation to 48 kHz; left + right stays the mono output */
        if(st){float v=odd?0.5f*(sp+sv):sv;sp=sv;sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*v;++sq;}
    }
    if(st){frost_side_pos=sq;frost_side_used=1;}
    /* once a block: filter states too small to hear go to exact zero (a one-pole decaying in
     * float can hold the smallest denormal forever), so silence is silence */
    tm=lf_flush(tm);ts=lf_flush(ts);zm=lf_flush(zm);zs=lf_flush(zs);ol=lf_flush(ol);sl=lf_flush(sl);sp=lf_flush(sp);
    lp0=lf_flush(lp0);lp1=lf_flush(lp1);lp2=lf_flush(lp2);lp3=lf_flush(lp3);hp0=lf_flush(hp0);hp1=lf_flush(hp1);hp2=lf_flush(hp2);hp3=lf_flush(hp3);
    za0=lf_flush(za0);za1=lf_flush(za1);uh=lf_flush(uh);env=lf_flush(env);
    for(i=0;i<3u;++i)rt.a[i]=lf_flush(rt.a[i]);
    m->rate=rt;s->n=t;s->ph=ph;s->rng=r;s->za[0]=za0;s->za[1]=za1;s->uh=uh;s->ol=ol;s->sl=sl;s->zi[0]=zm;s->zi[1]=zs;
    s->to[0]=tm;s->to[1]=ts;s->sp=sp;s->env=env;s->hz=hz;s->walk=walk;
    s->lp[0]=lp0;s->lp[1]=lp1;s->lp[2]=lp2;s->lp[3]=lp3;s->hp[0]=hp0;s->hp[1]=hp1;s->hp[2]=hp2;s->hp[3]=hp3;
    s->mw=mw;s->mf=mf;s->dmw=dmw;s->dmf=dmf;}}
}
FROST_NOINLINE FROST_OVL(lofi) float frost_lofi_sample(FrostLofi *s,float x,const float *p)
{float y;frost_lofi_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
