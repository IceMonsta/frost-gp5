/* ARM Cortex-M4 instruction-count bench for SPACE (RV-6, int16 storage) by MODE, through
 * frost_16_rv6_block on 64-sample blocks (tools/space_arm_bench.py runs it in the Unicorn
 * emulator for the working tree and a Git revision). Emulator instruction counts, NOT pedal
 * cycles: the pedal's slot-load meter decides. Compiled with the firmware's flags. */
#define FROST_CONTROL_SCHEDULER 1
#define FROST_LARGE_CODE 1
#define FROST_OVERLAYS 1
#define FROST_REVERB_INT16 1
#include "effects/common/frost_dsp.c"
#include "effects/reverb/reverb.c"
#include "effects/reverbs/reverbs.c"
#include "effects/reverb/reverb16.c"
#include "effects/reverbs/reverbs16.c"
static FrostReverb16 bench_ws;
static FrostReverbModel16 bench_rv;
float bench_x[64],bench_y[64],bench_p[8];
uint32_t bench_rng=1u;unsigned bench_t;
void *memset(void *d,int c,unsigned n){unsigned char *p=d;while(n--)*p++=(unsigned char)c;return d;}
void *memcpy(void *d,const void *s,unsigned n){unsigned char *p=d;const unsigned char *q=s;while(n--)*p++=*q++;return d;}
void bench_reset(unsigned k)
{
    (void)k;memset(&bench_ws,0,sizeof bench_ws);bench_t=0;bench_rng=1u;
    bench_rv.ws=&bench_ws;frost_16_rv6_reset(&bench_rv);
}
/* kind 0: silence, 1: low chord (E2 B2 E3), 2: the chord plus a pick-like noise burst every 0.4 s. */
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
void bench_block(unsigned k){(void)k;frost_16_rv6_block(&bench_rv,bench_x,bench_y,64u,bench_p);}
void _start(void){for(;;);}
