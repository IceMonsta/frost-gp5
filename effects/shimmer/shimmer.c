#include "shimmer.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"

/* The two LFOs start a quarter cycle apart (one rising from 0, one falling from the top). */
void frost_shimmer_reset(FrostShimmer *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->dir=1.0f;s->lfo2=1.0f;s->dir2=-1.0f;s->jit[0]=0x9E3779B9u;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Tank line lengths in quarter-rate samples (12,000 Hz): Dattorro's tank figures (29,761 Hz)
 * scaled a little short so the plate stays tight, each moved to a nearby prime; the two
 * input diffusers are long (22 and 39 ms), so the attack swells instead of slapping. */
#define SH_I1 241u                 /* input diffusers */
#define SH_I2 431u
#define SH_MA 211u                 /* first tank allpasses, +/- SH_EXC samples */
#define SH_MB 283u
#define SH_EXC 6u                  /* 0.5 ms: about 5 cents of detune at the LFO's steepest */
/* CLOUD: the first tank allpasses swing further, SH_CEX0 + SH_CEXK * SHIMMER (8..24 samples, 0.7..2.2 ms):
 * the tail drifts and smears instead of ringing (reserved in their lines, so B_END grows 36 words). */
#define SH_CEX0 8u
#define SH_CEXK 16u
#define SH_CEXM (SH_CEX0+SH_CEXK)
#define SH_DA1 1567u
#define SH_AA 577u                 /* second tank allpasses */
#define SH_DA2 1321u
#define SH_DB1 1471u
#define SH_AB 853u
#define SH_DB2 1123u
/* Two rings of 8,192 words with their own pointers: the tank (quarter rate, t) in the first,
 * the pitch buffer (half rate, t2) in the second. Each tank line reserves its longest read
 * plus two words. */
#define B_I1 0u
#define B_I2 (B_I1+SH_I1+2u)
#define B_MA (B_I2+SH_I2+2u)
#define B_DA1 (B_MA+SH_MA+SH_CEXM+2u)
#define B_AA (B_DA1+SH_DA1+2u)
#define B_DA2 (B_AA+SH_AA+SH_EXC+2u)
#define B_MB (B_DA2+SH_DA2+2u)
#define B_DB1 (B_MB+SH_MB+SH_CEXM+2u)
#define B_AB (B_DB1+SH_DB1+2u)
#define B_DB2 (B_AB+SH_AB+SH_EXC+2u)
#define B_END (B_DB2+SH_DB2+2u)
/* The octave's diffusers (half-rate samples, primes): two on the octave itself (the second
 * swept by the 0.51 Hz LFO, +/- SH_DEXC), two more on its STEREO side. They have a ring of
 * their own (2,048 words, pointer t2) after the two 8,192-word rings, so the pitch buffer
 * has the whole second ring: grains of up to 8,192 half-rate samples. */
#define SH_D1 293u
#define SH_D2 467u
#define SH_DEXC 16u                /* 0.7 ms: the octave barely chorused (about 5 cents) */
#define SH_S1 331u
#define SH_S2 409u
#define H_P 0u
#define D_M 2047u
#define D_1 0u
#define D_2 (D_1+SH_D1+2u)
#define D_S1 (D_2+SH_D2+SH_DEXC+2u)
#define D_S2 (D_S1+SH_S1+2u)
#define D_END (D_S2+SH_S2+2u)
#define SH_RING (FROST_SHIMMER_WORDS/2u)
#define D_OFF FROST_SHIMMER_WORDS
#define SH_WORDS (D_OFF+D_M+1u)                 /* int16 words used, cleared after a reset */
#define SH_GRAIN_HQ 8192u                       /* QUALITY HQ: 372 ms grains (STD: 186 ms) */
/* STD grain restart jitter: 0..1023 half-rate samples (0..46 ms), the LCG's top 10 bits. HQ's
 * grains already span the whole pitch ring, so they have none. */
#ifndef SH_JITS
#define SH_JITS 22u
#endif
typedef char ShimJitFits[(FROST_SHIMMER_GRAIN+(0xFFFFFFFFu>>SH_JITS)<SH_RING)?1:-1];
typedef char ShimTankFits[(B_END<=SH_RING)?1:-1];
typedef char ShimPitchFits[(SH_GRAIN_HQ<=SH_RING)?1:-1];
typedef char ShimDiffFits[(D_END<=D_M+1u)?1:-1];
typedef char ShimWordsFit[(SH_WORDS<=FROST_DELAY_WORDS)?1:-1];
typedef char ShimClearCovers[(1024u*11u*2u)>=SH_WORDS?1:-1];
#define SH_M (SH_RING-1u)
/* Voicing (Valhalla-like balance on the same dry take): the plain reverb is the body, the
 * octave climbs inside it. SHIMMER 100: tank output down to 75 %, octave feed 0.55, tank
 * gives 3 % back, a direct octave halo of only 0.2 (the octave is heard through the tank,
 * not raw in front of it). Filters: input anti-alias 4 kHz (half rate), octave pre-filter
 * 4.5 kHz, octave back into the tank under 3.2 kHz, octave heard under 3..9 kHz (TONE), the
 * tank's output two poles under 4.5 kHz. */
#define SH_TKO 0.25f
#ifndef SH_TAPG
#define SH_TAPG 0.36f    /* per output tap: the tail as loud as with the old two taps of 0.6 */
#endif
#define SH_AIR 0.2f
#define SH_FB 0.55f
#define SH_DCOMP 0.03f
#define SH_AIN 4000.0f
#define SH_PRE 4500.0f
#define SH_HIT 3200.0f
#define SH_HIA0 3000.0f
#define SH_HIA1 60.0f
#define SH_IMG 4500.0f   /* the tank's interpolation images (12,000 Hz - f): */
#define SH_IMGN 2u       /* two poles there */
#ifndef SH_DCF
#define SH_DCF 40.0f     /* the tank input's low cut */
#endif
#define SH_HPOLE(a) FROST_DR_POLE(a)                  /* a full-rate pole over two samples */
#define SH_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))   /* a full-rate pole over four samples */
#define SH_LFO1_STEP (4.0f*0.73f/FROST_QUARTER_FS)  /* 0.73 and 0.51 Hz */
#define SH_LFO2_STEP (4.0f*0.51f/FROST_QUARTER_FS)

/* One ring, one pointer: a word written at step t sits at (base-t); d steps later it is
 * read at (base+d-t). The rings were cleared after the reset, so no validity check. */
static inline __attribute__((always_inline)) float sh_rdm(const int16_t *b,unsigned base,unsigned t,unsigned d,unsigned msk)
{return frost_unpcm16(b[(base+d-t)&msk]);}
#define sh_rd(b,base,t,d) sh_rdm(b,base,t,d,SH_M)
/* Store: truncated toward zero (lets the tail decay to exact zero), then saturated in the
 * integer unit (one SSAT on the pedal); cheaper than frost_pcm16's rounding. */
static inline __attribute__((always_inline)) void sh_wrm(int16_t *b,unsigned base,unsigned t,float v,unsigned msk)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[(base-t)&msk]=(int16_t)q;}
#define sh_wr(b,base,t,v) sh_wrm(b,base,t,v,SH_M)
static inline __attribute__((always_inline)) float sh_apm(int16_t *b,unsigned base,unsigned t,unsigned len,float x,float g,unsigned msk)
{float d=sh_rdm(b,base,t,len,msk),w=x+g*d;sh_wrm(b,base,t,w,msk);return d-g*w;}
#define sh_ap(b,base,t,len,x,g) sh_apm(b,base,t,len,x,g,SH_M)
/* Allpass read at a fractional length (linear interpolation): the tank's slow movement. */
static inline __attribute__((always_inline)) float sh_ap_modm(int16_t *b,unsigned base,unsigned t,float len,float x,float g,unsigned msk)
{
    unsigned i=(unsigned)len,read=base+i-t;
    float f=len-(float)i,d0=frost_unpcm16(b[read&msk]),
          d=d0+f*(frost_unpcm16(b[(read+1u)&msk])-d0),w=x+g*d;
    sh_wrm(b,base,t,w,msk);
    return d-g*w;
}
#define sh_ap_mod(b,base,t,len,x,g) sh_ap_modm(b,base,t,len,x,g,SH_M)
/* Triangle phase, +/-1, bent into a parabolic wave (within 0.6 dB of a sine): its slope, the
 * delay's pitch offset, glides through zero instead of holding one detune for half a cycle
 * (a held detune piles up pass after pass in the loop and beats against the dry). */
static inline __attribute__((always_inline)) float sh_par(float l){return l*(2.0f-__builtin_fabsf(l));}
static inline __attribute__((always_inline)) float sh_tri(float *lfo,float *dir,float step)
{float l=*lfo+*dir*step;if(l>1.0f){l=2.0f-l;*dir=-*dir;}else if(l< -1.0f){l=-2.0f-l;*dir=-*dir;}*lfo=l;return sh_par(l);}

/* Knob-derived, once per block. */
/* Output taps, after Dattorro's (7 per channel over both branches, signs mixed), moved late:
 * SH_NTAP per channel (4: +DB1 -AB +DB2 -DA1 on the left, +DA1 -AA +DA2 -DB1 on the right; 7
 * adds +DB1 -AA -DA2 and +DA1 -AB -DB2), positions as fractions of each line (see the block).
 * No tap of one channel sits near an opposite-signed tap of the other on the same line, so
 * left + right (the mono output) does not cancel. Four give the tail about the density of
 * seven (the grain jitter does most of it) for 725 fewer instructions a block. */
#ifndef SH_NTAP
#define SH_NTAP 4
#endif
typedef struct { float dec,sh,air,tko,damp,ain,lo,hit,hia,pre,img,dc,exc,gi1,gi2; unsigned la1,la2,lb1,lb2,tp[14]; } ShimK;
static inline __attribute__((always_inline)) float sh_tap(const int16_t *b,unsigned bd,unsigned t){return frost_unpcm16(b[(bd-t)&SH_M]);}
/* One quarter-rate tank step. u: the dry input, up: the octave for the tank (already scaled).
 * z: input band limit, the two damping low-passes. *pn: the branch ends, for the pitch buffer. */
static inline __attribute__((always_inline)) float shimmer_tank(int16_t *b,float *z,float *lfo,unsigned t,float u,float up,const ShimK *k,float *pn,float *ps)
{
    float l1,l2,in,da2,db2,fa,fb,va,vb,a1,b1;
    l1=sh_tri(&lfo[0],&lfo[1],SH_LFO1_STEP);l2=sh_tri(&lfo[2],&lfo[3],SH_LFO2_STEP);
    /* input: band-limited dry, low-cut at SH_DCF (no DC or rumble into the loop: the
     * output taps' signs do not cancel it), through two diffusers */
    u-=frost_lp(&z[3],u,k->dc);
    in=sh_ap(b,B_I1,t,SH_I1,u,k->gi1);
    in=sh_ap(b,B_I2,t,SH_I2,in,k->gi2);
    /* each branch is fed by the other's last delay, plus the octave */
    da2=sh_rd(b,B_DA2,t,k->la2);db2=sh_rd(b,B_DB2,t,k->lb2);*pn=da2+db2;
    fa=in+up+k->dec*db2;
    fb=in+up+k->dec*da2;
    va=sh_ap_mod(b,B_MA,t,(float)SH_MA+k->exc*l1,fa,-0.65f);
    vb=sh_ap_mod(b,B_MB,t,(float)SH_MB+k->exc*l2,fb,-0.65f);
    sh_wr(b,B_DA1,t,va);sh_wr(b,B_DB1,t,vb);
    va=k->dec*frost_lp(&z[1],sh_rd(b,B_DA1,t,k->la1),k->damp);
    vb=k->dec*frost_lp(&z[2],sh_rd(b,B_DB1,t,k->lb1),k->damp);
    va=sh_ap(b,B_AA,t,SH_AA,va,0.5f);vb=sh_ap(b,B_AB,t,SH_AB,vb,0.5f);
    sh_wr(b,B_DA2,t,va);
    sh_wr(b,B_DB2,t,vb);
    /* output: late taps over both branches (the pad blooms rather than slaps). Mid: all
     * four; side: branch A minus branch B, so left = A, right = B and left + right is the
     * mono mix exactly. tko: how much of the plain (untransposed) tank is heard. */
    a1=sh_tap(b,k->tp[0],t)-sh_tap(b,k->tp[1],t)+sh_tap(b,k->tp[2],t)-sh_tap(b,k->tp[3],t);
    b1=sh_tap(b,k->tp[7],t)-sh_tap(b,k->tp[8],t)+sh_tap(b,k->tp[9],t)-sh_tap(b,k->tp[10],t);
#if SH_NTAP>4
    a1+=sh_tap(b,k->tp[4],t)-sh_tap(b,k->tp[5],t)-sh_tap(b,k->tp[6],t);
    b1+=sh_tap(b,k->tp[11],t)-sh_tap(b,k->tp[12],t)-sh_tap(b,k->tp[13],t);
#endif
    *ps=k->tko*(a1-b1);
    return k->tko*(a1+b1);
}
/* CLOUD, one half-rate step instead of the octave: the tank's output (mid w, side *sw) through
 * the octave's own four diffusers (idle without the octave), the second one swept: about 35 ms
 * more smear, so the plate's echoes blur into one soft wash. Allpasses: the level stays. */
static inline __attribute__((always_inline)) float shimmer_cloud(int16_t *hd,unsigned t2,float w,float *sw,unsigned st,float l)
{
    w=sh_apm(hd,D_1,t2,SH_D1,w,0.6f,D_M);
    w=sh_ap_modm(hd,D_2,t2,(float)SH_D2+(float)SH_DEXC*l,w,0.55f,D_M);
    if(st){float d=sh_apm(hd,D_S1,t2,SH_S1,*sw,0.6f,D_M);*sw=sh_apm(hd,D_S2,t2,SH_S2,d,0.55f,D_M);}
    return w;
}
/* 2026-12-20 (option 1, ring parts, effects/delay/delay.h FROST_RING_PARTS): QUALITY STD in 15,360 words, so a tail
 * delay beside SHIMMER gets about 305 ms (was 165). The same tank, then the diffusers' 2,048-word ring, then a 5,120-word
 * pitch ring instead of the masked 8,192: the STD grains read at most 4,096 + 1,023 (jitter) words back, so the audio is
 * the same; the pitch pointer wraps by compare (t2 mod 5,120, and t2 itself wraps at 40,960, where every ring position
 * wraps too). HQ keeps its layout (18,432 words). On the pedal this is module shimmer_ring, loaded only beside a tail
 * delay; the small module after it is main's code. Host builds have only this code. */
#define SH_PR 5120u                                /* STD pitch ring */
#define SH_H_STD (SH_RING+D_M+1u)                 /* STD: the pitch ring after the diffusers' */
#define SH_T2W 40960u                              /* t2's cycle: 5 x 8,192 = 8 x 5,120 */
typedef char ShimStdFits[(SH_H_STD+SH_PR==FROST_RING_SH_STD && FROST_SHIMMER_GRAIN+(0xFFFFFFFFu>>SH_JITS)<SH_PR && SH_T2W%SH_RING==0u && SH_T2W%SH_PR==0u && (SH_T2W>>10)*205u<65536u)?1:-1];
/* Pitch ring index d steps back from position q (q, d < SH_PR). */
static inline __attribute__((always_inline)) unsigned sh_pi(unsigned d,unsigned q){unsigned i=d+SH_PR-q;return i>=SH_PR?i-SH_PR:i;}
#if FROST_RING_PARTS
#define SHIMMER_OVL FROST_OVL(shimmer_ring)
#define frost_shimmer_block frost_shimmer_ring_block
#define frost_shimmer_sample frost_shimmer_ring_sample
#else
#define SHIMMER_OVL FROST_OVL(shimmer)
#endif
/* QUALITY HQ, out of line (in the shimmer overlay, so STD keeps its registers and its size):
 * the same two grains, twice as long (372 ms). A longer grain crossfades half as often, so
 * the octave's seams (each one a small comb as two copies of the tail overlap) are half as
 * many and the octave's pitch holds steadier: closer to a clean pitch shifter. */
static FROST_NOINLINE SHIMMER_OVL void sh_hq_grains_r(const int16_t *h,unsigned t2,float *pa,float *pb)
{
    unsigned ga=t2&(SH_GRAIN_HQ-1u),gb=(ga+SH_GRAIN_HQ/2u)&(SH_GRAIN_HQ-1u);
    float x=(float)(ga<SH_GRAIN_HQ/2u?ga:SH_GRAIN_HQ-ga)*(2.0f/(float)SH_GRAIN_HQ);
    *pa=x*(1.8284f-0.8284f*x)*sh_rd(h,H_P,t2,SH_GRAIN_HQ-ga);
    *pb=(1.0f-x)*(1.0f+0.8284f*x)*sh_rd(h,H_P,t2,SH_GRAIN_HQ-gb);
}
/* One half-rate octave step. pin: the tank's branch ends (interpolated to half rate).
 * Writes the pitch buffer, reads it an octave up, returns the air for the output and adds
 * the tank's share to *os. z: pre-filter, low cut, tank and air low-passes. */
static inline __attribute__((always_inline)) float shimmer_oct_r(int16_t *h,int16_t *hd,unsigned hq,float *z,unsigned t2,float pin,const ShimK *k,float *os,unsigned st,float *sa,float l,unsigned *jt)
{
    float x,wa,wb,g,pa,pb;unsigned ga,gb;
    const unsigned q=t2-SH_PR*(((t2>>10)*205u)>>10);   /* t2 mod 5,120 (t2 < SH_T2W; exact there, checked by tests/test_ring_parts.py) */
    /* the octave: two grains reading the pitch buffer at double speed, equal-power windows
     * (parabolic, wa^2+wb^2 ~ 1: the grains are mostly uncorrelated). The buffer's input
     * comes from the 11 kHz tank (nothing much above 5.5 kHz); one pole at 4.5 kHz softens
     * the interpolation's images so the octave stays under the 11 kHz Nyquist. */
    {const float v=frost_lp(&z[0],pin,k->pre);if(hq)sh_wr(h,H_P,t2,v);else sh_wrm(h,sh_pi(0u,q),0u,v,0xFFFFu);}
    if(hq)sh_hq_grains_r(h,t2,&pa,&pb);
    else{
        ga=t2&(FROST_SHIMMER_GRAIN-1u);gb=(ga+FROST_SHIMMER_GRAIN/2u)&(FROST_SHIMMER_GRAIN-1u);
        /* each grain restarts SH_JIT * (0..1) further back, drawn when its window is at zero
         * (a cheap LCG): the two heads no longer stay a fixed 93 ms apart, so their overlap's
         * comb moves instead of repeating every 186 ms. jt: LCG state, offsets of a and b. */
        if(!(ga&(FROST_SHIMMER_GRAIN/2u-1u))){jt[0]=jt[0]*1664525u+1013904223u;jt[ga?2:1]=jt[0]>>SH_JITS;}
        x=(float)(ga<FROST_SHIMMER_GRAIN/2u?ga:FROST_SHIMMER_GRAIN-ga)*(2.0f/(float)FROST_SHIMMER_GRAIN);
        wa=x*(1.8284f-0.8284f*x);wb=(1.0f-x)*(1.0f+0.8284f*x);
        pa=wa*sh_rdm(h,sh_pi(FROST_SHIMMER_GRAIN-ga+jt[1],q),0u,0u,0xFFFFu);pb=wb*sh_rdm(h,sh_pi(FROST_SHIMMER_GRAIN-gb+jt[2],q),0u,0u,0xFFFFu);
    }
    g=pa+pb;
    g-=frost_lp(&z[1],g,k->lo);
    /* diffusion: the grains' seams and the octave's sparse partials smeared over ~35 ms,
     * the second allpass slowly swept, before the octave is heard or fed back */
    g=sh_apm(hd,D_1,t2,SH_D1,g,0.6f,D_M);
    g=sh_ap_modm(hd,D_2,t2,(float)SH_D2+(float)SH_DEXC*l,g,0.55f,D_M);
    /* STEREO: the two grains are uncorrelated, so their difference (low-cut, diffused by
     * two other allpasses and low-passed like the octave) spreads the octave left and
     * right; left + right is still the mono octave */
    if(st){float d=k->air*(pa-pb);d-=frost_lp(&z[4],d,k->lo);d=sh_apm(hd,D_S1,t2,SH_S1,d,0.6f,D_M);
           *sa=frost_lp(&z[5],sh_apm(hd,D_S2,t2,SH_S2,d,0.55f,D_M),k->hia);}
    /* to the output: up to TONE; to the tank: that, again under 3.5 kHz (two poles before
     * it drops to 11 kHz) */
    g=frost_lp(&z[3],g,k->hia);
    *os+=frost_lp(&z[2],g,k->hit);
    return k->air*g;
}
FROST_HOT FROST_NOINLINE SHIMMER_OVL void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostShimmer *s=(FrostShimmer *)state;FrostDelay *m=s->ring;unsigned i;ShimK k;
    const float mix=p[2]*0.01f,size=frost_clampf(0.598639456f+0.00489795918f*p[4],0.0f,1.0f),shr=p[1]*0.01f;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const unsigned hq=p[6]>0.5f;         /* QUALITY: 0 STD, 1 HQ */
    const unsigned cl=p[7]>0.5f;         /* CLOUD: no octave; deeper movement, more diffusion */
    const unsigned md=hq|cl<<1;          /* both, as one mode word (s->hq): a change clears the rings */
    (void)p_start;
    /* DECAY: tank gain 0.45 at 0, 0.92 at 78, 0.96 at 100 (a curve, so most of the knob
     * is in the long, pad-like range). SHIMMER, the whole knob: the plain reverb stays the
     * body (down to SH_TKO at most), the octave climbs from inside the loop (SH_FB, and the
     * tank gives SH_DCOMP back so it stays under unity) and only a halo of it (SH_AIR) is
     * heard directly. */
    k.dec=(0.45f+p[0]*(0.009045f-0.00003945f*p[0]))*(1.0f-SH_DCOMP*shr);
    k.sh=0.5f*SH_FB*shr;            /* the sum of two half-rate octave steps per tank step */
    k.air=SH_AIR*shr;
    k.tko=SH_TAPG*(1.0f-SH_TKO*shr);   /* per-tap gain */
    k.exc=(float)SH_EXC;k.gi1=0.7f;k.gi2=0.625f;
    if(cl){k.sh=k.air=0.0f;k.tko=SH_TAPG;k.exc=(float)SH_CEX0+(float)SH_CEXK*shr;k.gi1=0.75f;k.gi2=0.7f;}   /* SHIMMER: how far it drifts */
    k.damp=SH_QPOLE(frost_onepole(1200.0f+40.0f*p[3]));
    k.ain=SH_HPOLE(frost_onepole(SH_AIN));
    k.pre=SH_HPOLE(frost_onepole(SH_PRE));
    k.img=SH_HPOLE(frost_onepole(SH_IMG));
    k.dc=SH_QPOLE(frost_onepole(SH_DCF));
    k.lo=SH_HPOLE(frost_onepole(300.0f));
    k.hit=SH_HPOLE(frost_onepole(SH_HIT));
    k.hia=SH_HPOLE(frost_onepole(SH_HIA0+SH_HIA1*p[3]));
    k.la1=(unsigned)(size*(float)SH_DA1);k.la2=(unsigned)(size*(float)SH_DA2);
    k.lb1=(unsigned)(size*(float)SH_DB1);k.lb2=(unsigned)(size*(float)SH_DB2);
    /* output taps as base + delay (one subtract and one mask each per step), in 1/64ths */
    k.tp[0]=B_DB1+((k.lb1*45u)>>6);   /* left:  +DB1 .70  -AB .72  +DB2 .63  -DA1 .55 */
    k.tp[1]=B_AB+((SH_AB*46u)>>6);
    k.tp[2]=B_DB2+((k.lb2*40u)>>6);
    k.tp[3]=B_DA1+((k.la1*35u)>>6);
    k.tp[4]=B_DB1+((k.lb1*29u)>>6);   /*        +DB1 .45  -AA .30  -DA2 .30 */
    k.tp[5]=B_AA+((SH_AA*19u)>>6);
    k.tp[6]=B_DA2+((k.la2*19u)>>6);
    k.tp[7]=B_DA1+((k.la1*52u)>>6);   /* right: +DA1 .81  -AA .69  +DA2 .72  -DB1 .58 */
    k.tp[8]=B_AA+((SH_AA*44u)>>6);
    k.tp[9]=B_DA2+((k.la2*46u)>>6);
    k.tp[10]=B_DB1+((k.lb1*37u)>>6);
    k.tp[11]=B_DA1+((k.la1*26u)>>6);  /*        +DA1 .41  -AB .30  -DB2 .25 */
    k.tp[12]=B_AB+((SH_AB*19u)>>6);
    k.tp[13]=B_DB2+((k.lb2*16u)>>6);
    /* After a reset the ring holds another effect's words: clear both rings in pieces over
     * the first 1,024 samples (16 blocks, 23 ms; 11 32-bit words per sample, so the block
     * and sample entries finish together), silent wet meanwhile. */
    if(md!=s->hq){s->hq=md;s->clear=0;}   /* QUALITY or CLOUD changed: clear again (23 ms without wet) */
    if(s->clear<1024u){
        uint32_t *w=(uint32_t *)(void *)m->line.pcm;unsigned c=s->clear+n,b,e;
        if(c>1024u)c=1024u;
        b=s->clear*11u;e=c*11u;if(e>(hq?SH_WORDS:FROST_RING_SH_STD)/2u)e=(hq?SH_WORDS:FROST_RING_SH_STD)/2u;   /* STD: the compact layout */
        for(i=b;i<e;++i)w[i]=0u;
        s->clear=c;
        for(i=0;i<n;++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}
        return;
    }
    /* Half rate (24,000 Hz, frost_dr_*): the octave runs every step; the tank every second
     * step on the pair's mean, its output and branch ends interpolated linearly back. */
    {float z[4],zo[6],zi[6],za0=s->lp[9],za1=s->lp[10],lfo[4],uh=s->uh,ol=s->ol,pl=s->pl,os=s->os,sl=s->sl,sw=s->sw,sv=s->sv;unsigned t=s->n,t2=s->n2,ph=s->ph,j,jt[3];
     int16_t *b=m->line.pcm,*h=m->line.pcm+(hq?SH_RING:SH_H_STD),*hd=m->line.pcm+(hq?D_OFF:SH_RING);FrostDelayRate rt=m->rate;
     float *sd=frost_side,sp=rt.b[0];unsigned sq=frost_side_pos;
    for(j=0;j<3u;++j)z[j]=s->lp[j];
    z[3]=s->lp[17];
    for(j=0;j<6u;++j)zo[j]=s->lp[3u+j];
    for(j=0;j<6u;++j)zi[j]=s->lp[11u+j];
    lfo[0]=s->lfo;lfo[1]=s->dir;lfo[2]=s->lfo2;lfo[3]=s->dir2;
    jt[0]=s->jit[0];jt[1]=s->jit[1];jt[2]=s->jit[2];
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float pin;
            /* anti-alias before the tank's pair mean (12,000 Hz): two poles at 5 kHz, so the
             * guitar's 5.5..11 kHz no longer folds back as inharmonic ringing */
            za0+=k.ain*(u-za0);za1+=k.ain*(za0-za1);u=za1;
            if(ph){float pn,ps,o=shimmer_tank(b,z,lfo,t,0.5f*(uh+u),k.sh*os,&k,&pn,&ps);++t;os=0.0f;
                   wet=0.5f*(ol+o);ol=o;pin=0.5f*(pl+pn);pl=pn;sw=0.5f*(sl+ps);sl=ps;}
            else{wet=ol;uh=u;pin=pl;sw=sl;}
            ph^=1u;
            /* the tank comes back from 12,000 Hz by linear interpolation, which leaves images
             * of everything at 12,000 Hz - f: inharmonic, the cymbal-like edge. SH_IMGN
             * poles at SH_IMG hold them down (the tank has little above 4 kHz anyway). */
            for(j=0;j<SH_IMGN;++j)wet=frost_lp(&zi[j],wet,k.img);
            if(st)for(j=0;j<SH_IMGN;++j)sw=frost_lp(&zi[3u+j],sw,k.img);
            if(cl){wet=shimmer_cloud(hd,t2,wet,&sw,st,sh_par(lfo[2]));sv=sw;}
            else{wet+=shimmer_oct_r(h,hd,hq,zo,t2,pin,&k,&os,st,&sv,sh_par(lfo[2]),jt);
                 sv+=sw;}
            if(++t2>=SH_T2W)t2=0u;   /* wraps where every ring position does (8,192, 5,120, 4,096, 2,048) */
        }
        wet=frost_dr_out(rt.a,wet,odd);
        y[i]=xi+mix*(wet-xi);
        /* side (STEREO only): band-limited by the tank (under 5.5 kHz), so linear
         * interpolation to 48 kHz is enough; left + right stays the mono output */
        if(st){float v=odd?0.5f*(sp+sv):sv;sp=sv;sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*v;++sq;}
    }
    if(st){frost_side_pos=sq;frost_side_used=1;}rt.b[0]=sp;
    m->rate=rt;s->n=t;s->n2=t2;s->ph=ph;s->uh=uh;s->ol=ol;s->pl=pl;s->os=os;s->sl=sl;s->sw=sw;s->sv=sv;
    s->lfo=lfo[0];s->dir=lfo[1];s->lfo2=lfo[2];s->dir2=lfo[3];s->jit[0]=jt[0];s->jit[1]=jt[1];s->jit[2]=jt[2];
    for(j=0;j<3u;++j)s->lp[j]=z[j];
    s->lp[17]=z[3];
    for(j=0;j<6u;++j)s->lp[3u+j]=zo[j];
    for(j=0;j<6u;++j)s->lp[11u+j]=zi[j];
    s->lp[9]=za0;s->lp[10]=za1;}
}
FROST_NOINLINE SHIMMER_OVL float frost_shimmer_sample(FrostShimmer *s,float x,const float *p)
{float y;frost_shimmer_block(s,&x,&y,1u,p,0);return y;}

#undef SHIMMER_OVL
#undef frost_shimmer_block
#undef frost_shimmer_sample

/* The small module: main's code, text unchanged (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
/* QUALITY HQ, out of line (in the shimmer overlay, so STD keeps its registers and its size):
 * the same two grains, twice as long (372 ms). A longer grain crossfades half as often, so
 * the octave's seams (each one a small comb as two copies of the tail overlap) are half as
 * many and the octave's pitch holds steadier: closer to a clean pitch shifter. */
static FROST_NOINLINE FROST_OVL(shimmer) void sh_hq_grains(const int16_t *h,unsigned t2,float *pa,float *pb)
{
    unsigned ga=t2&(SH_GRAIN_HQ-1u),gb=(ga+SH_GRAIN_HQ/2u)&(SH_GRAIN_HQ-1u);
    float x=(float)(ga<SH_GRAIN_HQ/2u?ga:SH_GRAIN_HQ-ga)*(2.0f/(float)SH_GRAIN_HQ);
    *pa=x*(1.8284f-0.8284f*x)*sh_rd(h,H_P,t2,SH_GRAIN_HQ-ga);
    *pb=(1.0f-x)*(1.0f+0.8284f*x)*sh_rd(h,H_P,t2,SH_GRAIN_HQ-gb);
}
/* One half-rate octave step. pin: the tank's branch ends (interpolated to half rate).
 * Writes the pitch buffer, reads it an octave up, returns the air for the output and adds
 * the tank's share to *os. z: pre-filter, low cut, tank and air low-passes. */
static inline __attribute__((always_inline)) float shimmer_oct(int16_t *h,int16_t *hd,unsigned hq,float *z,unsigned t2,float pin,const ShimK *k,float *os,unsigned st,float *sa,float l,unsigned *jt)
{
    float x,wa,wb,g,pa,pb;unsigned ga,gb;
    /* the octave: two grains reading the pitch buffer at double speed, equal-power windows
     * (parabolic, wa^2+wb^2 ~ 1: the grains are mostly uncorrelated). The buffer's input
     * comes from the 11 kHz tank (nothing much above 5.5 kHz); one pole at 4.5 kHz softens
     * the interpolation's images so the octave stays under the 11 kHz Nyquist. */
    sh_wr(h,H_P,t2,frost_lp(&z[0],pin,k->pre));
    if(hq)sh_hq_grains(h,t2,&pa,&pb);
    else{
        ga=t2&(FROST_SHIMMER_GRAIN-1u);gb=(ga+FROST_SHIMMER_GRAIN/2u)&(FROST_SHIMMER_GRAIN-1u);
        /* each grain restarts SH_JIT * (0..1) further back, drawn when its window is at zero
         * (a cheap LCG): the two heads no longer stay a fixed 93 ms apart, so their overlap's
         * comb moves instead of repeating every 186 ms. jt: LCG state, offsets of a and b. */
        if(!(ga&(FROST_SHIMMER_GRAIN/2u-1u))){jt[0]=jt[0]*1664525u+1013904223u;jt[ga?2:1]=jt[0]>>SH_JITS;}
        x=(float)(ga<FROST_SHIMMER_GRAIN/2u?ga:FROST_SHIMMER_GRAIN-ga)*(2.0f/(float)FROST_SHIMMER_GRAIN);
        wa=x*(1.8284f-0.8284f*x);wb=(1.0f-x)*(1.0f+0.8284f*x);
        pa=wa*sh_rd(h,H_P,t2,FROST_SHIMMER_GRAIN-ga+jt[1]);pb=wb*sh_rd(h,H_P,t2,FROST_SHIMMER_GRAIN-gb+jt[2]);
    }
    g=pa+pb;
    g-=frost_lp(&z[1],g,k->lo);
    /* diffusion: the grains' seams and the octave's sparse partials smeared over ~35 ms,
     * the second allpass slowly swept, before the octave is heard or fed back */
    g=sh_apm(hd,D_1,t2,SH_D1,g,0.6f,D_M);
    g=sh_ap_modm(hd,D_2,t2,(float)SH_D2+(float)SH_DEXC*l,g,0.55f,D_M);
    /* STEREO: the two grains are uncorrelated, so their difference (low-cut, diffused by
     * two other allpasses and low-passed like the octave) spreads the octave left and
     * right; left + right is still the mono octave */
    if(st){float d=k->air*(pa-pb);d-=frost_lp(&z[4],d,k->lo);d=sh_apm(hd,D_S1,t2,SH_S1,d,0.6f,D_M);
           *sa=frost_lp(&z[5],sh_apm(hd,D_S2,t2,SH_S2,d,0.55f,D_M),k->hia);}
    /* to the output: up to TONE; to the tank: that, again under 3.5 kHz (two poles before
     * it drops to 11 kHz) */
    g=frost_lp(&z[3],g,k->hia);
    *os+=frost_lp(&z[2],g,k->hit);
    return k->air*g;
}
/* Clear up to eleven 32-bit history words per silent-wet sample. */
static FROST_NOINLINE FROST_OVL(shimmer) void shimmer_clear(FrostShimmer *s,const float *x,float *y,unsigned n,float mix,unsigned st)
{
    uint32_t *w=(uint32_t *)(void *)s->ring->line.pcm;
    unsigned i,c=s->clear+n,b,e;
    if(c>1024u)c=1024u;
    b=s->clear*11u;e=c*11u;if(e>SH_WORDS/2u)e=SH_WORDS/2u;
    for(i=b;i<e;++i)w[i]=0u;
    s->clear=c;
    for(i=0;i<n;++i)y[i]=x[i]-mix*x[i];
    if(st && n){
        const unsigned start=frost_side_pos;
        for(i=0;i<n;++i)frost_side[(start+i)&(FROST_SIDE_BLOCK-1u)]=0.0f;
        frost_side_pos=start+n;
        frost_side_used=1;
    }
}

FROST_HOT FROST_NOINLINE FROST_OVL(shimmer) void frost_shimmer_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostShimmer *s=(FrostShimmer *)state;FrostDelay *m=s->ring;unsigned i;ShimK k;
    const float mix=p[2]*0.01f,size=frost_clampf(0.598639456f+0.00489795918f*p[4],0.0f,1.0f),shr=p[1]*0.01f;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const unsigned hq=p[6]>0.5f;         /* QUALITY: 0 STD, 1 HQ */
    const unsigned cl=p[7]>0.5f;         /* CLOUD: no octave; deeper movement, more diffusion */
    const unsigned md=hq|cl<<1;          /* both, as one mode word (s->hq): a change clears the rings */
    (void)p_start;
    /* A reset or mode change silences the wet path for 1,024 samples (23 ms). */
    if(md!=s->hq){s->hq=md;s->clear=0;}
    if(s->clear<1024u){
        shimmer_clear(s,x,y,n,mix,st);
        return;
    }
    /* DECAY: tank gain 0.45 at 0, 0.92 at 78, 0.96 at 100 (a curve, so most of the knob
     * is in the long, pad-like range). SHIMMER, the whole knob: the plain reverb stays the
     * body (down to SH_TKO at most), the octave climbs from inside the loop (SH_FB, and the
     * tank gives SH_DCOMP back so it stays under unity) and only a halo of it (SH_AIR) is
     * heard directly. */
    k.dec=(0.45f+p[0]*(0.009045f-0.00003945f*p[0]))*(1.0f-SH_DCOMP*shr);
    k.sh=0.5f*SH_FB*shr;            /* the sum of two half-rate octave steps per tank step */
    k.air=SH_AIR*shr;
    k.tko=SH_TAPG*(1.0f-SH_TKO*shr);   /* per-tap gain */
    k.exc=(float)SH_EXC;k.gi1=0.7f;k.gi2=0.625f;
    if(cl){k.sh=k.air=0.0f;k.tko=SH_TAPG;k.exc=(float)SH_CEX0+(float)SH_CEXK*shr;k.gi1=0.75f;k.gi2=0.7f;}   /* SHIMMER: how far it drifts */
    k.damp=SH_QPOLE(frost_onepole(1200.0f+40.0f*p[3]));
    k.ain=SH_HPOLE(frost_onepole(SH_AIN));
    k.pre=SH_HPOLE(frost_onepole(SH_PRE));
    k.img=SH_HPOLE(frost_onepole(SH_IMG));
    k.dc=SH_QPOLE(frost_onepole(SH_DCF));
    k.lo=SH_HPOLE(frost_onepole(300.0f));
    k.hit=SH_HPOLE(frost_onepole(SH_HIT));
    k.hia=SH_HPOLE(frost_onepole(SH_HIA0+SH_HIA1*p[3]));
    k.la1=(unsigned)(size*(float)SH_DA1);k.la2=(unsigned)(size*(float)SH_DA2);
    k.lb1=(unsigned)(size*(float)SH_DB1);k.lb2=(unsigned)(size*(float)SH_DB2);
    /* output taps as base + delay (one subtract and one mask each per step), in 1/64ths */
    k.tp[0]=B_DB1+((k.lb1*45u)>>6);   /* left:  +DB1 .70  -AB .72  +DB2 .63  -DA1 .55 */
    k.tp[1]=B_AB+((SH_AB*46u)>>6);
    k.tp[2]=B_DB2+((k.lb2*40u)>>6);
    k.tp[3]=B_DA1+((k.la1*35u)>>6);
    k.tp[4]=B_DB1+((k.lb1*29u)>>6);   /*        +DB1 .45  -AA .30  -DA2 .30 */
    k.tp[5]=B_AA+((SH_AA*19u)>>6);
    k.tp[6]=B_DA2+((k.la2*19u)>>6);
    k.tp[7]=B_DA1+((k.la1*52u)>>6);   /* right: +DA1 .81  -AA .69  +DA2 .72  -DB1 .58 */
    k.tp[8]=B_AA+((SH_AA*44u)>>6);
    k.tp[9]=B_DA2+((k.la2*46u)>>6);
    k.tp[10]=B_DB1+((k.lb1*37u)>>6);
    k.tp[11]=B_DA1+((k.la1*26u)>>6);  /*        +DA1 .41  -AB .30  -DB2 .25 */
    k.tp[12]=B_AB+((SH_AB*19u)>>6);
    k.tp[13]=B_DB2+((k.lb2*16u)>>6);
    /* Half rate (24,000 Hz, frost_dr_*): the octave runs every step; the tank every second
     * step on the pair's mean, its output and branch ends interpolated linearly back. */
    {float z[4],zo[6],zi[6],za0=s->lp[9],za1=s->lp[10],lfo[4],uh=s->uh,ol=s->ol,pl=s->pl,os=s->os,sl=s->sl,sw=s->sw,sv=s->sv;unsigned t=s->n,t2=s->n2,ph=s->ph,j,jt[3];
     int16_t *b=m->line.pcm,*h=m->line.pcm+SH_RING,*hd=m->line.pcm+D_OFF;FrostDelayRate rt=m->rate;
     float *sd=frost_side,sp=rt.b[0];unsigned sq=frost_side_pos;
    for(j=0;j<3u;++j)z[j]=s->lp[j];
    z[3]=s->lp[17];
    for(j=0;j<6u;++j)zo[j]=s->lp[3u+j];
    for(j=0;j<6u;++j)zi[j]=s->lp[11u+j];
    lfo[0]=s->lfo;lfo[1]=s->dir;lfo[2]=s->lfo2;lfo[3]=s->dir2;
    jt[0]=s->jit[0];jt[1]=s->jit[1];jt[2]=s->jit[2];
    for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,xi=x[i];unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float pin;
            /* anti-alias before the tank's pair mean (12,000 Hz): two poles at 5 kHz, so the
             * guitar's 5.5..11 kHz no longer folds back as inharmonic ringing */
            za0+=k.ain*(u-za0);za1+=k.ain*(za0-za1);u=za1;
            if(ph){float pn,ps,o=shimmer_tank(b,z,lfo,t,0.5f*(uh+u),k.sh*os,&k,&pn,&ps);++t;os=0.0f;
                   wet=0.5f*(ol+o);ol=o;pin=0.5f*(pl+pn);pl=pn;sw=0.5f*(sl+ps);sl=ps;}
            else{wet=ol;uh=u;pin=pl;sw=sl;}
            ph^=1u;
            /* the tank comes back from 12,000 Hz by linear interpolation, which leaves images
             * of everything at 12,000 Hz - f: inharmonic, the cymbal-like edge. SH_IMGN
             * poles at SH_IMG hold them down (the tank has little above 4 kHz anyway). */
            for(j=0;j<SH_IMGN;++j)wet=frost_lp(&zi[j],wet,k.img);
            if(st)for(j=0;j<SH_IMGN;++j)sw=frost_lp(&zi[3u+j],sw,k.img);
            if(cl){wet=shimmer_cloud(hd,t2,wet,&sw,st,sh_par(lfo[2]));sv=sw;}
            else{wet+=shimmer_oct(h,hd,hq,zo,t2,pin,&k,&os,st,&sv,sh_par(lfo[2]),jt);
                 sv+=sw;}
            ++t2;
        }
        wet=frost_dr_out(rt.a,wet,odd);
        y[i]=xi+mix*(wet-xi);
        /* side (STEREO only): band-limited by the tank (under 5.5 kHz), so linear
         * interpolation to 48 kHz is enough; left + right stays the mono output */
        if(st){float v=odd?0.5f*(sp+sv):sv;sp=sv;sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*v;++sq;}
    }
    if(st){frost_side_pos=sq;frost_side_used=1;}rt.b[0]=sp;
    m->rate=rt;s->n=t;s->n2=t2;s->ph=ph;s->uh=uh;s->ol=ol;s->pl=pl;s->os=os;s->sl=sl;s->sw=sw;s->sv=sv;
    s->lfo=lfo[0];s->dir=lfo[1];s->lfo2=lfo[2];s->dir2=lfo[3];s->jit[0]=jt[0];s->jit[1]=jt[1];s->jit[2]=jt[2];
    for(j=0;j<3u;++j)s->lp[j]=z[j];
    s->lp[17]=z[3];
    for(j=0;j<6u;++j)s->lp[3u+j]=zo[j];
    for(j=0;j<6u;++j)s->lp[11u+j]=zi[j];
    s->lp[9]=za0;s->lp[10]=za1;}
}
FROST_NOINLINE FROST_OVL(shimmer) float frost_shimmer_sample(FrostShimmer *s,float x,const float *p)
{float y;frost_shimmer_block(s,&x,&y,1u,p,0);return y;}

#endif
#include "../../engine/overlay_far_off.h"
