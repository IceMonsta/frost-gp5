/* ARM Cortex-M4 instruction-count bench for the plain REVERB block kernel
 * (tools/reverb_arm_bench.py runs it in the Unicorn emulator, before/after).
 * Same method as tools/shimmer_arm_bench.c: firmware flags, 64-sample blocks
 * fed to frost_reverb16_block in the 16-sample chunks the chain uses.
 * Emulator instruction counts, NOT pedal cycles: the slot-load meter decides. */
#define FROST_CONTROL_SCHEDULER 1
#define FROST_LARGE_CODE 1
#define FROST_REVERB_INT16 1
#include "effects/common/frost_dsp.c"
#include "effects/reverb/reverb.c"
#include "effects/reverb/reverb16.c"
static FrostReverb16 bench_ws;
float bench_x[64],bench_y[64],bench_p[4];
uint32_t bench_rng=1u;unsigned bench_t;
void *memset(void *d,int c,unsigned n){unsigned char *p=d;while(n--)*p++=(unsigned char)c;return d;}
void *memcpy(void *d,const void *s,unsigned n){unsigned char *p=d;const unsigned char *q=s;while(n--)*p++=*q++;return d;}
void bench_reset(unsigned k)
{(void)k;bench_t=0;bench_rng=1u;frost_reverb16_reset(&bench_ws);}
/* kind 0: silence, 1: low chord, 2: the chord plus a pick-like noise burst every 0.4 s. */
void bench_fill(unsigned kind)
{
    unsigned i;
    for(i=0;i<64u;++i,++bench_t){
        float v=0.0f;
        if(kind){
            float t=(float)bench_t*(1.0f/48000.0f),a=82.41f*t,b=123.47f*t,c=164.81f*t;
            v=0.12f*(frost_sin01(a-(float)(int)a)+0.8f*frost_sin01(b-(float)(int)b)+0.6f*frost_sin01(c-(float)(int)c));
            if(kind==2 && bench_t%17640u<200u){bench_rng=bench_rng*1664525u+1013904223u;v+=0.2f*((float)(int32_t)bench_rng*(1.0f/2147483648.0f));}
        }
        bench_x[i]=v;
    }
}
void bench_block(unsigned k)
{
    float pp[16][4];unsigned base,j;
    (void)k;
    for(j=0;j<16u;++j){pp[j][0]=bench_p[0];pp[j][1]=bench_p[1];pp[j][2]=bench_p[2];pp[j][3]=bench_p[3];}
    for(base=0;base<64u;base+=16u)
        frost_reverb16_block(&bench_ws,bench_x+base,bench_y+base,16u,(const float (*)[4])pp);
}
void _start(void){for(;;);}
