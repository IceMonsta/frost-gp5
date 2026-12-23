/* ========================================
 *  BASSDRV: adapted from Airwindows BassDrive
 *  Copyright (c) 2016 airwindows, Airwindows uses the MIT license
 *  (Chris Johnson; full license text in THIRD_PARTY_NOTICES.md)
 * ======================================== */
#include "bassdrv.h"
#include <string.h>
#include <stddef.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

void frost_bassdrv_reset(FrostBassdrv *s){memset(s,0,sizeof(*s));}

/* sin(x) with x clamped to +/- pi/2: the original's "bridge rectifier" soft clip. Odd
 * degree-7 fit, within 1.3e-6 of the sine and never above 1 on the clamped range. */
static inline __attribute__((always_inline)) float bd_clip(float x)
{float t2;x=x>1.57079633f?1.57079633f:x;x=x< -1.57079633f?-1.57079633f:x;t2=x*x;
 return x*(0.999993529f+t2*(-0.166639825f+t2*(0.00829997840f+t2*-0.000182227177f)));}
/* The last clip also bounds the output: held to +/-1 against float rounding. */
static inline __attribute__((always_inline)) float bd_clip_out(float x)
{float r=bd_clip(x);r=r>1.0f?1.0f:r;return r< -1.0f?-1.0f:r;}
static inline __attribute__((always_inline)) float bd_flush(float v){return (v<1e-15f && v>-1e-15f)?0.0f:v;}
/* Pole-free sections k (1 +/- 2 z^-1 + z^-2): two input states, nothing to decay. */
static inline __attribute__((always_inline)) float bd_dc(float *z,float x)
{float y=x-2.0f*z[0]+z[1];z[1]=z[0];z[0]=x;return y;}
static inline __attribute__((always_inline)) float bd_ny(float *z,float x)
{float y=x+2.0f*z[0]+z[1];z[1]=z[0];z[0]=x;return y;}
/* Second-order sections, transposed direct form II, symmetric numerator (k, b1, k):
 * y = k x + z0; z0 = b1 x + a1 y + z1; z1 = k x + a2 y. Denormals are cleared every 64
 * samples (bd_flush_all), not here. bd_t2u: k = 1. bd_t2z: b1 = 0. */
static inline __attribute__((always_inline)) float bd_t2u(float *z,float x,float b1,float a1,float a2)
{float y=x+z[0];z[0]=b1*x+a1*y+z[1];z[1]=x+a2*y;return y;}
static inline __attribute__((always_inline)) float bd_t2z(float *z,float x,float k,float a1,float a2)
{float kx=k*x,y=kx+z[0];z[0]=a1*y+z[1];z[1]=kx+a2*y;return y;}
/* 48 kHz: the poles and zeros below moved to the same frequencies, with the gain matched at each band's peak. */
#define BD_PRES_GAIN 0.914718975f*
#define BD_HIGH_GAIN 1.03381286f*
/* PRESENCE and HIGH: the original's band filters exactly, (i0 + i6) + a (i1 + i5) - (i2 + i4)
 * - 2 a i3 over 1 - c5 z^-1 - c4 z^-2 - c3 z^-3 - c2 z^-4, factored (in double) into three
 * sections, in the original's two banks that take turns sample by sample. */
static inline __attribute__((always_inline)) float bd_presence(float (*z)[2],float x)
{x=BD_PRES_GAIN bd_dc(z[0],x);x=bd_t2u(z[1],x,1.73205081f,-0.0546491853f,-0.536777695f);
 return bd_t2u(z[2],x,2.0f,0.915753371f,-0.583824776f);}
static inline __attribute__((always_inline)) float bd_high(float (*z)[2],float x)
{x=BD_HIGH_GAIN bd_t2u(z[0],x,-0.716735899f,0.687634297f,-0.442152718f);x=bd_t2u(z[1],x,-2.0f,1.5831151f,-0.70876895f);
 return bd_ny(z[2],x);}
/* MID and LOW at the full rate, one bank: the same poles and zeros moved from the half-rate
 * banks (square roots, keeping the audible image), gain matched at the band's peak; within
 * about 0.5 dB of the original where the band is within 20 dB of its peak (host test). */
static inline __attribute__((always_inline)) float bd_mid(float (*z)[2],float x)
{x=bd_t2z(z[0],x,2.13970666f,1.80733141f,-0.829617655f);x=bd_dc(z[1],x);
 return bd_t2u(z[2],x,-1.81628635f,1.97384294f,-0.97430113f);}
static inline __attribute__((always_inline)) float bd_low(float (*z)[2],float x)
{x=2.03498994f*bd_dc(z[0],x);x=bd_t2z(z[1],x,1.0f,1.99325192f,-0.99328991f);
 return bd_t2u(z[2],x,-1.98288972f,1.96789093f,-0.968727165f);}
/* Every 64 samples (by the sample count, so any block size gives the same output): the
 * recursive states too small to hear go to exact zero, so silence stays silence and no
 * state sits in the denormal range. */
typedef char bd_states_in_a_row[offsetof(FrostBassdrv,count)==36u*sizeof(float)?1:-1];
static FROST_NOINLINE FROST_OVL(bassdrv) void bd_flush_all(FrostBassdrv *s)
{float *v=&s->pres[0][0][0];unsigned i;   /* pres, high, mid, low: 36 floats in a row */
 for(i=0;i<36u;++i)v[i]=bd_flush(v[i]);}
static inline __attribute__((always_inline)) float bd_step(FrostBassdrv *s,unsigned fl,float xi,float presence,float high,float mid,float low,float drive,float level)
{float sum=bd_clip(bd_presence(s->pres[fl],xi*presence));
 sum+=bd_clip(bd_high(s->high[fl],bd_clip(xi*high)*high));
 sum+=bd_mid(s->mid,bd_clip(xi*mid)*mid);
 sum+=bd_low(s->low,bd_clip(xi*low)*low);
 return level*bd_clip_out(sum*drive);}

FROST_HOT FROST_NOINLINE FROST_OVL(bassdrv) void frost_bassdrv_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostBassdrv *s=(FrostBassdrv *)state;unsigned i=0,cnt=s->count;
    const float A=frost_clampf(p[0]*0.01f,0.0f,1.0f),B=frost_clampf(p[1]*0.01f,0.0f,1.0f),C=frost_clampf(p[2]*0.01f,0.0f,1.0f),
        D=frost_clampf(p[3]*0.01f,0.0f,1.0f),E=frost_clampf(p[4]*0.01f,0.0f,1.0f);
    const float presence=A*A*A*A*A*8.0f,high=B*B*B*4.0f,mid=C*C,low=D*0.25f,drive=E*2.0f,level=frost_clampf(p[5]*0.02f,0.0f,2.0f);
    (void)p_start;
    for(;i<n;++i){
        y[i]=bd_step(s,cnt&1u,x[i],presence,high,mid,low,drive,level);
        if(!(++cnt&63u))bd_flush_all(s);
    }
    s->count=cnt;
}
FROST_NOINLINE FROST_OVL(bassdrv) float frost_bassdrv_sample(FrostBassdrv *s,float x,const float *p)
{float y;frost_bassdrv_block(s,&x,&y,1u,p,0);return y;}

#include "../../engine/overlay_far_off.h"
