/* CLEARCOAT: port of Airwindows ClearCoat (Chris Johnson) to the GP-5.
 * Original code: Copyright (c) 2011 Airwindows, MIT license (see clearcoat.h
 * and THIRD_PARTY_NOTICES.md). Adapted to float32, one mono network at
 * 48,000 Hz on the shared int16 delay ring, orthogonal (normalized)
 * Householder mixes, and Frost's parameter/TAIL/stereo plumbing. The fpd
 * denormal noise and 32-bit dither are dropped. No sine, no divide in the
 * core loop, no out-of-line calls per sample. */
#include "clearcoat.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"
#if FROST_RING_PARTS   /* the pedal: from here to the small module, this is module clearcoat_ring (see below) */
#define CLEARCOAT_OVL FROST_OVL(clearcoat_ring)
#define frost_clearcoat_block frost_clearcoat_ring_block
#define frost_clearcoat_sample frost_clearcoat_ring_sample
#else
#define CLEARCOAT_OVL FROST_OVL(clearcoat)
#endif

/* The original's room tables (ClearCoatProc.cpp, shortA..shortP per SELECT):
 * each line's delay in samples at 48,000 Hz. Lines A..D are the first group,
 * E..H the second, I..L the third, M..P the last (the left channel's roles). */
static const unsigned short cc_len[FROST_CLEARCOAT_SELECTS][FROST_CLEARCOAT_LINES] FROST_XDATA={
    {  71, 135,  90, 196, 218, 317, 118, 206,  79, 446, 521, 337,  12,1010,  25, 712},
    { 124, 223, 542, 212, 223, 346, 156, 276,  70, 785, 557, 353,  12, 851,  28, 429},
    { 128, 296, 318, 158, 218, 262, 222, 549,  54, 738, 461, 448,  12,1223,  51, 834},
    {  21, 516, 328, 299, 283, 349, 404, 621,  54, 446, 759, 451,  12,1073,  51, 568},
    { 122, 421, 492, 315, 188, 518, 349, 645,  79, 373, 902,  99,  12,1148,  47, 938},
    {  65, 401, 321, 296, 229, 309, 355, 903, 136, 257, 802, 529,  12,1282,  82, 982},
    {  79, 339, 514, 273, 146, 554, 428, 643, 135,1165, 370, 571,  12,1488,  82, 888},
    { 173, 564, 559, 180, 299, 538, 322, 726,  82,1198, 126, 451,  12,1373,  86,1086},
    {  45, 807, 298,  64, 333, 361, 317, 835,  46, 959,1044, 459,  12,1346,  49,1043},
    { 273, 476, 852, 206, 141, 296, 266, 828, 139,1295, 348, 534,  12,1534,  63, 495},
    { 344, 555,1183, 380, 391,  81,  86,1381,  37, 754, 815, 556,  12,1906, 101, 439},
    { 276, 709, 920, 344, 406, 291, 198, 933, 234,1671,1227, 343,  12,1795, 106, 902},
    { 123, 110, 733, 389, 370, 249, 303,1097, 288,2057, 169, 291,  12,2430, 126, 653},
    { 237,1152, 938, 550, 323, 631, 579,1510, 131, 627,1534, 515,  12,2167,  83, 746},
    {  85, 827,1069, 575, 484,1228, 141, 771,  24,2334, 385,1272,  12,3028,  63,1649},
    { 359, 116,1208, 404, 675, 156,1104,1919, 200,2251,1530, 648,  12,2872,  36,1735},
    { 366,1807, 420, 678, 754,1174, 970,1713,  26,2875,1349, 844,  12,3379,  60,2575}};
/* Partition: line j owns ring offsets base[j] .. base[j] + its largest delay over
 * all SELECTs (336,1660,1110,623,693,1128,1014,1763,265,2641,1409,1169,11,3104,116,2366);
 * base[16] is the ring size. tests/test_clearcoat.py checks base[j] + len < base[j+1]
 * for every SELECT. */
static const unsigned short cc_base[FROST_CLEARCOAT_LINES+1u] FROST_XDATA={
    0,367,2175,3384,4063,4818,6047,7152,9072,9361,12237,13772,15045,15058,18438,18565,21141};
typedef char CcPartFits[(21141u==FROST_CLEARCOAT_WORDS)?1:-1];
#define CC_N FROST_CLEARCOAT_WORDS

#define CC_CLEAR 1024u
#define CC_CLEAR_STEP 11u   /* 32-bit words a sample: 11 x 1,024 covers 21,142 / 2 */
typedef char CcClearCovers[(CC_CLEAR*CC_CLEAR_STEP*2u>=FROST_CLEARCOAT_WORDS && CC_N<FROST_DELAY_WORDS)?1:-1];   /* CC_N is odd: the last word clears one more */
#define CC_FADE 64u         /* SELECT change: wet fade-out (samples) before the clear */
#define CC_SCALE 8192.0f    /* int16 at +/- 4.0 full scale: the tank runs in these units (+/- 8192 = +/- 1.0) */
#define CC_UNSCALE (1.0f/8192.0f)
#define CC_FB (2.0f/3.0f)   /* original 1/24 feedback x 16 (four unnormalized mixes, gain 2 each) */
#define CC_SUB 0.000745005088f       /* SubTight input (original subRate at 44.1 kHz; its 0.0625 x 16 fold to 1) */
#define CC_SUBP 0.767737114f
#define CC_QUIET 1.0e-20f
/* QUALITY STD: the same network at 24,000 Hz (frost_dr_in / frost_dr_out, as REVERB STD): every delay
 * halves, D = (delay + 1) >> 1 with a minimum of 2 core steps, and one pointer t over a 16,384-word window
 * (as VERBITY2 STD): written at (base - t), read D steps later at (base + D - t). Bases are cumulative
 * (largest D over all SELECTs + 1): 168,830,555,312,347,564,507,882,133,1321,705,585,6,1552,58,1183. */
/* 2026-12-20: the STD window is the 9,728 words the lines need (was a masked 16,384), so a tail delay fits after it
 * (engine/metadata.h FROST_RING_CC_STD). The pointer wraps by compare instead of a mask; the audio is the same. */
#define CC_W FROST_RING_CC_STD
static const unsigned short cc_bstd[FROST_CLEARCOAT_LINES+1u] FROST_XDATA={
    0,184,1089,1694,2034,2412,3027,3580,4541,4686,6125,6893,7530,7537,9228,9292,10581};
typedef char CcStdFits[(10581u<=CC_W && CC_W%2u==0u && CC_W<=FROST_CLEARCOAT_WORDS)?1:-1];   /* cc_bstd[16]: every D + 1 inside the window and the ring */
/* Ring index base - t (base < CC_W, t < CC_W) on the wrapping window. */
static inline __attribute__((always_inline)) unsigned cc_at(unsigned base,unsigned t){unsigned k=base+CC_W-t;return k>=CC_W?k-CC_W:k;}

void frost_clearcoat_reset(FrostClearcoat *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;s->sel=0xFFu;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}

/* Store: truncated toward zero (the tail ends in exact zero) and saturated; v is already in ring units. */
static inline __attribute__((always_inline)) void cc_wr(int16_t *b,unsigned at,float v)
{int32_t q=(int32_t)v;
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
 __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
 if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
 b[at]=(int16_t)q;}
/* HQ line step: write at the position, advance (cycle of delay + 1 words), read back at the new position:
 * the effective delay is exactly the table's sample count. A line here is three ring indices: where it
 * writes next, its end and its start (two loads and one compare a step). */
typedef struct {unsigned short at,end,start;} CcLine;
static inline __attribute__((always_inline)) float cc_line(int16_t *b,CcLine *l,float in)
{unsigned q=l->at;const unsigned end=l->end;cc_wr(b,q,in);if(++q>=end)q=l->start;l->at=(unsigned short)q;return (float)b[q];}
#define CC_LN(j,in) cc_line(b,ln+(j),(in))
/* STD line step: one pointer t, written at (base - t), read at (base + D - t). */
#define CC_LS(j,in) (cc_wr(b,cc_at(cc_bstd[j],t),(in)),(float)b[cc_at(rs[j],t)])
/* Orthogonal 4x4 Householder: y_i = x_i - 0.5 * sum (the original's 2 x_i - sum, halved). */
#define CC_H4 do{float h_=0.5f*(a0+a1+a2+a3);c0=a0-h_;c1=a1-h_;c2=a2-h_;c3=a3-h_;}while(0)
/* One network step in ring units (input in, line access LN): leaves wet and side, updates fb0..3 and pm. */
#define CC_TANK(LN,in) do{float a0,a1,a2,a3,c0,c1,c2,c3;\
    a0=LN(0,(in)+fb0);a1=LN(1,(in)+fb1);a2=LN(2,(in)+fb2);a3=LN(3,(in)+fb3);CC_H4;\
    a0=LN(4,c0);a1=LN(5,c1);a2=LN(6,c2);a3=LN(7,c3);CC_H4;\
    a0=LN(8,c0);a1=LN(9,c1);a2=LN(10,c2);a3=LN(11,c3);CC_H4;\
    a0=LN(12,c0);a1=LN(13,c1);a2=LN(14,c2);a3=LN(15,c3);\
    {float mm=0.75f*a0+0.25f*pm;pm=a0;a0=mm;}   /* the original's mulch on M */\
    {float h=0.5f*(a0+a1+a2+a3);\
     fb0=CC_FB*(a0-h);fb1=CC_FB*(a1-h);fb2=CC_FB*(a2-h);fb3=CC_FB*(a3-h);wet=h+h;}\
    side=(a0-a1)+(a2-a3);}while(0)

FROST_HOT FROST_NOINLINE CLEARCOAT_OVL void frost_clearcoat_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostClearcoat *s=(FrostClearcoat *)state;FrostDelay *m=s->ring;int16_t *b=m->line.pcm;unsigned i=0;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const float mix=p[1]*0.01f;
    const unsigned hq=p[3]>0.5f;         /* QUALITY: 0 STD (24,000 Hz core), 1 HQ (48,000 Hz) */
    unsigned want=(unsigned)(p[0]+0.5f);
    (void)p_start;
    if(want>FROST_CLEARCOAT_SELECTS-1u)want=FROST_CLEARCOAT_SELECTS-1u;
    while(i<n){
        if(s->clear<CC_CLEAR){
            /* Reset, SELECT or QUALITY change: clear the ring in pieces, dry only meanwhile. */
            uint32_t *w=(uint32_t *)(void *)b;unsigned k=n-i,from,to,j;
            if(!s->clear){s->pm=0.0f;s->fade=0;s->t=0;frost_dr_reset(&m->rate);for(j=0;j<3u;++j)s->sh[j]=0.0f;
                for(j=0;j<4u;++j){s->fb[j]=0.0f;s->st[j]=0.0f;}for(j=0;j<16u;++j)s->pos[j]=0;}
            s->sel=(unsigned char)want;s->hq=(unsigned char)hq;
            if(k>CC_CLEAR-s->clear)k=CC_CLEAR-s->clear;
            from=s->clear*CC_CLEAR_STEP;to=(s->clear+k)*CC_CLEAR_STEP;
            {const unsigned most=(s->hq?CC_N+1u:CC_W)/2u;if(to>most)to=most;}   /* STD: its window only (a tail delay may follow) */
            for(j=from;j<to;++j)w[j]=0u;
            s->clear+=k;
            for(j=0;j<k;++j,++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}
            continue;
        }
        if((want!=s->sel || hq!=s->hq) && !s->fade)s->fade=(unsigned char)CC_FADE;
        {const unsigned short *L=cc_len[s->sel];CcLine ln[16];unsigned rs[16],j,fade=s->fade,t=s->t;
         const unsigned run_hq=s->hq;
         float fb0=s->fb[0],fb1=s->fb[1],fb2=s->fb[2],fb3=s->fb[3],pm=s->pm;
         float s0=s->st[0],s1=s->st[1],s2=s->st[2],s3=s->st[3];
         FrostDelayRate rt=m->rate;float sh0=s->sh[0],sh1=s->sh[1],sh2=s->sh[2];
         float *sd=frost_side;unsigned sq=frost_side_pos;
         if(run_hq){for(j=0;j<16u;++j){unsigned at=s->pos[j];if(at>L[j])at=0;ln[j].start=cc_base[j];ln[j].at=(unsigned short)(cc_base[j]+at);ln[j].end=(unsigned short)(cc_base[j]+L[j]+1u);}}
         else{for(j=0;j<16u;++j){unsigned d=((unsigned)L[j]+1u)>>1;if(d<2u)d=2u;rs[j]=cc_bstd[j]+d;}}
         for(;i<n;){
            float xi=x[i],wet=0.0f,side=0.0f,g=1.0f;
            if(run_hq){
                CC_TANK(CC_LN,xi*CC_SCALE);
            }else{float u=0.0f;float hs[3];unsigned odd=frost_dr_in(&rt,xi,&u);
                if(odd){float in=u*CC_SCALE;CC_TANK(CC_LS,in);if(++t==CC_W)t=0;}
                hs[0]=sh0;hs[1]=sh1;hs[2]=sh2;
                wet=frost_dr_out(rt.a,wet,odd);
                if(st){side=frost_dr_out(hs,side,odd);sh0=hs[0];sh1=hs[1];sh2=hs[2];}
            }
            wet*=CC_UNSCALE;
            if(wet>1.0f)wet=1.0f;if(wet< -1.0f)wet=-1.0f;
            /* SubTight: subtract the wet low-passed by four one-poles at 0.75 (0.256 at DC) */
            s0=CC_SUBP*s0+CC_SUB*wet;s1=CC_SUBP*s1+s0;s2=CC_SUBP*s2+s1;s3=CC_SUBP*s3+s2;
            wet-=s3;
            if(fade){g=(float)fade*(1.0f/(float)CC_FADE);--fade;}
            y[i]=xi+mix*(g*wet-xi);
            if(st){sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*g*side*CC_UNSCALE;++sq;}
            ++i;
            if(g<1.0f && !fade){s->clear=0;break;}   /* faded out: clear for the new SELECT / QUALITY */
         }
         if(st){frost_side_pos=sq;frost_side_used=1;}
         if(s0<CC_QUIET && s0> -CC_QUIET)s0=0.0f;if(s1<CC_QUIET && s1> -CC_QUIET)s1=0.0f;
         if(s2<CC_QUIET && s2> -CC_QUIET)s2=0.0f;if(s3<CC_QUIET && s3> -CC_QUIET)s3=0.0f;
         s->fade=(unsigned char)fade;s->pm=pm;s->t=t;m->rate=rt;s->sh[0]=sh0;s->sh[1]=sh1;s->sh[2]=sh2;
         s->fb[0]=fb0;s->fb[1]=fb1;s->fb[2]=fb2;s->fb[3]=fb3;
         s->st[0]=s0;s->st[1]=s1;s->st[2]=s2;s->st[3]=s3;
         if(run_hq)for(j=0;j<16u;++j)s->pos[j]=(unsigned short)(ln[j].at-cc_base[j]);}
    }
}
FROST_HOT FROST_NOINLINE CLEARCOAT_OVL float frost_clearcoat_sample(FrostClearcoat *s,float x,const float *p)
{float y;frost_clearcoat_block(s,&x,&y,1u,p,0);return y;}

#undef CLEARCOAT_OVL
#undef frost_clearcoat_block
#undef frost_clearcoat_sample

/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the code above is the ring part
 * (module clearcoat_ring), loaded only while a tail delay shares the ring with an owner; the small module clearcoat below is
 * main's code before tail delays, text unchanged but for the names in brackets [CC_LS_SMALL], so its size stays
 * main's whatever the compiler. Host builds have only the code above (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
#define CC_SM 0x3FFFu
#define CC_LS_SMALL(j,in) (cc_wr(b,(cc_bstd[j]-t)&CC_SM,(in)),(float)b[(rs[j]-t)&CC_SM])   /* main's CC_LS */
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat) void frost_clearcoat_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostClearcoat *s=(FrostClearcoat *)state;FrostDelay *m=s->ring;int16_t *b=m->line.pcm;unsigned i=0;
    const unsigned st=frost_side_on();   /* stereo output: also write the side (engine/stereo.h) */
    const float mix=p[1]*0.01f;
    const unsigned hq=p[3]>0.5f;         /* QUALITY: 0 STD (24,000 Hz core), 1 HQ (48,000 Hz) */
    unsigned want=(unsigned)(p[0]+0.5f);
    (void)p_start;
    if(want>FROST_CLEARCOAT_SELECTS-1u)want=FROST_CLEARCOAT_SELECTS-1u;
    while(i<n){
        if(s->clear<CC_CLEAR){
            /* Reset, SELECT or QUALITY change: clear the ring in pieces, dry only meanwhile. */
            uint32_t *w=(uint32_t *)(void *)b;unsigned k=n-i,from,to,j;
            if(!s->clear){s->pm=0.0f;s->fade=0;s->t=0;frost_dr_reset(&m->rate);for(j=0;j<3u;++j)s->sh[j]=0.0f;
                for(j=0;j<4u;++j){s->fb[j]=0.0f;s->st[j]=0.0f;}for(j=0;j<16u;++j)s->pos[j]=0;}
            s->sel=(unsigned char)want;s->hq=(unsigned char)hq;
            if(k>CC_CLEAR-s->clear)k=CC_CLEAR-s->clear;
            from=s->clear*CC_CLEAR_STEP;to=(s->clear+k)*CC_CLEAR_STEP;if(to>(CC_N+1u)/2u)to=(CC_N+1u)/2u;
            for(j=from;j<to;++j)w[j]=0u;
            s->clear+=k;
            for(j=0;j<k;++j,++i){y[i]=x[i]-mix*x[i];if(st)frost_side_write(0.0f);}
            continue;
        }
        if((want!=s->sel || hq!=s->hq) && !s->fade)s->fade=(unsigned char)CC_FADE;
        {const unsigned short *L=cc_len[s->sel];CcLine ln[16];unsigned rs[16],j,fade=s->fade,t=s->t;
         const unsigned run_hq=s->hq;
         float fb0=s->fb[0],fb1=s->fb[1],fb2=s->fb[2],fb3=s->fb[3],pm=s->pm;
         float s0=s->st[0],s1=s->st[1],s2=s->st[2],s3=s->st[3];
         FrostDelayRate rt=m->rate;float sh0=s->sh[0],sh1=s->sh[1],sh2=s->sh[2];
         float *sd=frost_side;unsigned sq=frost_side_pos;
         if(run_hq){for(j=0;j<16u;++j){unsigned at=s->pos[j];if(at>L[j])at=0;ln[j].start=cc_base[j];ln[j].at=(unsigned short)(cc_base[j]+at);ln[j].end=(unsigned short)(cc_base[j]+L[j]+1u);}}
         else{for(j=0;j<16u;++j){unsigned d=((unsigned)L[j]+1u)>>1;if(d<2u)d=2u;rs[j]=cc_bstd[j]+d;}}
         for(;i<n;){
            float xi=x[i],wet=0.0f,side=0.0f,g=1.0f;
            if(run_hq){
                CC_TANK(CC_LN,xi*CC_SCALE);
            }else{float u=0.0f;float hs[3];unsigned odd=frost_dr_in(&rt,xi,&u);
                if(odd){float in=u*CC_SCALE;CC_TANK(CC_LS_SMALL,in);++t;}
                hs[0]=sh0;hs[1]=sh1;hs[2]=sh2;
                wet=frost_dr_out(rt.a,wet,odd);
                if(st){side=frost_dr_out(hs,side,odd);sh0=hs[0];sh1=hs[1];sh2=hs[2];}
            }
            wet*=CC_UNSCALE;
            if(wet>1.0f)wet=1.0f;if(wet< -1.0f)wet=-1.0f;
            /* SubTight: subtract the wet low-passed by four one-poles at 0.75 (0.256 at DC) */
            s0=CC_SUBP*s0+CC_SUB*wet;s1=CC_SUBP*s1+s0;s2=CC_SUBP*s2+s1;s3=CC_SUBP*s3+s2;
            wet-=s3;
            if(fade){g=(float)fade*(1.0f/(float)CC_FADE);--fade;}
            y[i]=xi+mix*(g*wet-xi);
            if(st){sd[sq&(FROST_SIDE_BLOCK-1u)]=mix*g*side*CC_UNSCALE;++sq;}
            ++i;
            if(g<1.0f && !fade){s->clear=0;break;}   /* faded out: clear for the new SELECT / QUALITY */
         }
         if(st){frost_side_pos=sq;frost_side_used=1;}
         if(s0<CC_QUIET && s0> -CC_QUIET)s0=0.0f;if(s1<CC_QUIET && s1> -CC_QUIET)s1=0.0f;
         if(s2<CC_QUIET && s2> -CC_QUIET)s2=0.0f;if(s3<CC_QUIET && s3> -CC_QUIET)s3=0.0f;
         s->fade=(unsigned char)fade;s->pm=pm;s->t=t;m->rate=rt;s->sh[0]=sh0;s->sh[1]=sh1;s->sh[2]=sh2;
         s->fb[0]=fb0;s->fb[1]=fb1;s->fb[2]=fb2;s->fb[3]=fb3;
         s->st[0]=s0;s->st[1]=s1;s->st[2]=s2;s->st[3]=s3;
         if(run_hq)for(j=0;j<16u;++j)s->pos[j]=(unsigned short)(ln[j].at-cc_base[j]);}
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(clearcoat) float frost_clearcoat_sample(FrostClearcoat *s,float x,const float *p)
{float y;frost_clearcoat_block(s,&x,&y,1u,p,0);return y;}

#endif
#include "../../engine/overlay_far_off.h"
