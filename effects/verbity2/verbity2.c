/* VERBITY2: port of Airwindows Verbity2 (Chris Johnson) to the GP-5.
 * Original code: Copyright (c) 2023 Airwindows, MIT license (see verbity2.h
 * and THIRD_PARTY_NOTICES.md). Adapted to float32, 24,000 Hz (HQ) / 12,000 Hz
 * (STD) core on the shared int16 delay ring, and Frost's parameter/TAIL/
 * stereo plumbing. No sine, no divide in the core loop, no out-of-line
 * calls per sample. */
#include "verbity2.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"
#if FROST_RING_PARTS   /* the pedal: from here to the small module, this is module verbity2_ring (see below) */
#define VERBITY2_OVL FROST_OVL(verbity2_ring)
#define frost_verbity2_block frost_verbity2_ring_block
#define frost_verbity2_sample frost_verbity2_ring_sample
#else
#define VERBITY2_OVL FROST_OVL(verbity2)
#endif

/* Line maxima (SIZE=100, HQ rate), descending: the original 44.1 kHz primes
 * halved and scaled by 0.61 to primes (sum 20,495). Partition order follows
 * this table (the layout shipped since the frost-rig port; HQ unchanged). */
static const unsigned short vb_len[25]={
    1523,1511,1499,1459,1447,
    1321,1259,1193,1069,1013,
    1013, 853, 839, 727, 719,
     653, 547, 523, 359, 239,
     211, 197, 131, 107,  83};
/* Partition bases: cumulative (length + 1) in the order above (row by row,
 * as the loops index them); the guard word per line keeps a SIZE=100 read
 * inside its partition. 2026-12-11: the bases had been summed column by
 * column (0, 5, 10, 15, 20, 1, ...), so 10 lines ran into the next one's
 * words (loud noise); tests/test_verbity2.py checks the layout. */
static const unsigned short vb_base[25]={0,1524,3036,4536,5996,7444,8766,10026,11220,12290,13304,14318,15172,16012,16740,17460,18114,18662,19186,19546,19786,19998,20196,20328,20436};
typedef char VbPartFits[((unsigned)20436u+83u+1u<=FROST_VERBITY2_WORDS)?1:-1];   /* vb_base[24] + vb_len[24] + 1 */

#define VB_CLEAR 1024u
#define VB_CLEAR_STEP 11u   /* 32-bit words a sample: 11 x 1,024 covers 20,520 / 2 */
typedef char VbClearCovers[(VB_CLEAR*VB_CLEAR_STEP*2u>=FROST_VERBITY2_WORDS)?1:-1];
#define VB_SAFE 8u          /* minimum effective length (core samples) */

void frost_verbity2_reset(FrostVerbity2 *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Store: truncated toward zero and saturated (as SHIMMER/FREEZE: +/- 4.0). */
static inline __attribute__((always_inline)) void vb_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)(v*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at]=(int16_t)q;}

/* int16 ring word to float: one fixed-point conversion on the M4 (GCC keeps a
 * separate multiply when the scale sits in a register). Same value. */
static inline __attribute__((always_inline)) float vb_rd(const int16_t *b,unsigned at)
{
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 float v;int32_t q=b[at];__asm__("vmov %0, %1\n\tvcvt.f32.s32 %0, %0, #13":"=t"(v):"r"(q));return v;
#else
 return frost_unpcm16(b[at]);
#endif
}
/* One original-style delay-line step: write at the position, advance, and read
 * back at the new position, so the effective delay is exactly the line's
 * length in core steps. A line here is three ring indices: where it writes
 * next, its end and its start (two loads and one compare a step). */
typedef struct {unsigned short at,end,start;} VbLine;
static inline __attribute__((always_inline)) float vb_line(int16_t *b,VbLine *l,float in)
{unsigned q=l->at;const unsigned end=l->end;vb_wr(b,q,in);if(++q>=end)q=l->start;l->at=(unsigned short)q;return vb_rd(b,q);}

/* 5x5 Householder, normalized: x_i - 0.4*sum(x) (orthogonal, unit gain). The
 * original's is 5x this (gain 5 a group, 625 by the fifth group's writes), fine
 * in double but far past the int16 ring's +/- 4.0: every group from the third
 * on clipped (2026-12-11). Its 5^5 moves to the regeneration and its 5^4 to
 * the output gain (VB_REGEN, VB_OUT), so the sums are the original's. */
#define VB_H5(c,r,sum) {const float s2=0.4f*(sum);c##0=r##0-s2;c##1=r##1-s2;c##2=r##2-s2;c##3=r##3-s2;c##4=r##4-s2;}
static inline __attribute__((always_inline)) float vb_abs(float x)
{
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)   /* asm: GCC folds fabsf into the product before it and fuses that (other rounding) */
 float y;__asm__("vabs.f32 %0, %1":"=t"(y):"t"(x));return y;
#else
 return x<0.0f?-x:x;
#endif
}
/* Keeps GCC from fusing the input's gain into VB_FB's sum instead of the feedback's product (other rounding). */
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
#define VB_KEEP(v) __asm__("":"+t"(v))
#else
#define VB_KEEP(v) (void)0
#endif
/* Feedback line j: softened (a) and regenerated, plus the input: the first group's write c. */
#define VB_FB(j,c,in,a) {float r;fb[j]+=(a)*(pv[j]-fb[j]);pv[j]=fb[j];r=fb[j]*regen;c=(in)+r*(1.0f-vb_abs(r));}
#define VB_REGEN 1.0f       /* 0.00032 x 5^5: the original's regeneration with the matrix normalized */
#ifndef VB_IN
#define VB_IN 0.5f          /* into the tank at half level: a loud chord at DECAY 100 stays under +/- 4.0 */
#endif
#ifndef VB_OUT_HQ
#define VB_OUT_HQ 0.50f     /* the original's 0.0016 x 5^4 / VB_IN = 2.0, 12 dB down: the tail about as loud as the guitar (as LOFI) */
#endif
#ifndef VB_OUT_STD
#define VB_OUT_STD 0.76f    /* STD sits 3.7 dB under HQ at the same gain */
#endif
/* STD (12,000 Hz core): the first three groups (15 lines, the longest), at half
 * the lengths, on one pointer over a 16,384-word window of the ring (as SHIMMER):
 * written at (base - t), read len steps later at (base + len - t). */
#ifndef VB_STD_G
#define VB_STD_G 3u
#endif
#ifndef VB_STD_AA2
#define VB_STD_AA2 1        /* two anti-alias poles before the pair mean (0: one; saves 53 instructions a block, +3 dB of images) */
#endif
#ifndef VB_STD_IMG
#define VB_STD_IMG 1        /* the linear interpolation's image pole (0: none; saves 76, +5 dB of images over 6 kHz) */
#endif
/* 2026-12-20: the STD window is the 8,736 words its 15 lines need (was a masked 16,384), so a tail delay fits after
 * it (engine/metadata.h FROST_RING_VB_STD). The pointer wraps by compare instead of a mask; the audio is the same. */
#define VB_W FROST_RING_VB_STD
static const unsigned short vb_bstd[25]={  /* cumulative (vb_len/2 + 1) */
    0,762,1518,2268,2998,3722,4383,5013,5610,6145,6652,7159,7586,8006,8370,8730,9057,9331,9593,9773,9893,9999,10098,10164,10218};
typedef char VbStdFits[((unsigned)8730u<=VB_W && VB_STD_G==3u && VB_W%2u==0u && VB_W<=FROST_VERBITY2_WORDS)?1:-1];   /* vb_bstd[15]: lines 0..14 */
/* Ring index base - t (base < VB_W, t < VB_W) on the wrapping window. */
static inline __attribute__((always_inline)) unsigned vb_at(unsigned base,unsigned t){unsigned k=base+VB_W-t;return k>=VB_W?k-VB_W:k;}

/* After a reset or a QUALITY change: clear the ring in pieces (dry only meanwhile).
 * Runs from the pool copy: the zero loops must not become a (relative) memset call. */
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(__GNUC__)
#define VB_COLD __attribute__((optimize("Os","no-tree-loop-distribute-patterns")))   /* FROST_COLD, in one attribute: a second one undoes the first */
#else
#define VB_COLD
#endif
FROST_HOT FROST_NOINLINE VB_COLD VERBITY2_OVL static void vb_wipe(FrostVerbity2 *s,int16_t *b,unsigned n)
{
    uint32_t *w=(uint32_t *)(void *)b;unsigned i,c=s->clear+n,to;
    if(!s->clear){ /* first clear block: fresh filter/feedback state */
        frost_dr_reset(&s->ring->rate);
        s->hp=s->lp=s->sl=0.0f;s->uh=s->ol=s->zi=0.0f;s->ph=0;s->za[0]=s->za[1]=0.0f;
        for(i=0;i<5u;++i)s->fb[i]=s->pv[i]=0.0f;
        for(i=0;i<25u;++i)s->pos[i]=0;
    }
    if(c>VB_CLEAR)c=VB_CLEAR;
    to=c*VB_CLEAR_STEP;{const unsigned most=(s->hq?FROST_VERBITY2_WORDS:VB_W)/2u;if(to>most)to=most;}   /* STD: its window only (a tail delay may follow) */
    for(i=s->clear*VB_CLEAR_STEP;i<to;++i)w[i]=0u;
    s->clear=c;
}
FROST_HOT FROST_NOINLINE VERBITY2_OVL void frost_verbity2_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostVerbity2 *s=(FrostVerbity2 *)state;FrostDelay *m=s->ring;int16_t *b=m->line.pcm;unsigned i;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const unsigned hq=!(p[5]>0.5f);      /* QUALITY: 0 HQ (pre-QUALITY presets), 1 STD */
    const float size01=p[0]*0.01f,dec01=p[1]*0.01f,tone01=p[2]*0.01f,mix=p[3]*0.01f;
    const float size=frost_clampf(0.108843537f+0.979591837f*size01*size01,0.0f,1.0f);              /* original: pow(p,2)*0.9+0.1 */
    const float regen=(1.0f-(1.0f-dec01)*(1.0f-dec01)*(1.0f-dec01))*VB_REGEN;
    const float mulch=1.0f-tone01;                          /* Frost TONE: 0 dark .. 100 bright */
    const float a_lp0=1.0f-mulch*0.75f;                     /* original lowpass at its 2x undersample (HQ core rate) */
    const float a_hp0=0.00645f+mulch*0.0203f;                  /* original highpass */
    const float interp=0.07f+mulch*0.4f;                    /* feedback softening (was random fpd) */
    const float rate_scale=hq?1.0f:0.5f;                    /* STD lengths halve (same times) */
    const float a_hp=hq?a_hp0:1.0f-(1.0f-a_hp0)*(1.0f-a_hp0);   /* input HP: once per core step */
    const float out_lp=a_lp0;                          /* output LP: every full-rate sample in both modes */
    const float side_lp_q=FROST_DR_POLE(a_lp0);        /* side LP at the STD core rate (HQ uses out_lp there) */
    const float soft=hq?interp:1.0f-(1.0f-interp)*(1.0f-interp);   /* feedback softening: once per core step */
    (void)p_start;
    if(hq!=s->hq){s->hq=hq;s->clear=0;}   /* QUALITY changed: clear again (23 ms without wet) */
    if(s->clear<VB_CLEAR){vb_wipe(s,b,n);for(i=0;i<n;++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}return;}
    {float hp=s->hp,lp=s->lp,sl=s->sl,fb[5],pv[5];VbLine ln[25];unsigned j,t=s->pos[0];
     if(!hq && t>=VB_W)t=0;   /* an HQ line position left over: the window restarts (the ring was cleared) */
     const float ain=FROST_DR_POLE(frost_onepole(3800.0f)),img=FROST_DR_POLE(frost_onepole(5000.0f));   /* STD */
     unsigned ph=s->ph;float za0=s->za[0],za1=s->za[1],uh=s->uh,ol=s->ol,zi=s->zi;
     FrostDelayRate rt=m->rate;
     float *sd=frost_side;unsigned sq=frost_side_pos;
     /* While a knob moves the engine calls the sample entry, a one-sample block, 64 times a block
      * (engine/effect.c frost_instance_edit): setting up all 25 lines on every call cost 90,659
      * instructions a block in HQ against 18,909 settled (ARM emulator, 2026-12-17), near the block
      * deadline on the pedal. Half of those calls take no core step (frost_dr_in: only on an odd phase)
      * and need no line: they skip the set-up and leave the positions as they are (the next step
      * normalizes them the same way). Blocks of two samples or more always step: unchanged. */
     const unsigned lines=n>1u || m->rate.phase;
     for(j=0;j<5u;++j){fb[j]=s->fb[j];pv[j]=s->pv[j];}
     if(lines)for(j=0;j<25u;++j){   /* HQ: the line's ring indices; STD: where it writes (less t) and its length */
        const unsigned most=hq?vb_len[j]:vb_len[j]/2u;unsigned L=(unsigned)(size*rate_scale*(float)vb_len[j]),at=s->pos[j],base=hq?vb_base[j]:vb_bstd[j];
        if(L<VB_SAFE)L=VB_SAFE;if(L>most)L=most;
        if(at>=L)at=0;
        ln[j].start=(unsigned short)base;ln[j].end=(unsigned short)(base+L);ln[j].at=(unsigned short)(base+at);}
     for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,side=0.0f,xi=x[i];const unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float r0,r1,r2,r3,r4,c0,c1,c2,c3,c4,sum;VbLine *l=ln;   /* values stay in registers: no arrays, no line loop */
            unsigned step=1u;
            if(!hq){
                /* STD: core at 12,000 Hz (every second half-rate step, each pair's mean
                 * in, linear interpolation out), the first VB_STD_G groups at half the
                 * lengths on one masked pointer (t, kept in pos[0]). */
                za0+=ain*(u-za0);
#if VB_STD_AA2
                za1+=ain*(za0-za1);
#else
                za1=za0;
#endif
                u=0.5f*(uh+za1);step=ph;ph^=1u;
            }
            if(step){
                hp+=a_hp*(u-hp);u-=hp;u*=VB_IN;     /* input high-pass (original iirA) */
                VB_KEEP(u);VB_FB(0,c0,u,soft) VB_FB(1,c1,u,soft) VB_FB(2,c2,u,soft) VB_FB(3,c3,u,soft) VB_FB(4,c4,u,soft)
                /* each group: write the input or the previous mix, read, mix. The
                 * last group's mix is also the next step's feedback. */
                if(hq){
                    do{
                        r0=vb_line(b,l,c0);r1=vb_line(b,l+1,c1);r2=vb_line(b,l+2,c2);r3=vb_line(b,l+3,c3);r4=vb_line(b,l+4,c4);
                        sum=r0+r1+r2+r3+r4;VB_H5(c,r,sum)
                        l+=5;
                    }while(l!=ln+25);
                    wet=VB_OUT_HQ*sum;
                    if(st){side=VB_OUT_HQ*(r0-r1+r2-r3+r4);sl+=out_lp*(side-sl);side=sl;}
                }else{
                    do{
#define VB_STD_LINE(j) {r##j=vb_rd(b,vb_at(l[j].end,t));vb_wr(b,vb_at(l[j].start,t),c##j);}
                        VB_STD_LINE(0) VB_STD_LINE(1) VB_STD_LINE(2) VB_STD_LINE(3) VB_STD_LINE(4)
                        sum=r0+r1+r2+r3+r4;VB_H5(c,r,sum)
                        l+=5;
                    }while(l!=ln+VB_STD_G*5u);
                    if(++t==VB_W)t=0;
                    {float w2=VB_OUT_STD*sum;wet=0.5f*(ol+w2);ol=w2;}
                    if(st){float s2=VB_OUT_STD*(r0-r1+r2-r3+r4),ps=sl;sl+=side_lp_q*(s2-sl);side=0.5f*(ps+sl);}
                }
                fb[0]=c0;fb[1]=c1;fb[2]=c2;fb[3]=c3;fb[4]=c4;
            }else{wet=ol;uh=za1;side=sl;}
#if VB_STD_IMG
            if(!hq){zi+=img*(wet-zi);wet=zi;}
#endif
        }
        wet=frost_dr_out(rt.a,wet,odd);
        lp+=out_lp*(wet-lp);wet=lp;
        y[i]=xi+mix*(wet-xi);
        if(st){float v=odd?side:sl;sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*v;++sq;}
     }
     if(st){frost_side_pos=sq;frost_side_used=1;}
     m->rate=rt;s->hp=hp;s->lp=lp;s->sl=sl;
     s->ph=ph;s->za[0]=za0;s->za[1]=za1;s->uh=uh;s->ol=ol;s->zi=zi;
     for(j=0;j<5u;++j){s->fb[j]=fb[j];s->pv[j]=pv[j];}
     if(lines){if(hq)for(j=0;j<25u;++j)s->pos[j]=(unsigned short)(ln[j].at-ln[j].start);
     else s->pos[0]=(unsigned short)t;}}
}
FROST_HOT FROST_NOINLINE VERBITY2_OVL float frost_verbity2_sample(FrostVerbity2 *s,float x,const float *p)
{float y;frost_verbity2_block(s,&x,&y,1u,p,0);return y;}

#undef VERBITY2_OVL
#undef frost_verbity2_block
#undef frost_verbity2_sample
#undef VB_STD_LINE

/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the code above is the ring part
 * (module verbity2_ring), loaded only while a tail delay shares the ring with an owner; the small module verbity2 below is
 * main's code before tail delays, text unchanged but for the names in brackets [vb_wipe_small], so its size stays
 * main's whatever the compiler. Host builds have only the code above (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
#define VB_SM 0x3FFFu   /* main's masked STD window */
FROST_HOT FROST_NOINLINE VB_COLD FROST_OVL(verbity2) static void vb_wipe_small(FrostVerbity2 *s,int16_t *b,unsigned n)
{
    uint32_t *w=(uint32_t *)(void *)b;unsigned i,c=s->clear+n,to;
    if(!s->clear){ /* first clear block: fresh filter/feedback state */
        frost_dr_reset(&s->ring->rate);
        s->hp=s->lp=s->sl=0.0f;s->uh=s->ol=s->zi=0.0f;s->ph=0;s->za[0]=s->za[1]=0.0f;
        for(i=0;i<5u;++i)s->fb[i]=s->pv[i]=0.0f;
        for(i=0;i<25u;++i)s->pos[i]=0;
    }
    if(c>VB_CLEAR)c=VB_CLEAR;
    to=c*VB_CLEAR_STEP;if(to>FROST_VERBITY2_WORDS/2u)to=FROST_VERBITY2_WORDS/2u;
    for(i=s->clear*VB_CLEAR_STEP;i<to;++i)w[i]=0u;
    s->clear=c;
}
FROST_HOT FROST_NOINLINE FROST_OVL(verbity2) void frost_verbity2_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostVerbity2 *s=(FrostVerbity2 *)state;FrostDelay *m=s->ring;int16_t *b=m->line.pcm;unsigned i;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const unsigned hq=!(p[5]>0.5f);      /* QUALITY: 0 HQ (pre-QUALITY presets), 1 STD */
    const float size01=p[0]*0.01f,dec01=p[1]*0.01f,tone01=p[2]*0.01f,mix=p[3]*0.01f;
    const float size=frost_clampf(0.108843537f+0.979591837f*size01*size01,0.0f,1.0f);              /* original: pow(p,2)*0.9+0.1 */
    const float regen=(1.0f-(1.0f-dec01)*(1.0f-dec01)*(1.0f-dec01))*VB_REGEN;
    const float mulch=1.0f-tone01;                          /* Frost TONE: 0 dark .. 100 bright */
    const float a_lp0=1.0f-mulch*0.75f;                     /* original lowpass at its 2x undersample (HQ core rate) */
    const float a_hp0=0.00645f+mulch*0.0203f;                  /* original highpass */
    const float interp=0.07f+mulch*0.4f;                    /* feedback softening (was random fpd) */
    const float rate_scale=hq?1.0f:0.5f;                    /* STD lengths halve (same times) */
    const float a_hp=hq?a_hp0:1.0f-(1.0f-a_hp0)*(1.0f-a_hp0);   /* input HP: once per core step */
    const float out_lp=a_lp0;                          /* output LP: every full-rate sample in both modes */
    const float side_lp_q=FROST_DR_POLE(a_lp0);        /* side LP at the STD core rate (HQ uses out_lp there) */
    const float soft=hq?interp:1.0f-(1.0f-interp)*(1.0f-interp);   /* feedback softening: once per core step */
    (void)p_start;
    if(hq!=s->hq){s->hq=hq;s->clear=0;}   /* QUALITY changed: clear again (23 ms without wet) */
    if(s->clear<VB_CLEAR){vb_wipe_small(s,b,n);for(i=0;i<n;++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}return;}
    {float hp=s->hp,lp=s->lp,sl=s->sl,fb[5],pv[5];VbLine ln[25];unsigned j,t=s->pos[0];
     const float ain=FROST_DR_POLE(frost_onepole(3800.0f)),img=FROST_DR_POLE(frost_onepole(5000.0f));   /* STD */
     unsigned ph=s->ph;float za0=s->za[0],za1=s->za[1],uh=s->uh,ol=s->ol,zi=s->zi;
     FrostDelayRate rt=m->rate;
     float *sd=frost_side;unsigned sq=frost_side_pos;
     /* While a knob moves the engine calls the sample entry, a one-sample block, 64 times a block
      * (engine/effect.c frost_instance_edit): setting up all 25 lines on every call cost 90,659
      * instructions a block in HQ against 18,909 settled (ARM emulator, 2026-12-17), near the block
      * deadline on the pedal. Half of those calls take no core step (frost_dr_in: only on an odd phase)
      * and need no line: they skip the set-up and leave the positions as they are (the next step
      * normalizes them the same way). Blocks of two samples or more always step: unchanged. */
     const unsigned lines=n>1u || m->rate.phase;
     for(j=0;j<5u;++j){fb[j]=s->fb[j];pv[j]=s->pv[j];}
     if(lines)for(j=0;j<25u;++j){   /* HQ: the line's ring indices; STD: where it writes (less t) and its length */
        const unsigned most=hq?vb_len[j]:vb_len[j]/2u;unsigned L=(unsigned)(size*rate_scale*(float)vb_len[j]),at=s->pos[j],base=hq?vb_base[j]:vb_bstd[j];
        if(L<VB_SAFE)L=VB_SAFE;if(L>most)L=most;
        if(at>=L)at=0;
        ln[j].start=(unsigned short)base;ln[j].end=(unsigned short)(base+L);ln[j].at=(unsigned short)(base+at);}
     for(i=0;i<n;++i){
        float u=0.0f,wet=0.0f,side=0.0f,xi=x[i];const unsigned odd=frost_dr_in(&rt,xi,&u);
        if(odd){
            float r0,r1,r2,r3,r4,c0,c1,c2,c3,c4,sum;VbLine *l=ln;   /* values stay in registers: no arrays, no line loop */
            unsigned step=1u;
            if(!hq){
                /* STD: core at 12,000 Hz (every second half-rate step, each pair's mean
                 * in, linear interpolation out), the first VB_STD_G groups at half the
                 * lengths on one masked pointer (t, kept in pos[0]). */
                za0+=ain*(u-za0);
#if VB_STD_AA2
                za1+=ain*(za0-za1);
#else
                za1=za0;
#endif
                u=0.5f*(uh+za1);step=ph;ph^=1u;
            }
            if(step){
                hp+=a_hp*(u-hp);u-=hp;u*=VB_IN;     /* input high-pass (original iirA) */
                VB_KEEP(u);VB_FB(0,c0,u,soft) VB_FB(1,c1,u,soft) VB_FB(2,c2,u,soft) VB_FB(3,c3,u,soft) VB_FB(4,c4,u,soft)
                /* each group: write the input or the previous mix, read, mix. The
                 * last group's mix is also the next step's feedback. */
                if(hq){
                    do{
                        r0=vb_line(b,l,c0);r1=vb_line(b,l+1,c1);r2=vb_line(b,l+2,c2);r3=vb_line(b,l+3,c3);r4=vb_line(b,l+4,c4);
                        sum=r0+r1+r2+r3+r4;VB_H5(c,r,sum)
                        l+=5;
                    }while(l!=ln+25);
                    wet=VB_OUT_HQ*sum;
                    if(st){side=VB_OUT_HQ*(r0-r1+r2-r3+r4);sl+=out_lp*(side-sl);side=sl;}
                }else{
                    do{
#define VB_STD_LINE(j) {r##j=vb_rd(b,(l[j].end-t)&VB_SM);vb_wr(b,(l[j].start-t)&VB_SM,c##j);}
                        VB_STD_LINE(0) VB_STD_LINE(1) VB_STD_LINE(2) VB_STD_LINE(3) VB_STD_LINE(4)
                        sum=r0+r1+r2+r3+r4;VB_H5(c,r,sum)
                        l+=5;
                    }while(l!=ln+VB_STD_G*5u);
                    ++t;
                    {float w2=VB_OUT_STD*sum;wet=0.5f*(ol+w2);ol=w2;}
                    if(st){float s2=VB_OUT_STD*(r0-r1+r2-r3+r4),ps=sl;sl+=side_lp_q*(s2-sl);side=0.5f*(ps+sl);}
                }
                fb[0]=c0;fb[1]=c1;fb[2]=c2;fb[3]=c3;fb[4]=c4;
            }else{wet=ol;uh=za1;side=sl;}
#if VB_STD_IMG
            if(!hq){zi+=img*(wet-zi);wet=zi;}
#endif
        }
        wet=frost_dr_out(rt.a,wet,odd);
        lp+=out_lp*(wet-lp);wet=lp;
        y[i]=xi+mix*(wet-xi);
        if(st){float v=odd?side:sl;sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*v;++sq;}
     }
     if(st){frost_side_pos=sq;frost_side_used=1;}
     m->rate=rt;s->hp=hp;s->lp=lp;s->sl=sl;
     s->ph=ph;s->za[0]=za0;s->za[1]=za1;s->uh=uh;s->ol=ol;s->zi=zi;
     for(j=0;j<5u;++j){s->fb[j]=fb[j];s->pv[j]=pv[j];}
     if(lines){if(hq)for(j=0;j<25u;++j)s->pos[j]=(unsigned short)(ln[j].at-ln[j].start);
     else s->pos[0]=(unsigned short)(t&VB_SM);}}
}
FROST_HOT FROST_NOINLINE FROST_OVL(verbity2) float frost_verbity2_sample(FrostVerbity2 *s,float x,const float *p)
{float y;frost_verbity2_block(s,&x,&y,1u,p,0);return y;}

#endif
#include "../../engine/overlay_far_off.h"
