/* ARM Cortex-M4 instruction-count bench: SHIMMER (and REVERSE, kind 3; LOFI, kinds 4 mono / 5 stereo; DUCKVERB, 6 / 7; CLEARCOAT, 8 / 9; DUALECHO, 13 / 14) against TAPE, both through their
 * settled block entries on 64-sample blocks (tools/shimmer_arm_bench.py runs it in the
 * Unicorn emulator). Emulator instruction counts, NOT pedal cycles: the pedal's
 * slot-load meter decides. Compiled with the firmware's flags and overlay placement. */
#define FROST_CONTROL_SCHEDULER 1
#define FROST_LARGE_CODE 1
#define FROST_OVERLAYS 1
#include "effects/common/frost_dsp.c"
#include "effects/tape/tape.c"
#include "effects/shimmer/shimmer.c"
#include "effects/reverse/reverse.c"
#include "effects/lofi/lofi.c"
#include "effects/duckverb/duckverb.c"
#include "effects/clearcoat/clearcoat.c"
#include "effects/clipper/clipper.c"
#include "effects/doubler/doubler.c"
#include "effects/dualecho/dualecho.c"
#include "effects/octavia/octavia.c"
#include "effects/slicer/slicer.c"
#include "effects/opto/opto.c"
#include "effects/bassamp/bassamp.c"
#include "effects/suboct/suboct.c"
#include "effects/basswah/basswah.c"
/* engine/stereo.h state (engine/effect.c on the pedal); bench_stereo 1 renders the side too */
static float bench_side[FROST_SIDE_BLOCK];
float *frost_side=bench_side;
unsigned frost_side_pos,frost_side_used,frost_stereo_output,frost_side_route_ok=1u,frost_side_slot=255u;
static FrostDelay bench_ring;
static FrostTape bench_tape;
static FrostShimmer bench_shim;
static FrostReverse bench_rev;
static FrostLofi bench_lofi;
static FrostDuckverb bench_duck;
static FrostClearcoat bench_cc;
static FrostClipper bench_clip;   /* CLIPPER, kind 10 (mono, no workspace) */
static FrostModulation bench_mod;static FrostDoubler bench_dbl;   /* DOUBLER, kinds 11 mono / 12 stereo */
static FrostDualEcho bench_dual;   /* DUALECHO, kinds 13 mono / 14 stereo */
static FrostOctavia bench_oct;static FrostSlicer bench_slc;static FrostOpto bench_opt;   /* OCTAVIA 15, SLICER 16 mono / 17 stereo, OPTO 18 */
static FrostBassAmp bench_ba;static FrostSubOct bench_so;static FrostBassWah bench_bw;   /* BASSAMP 19 (22: a tone knob turning), SUBOCT 20, BASSWAH 21 (mono) */
float bench_x[64],bench_y[64],bench_p[8];
uint32_t bench_rng=1u;unsigned bench_t;
void *memset(void *d,int c,unsigned n){unsigned char *p=d;while(n--)*p++=(unsigned char)c;return d;}
void *memcpy(void *d,const void *s,unsigned n){unsigned char *p=d;const unsigned char *q=s;while(n--)*p++=*q++;return d;}
void bench_reset(unsigned k)
{
    bench_t=0;bench_rng=1u;
    if(k==0){bench_tape.ring=&bench_ring;frost_tape_reset(&bench_tape);}
    else if(k==3){bench_rev.ring=&bench_ring;frost_reverse_reset(&bench_rev);}
    else if(k==4||k==5){bench_lofi.ring=&bench_ring;frost_lofi_reset(&bench_lofi);}
    else if(k==6||k==7){bench_duck.ring=&bench_ring;frost_duckverb_reset(&bench_duck);}
    else if(k==8||k==9){bench_cc.ring=&bench_ring;frost_clearcoat_reset(&bench_cc);}
    else if(k==10)frost_clipper_reset(&bench_clip);
    else if(k==11||k==12){bench_dbl.ring=&bench_mod;frost_doubler_reset(&bench_dbl);}
    else if(k==13||k==14){bench_dual.ring=&bench_ring;frost_dualecho_reset(&bench_dual);}
    else if(k==15)frost_octavia_reset(&bench_oct);
    else if(k==16||k==17)frost_slicer_reset(&bench_slc);
    else if(k==18)frost_opto_reset(&bench_opt);
    else if(k==19||k==22)frost_bassamp_reset(&bench_ba);
    else if(k==20)frost_suboct_reset(&bench_so);
    else if(k==21)frost_basswah_reset(&bench_bw);
    else{bench_shim.ring=&bench_ring;frost_shimmer_reset(&bench_shim);}
}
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
    frost_stereo_output=k==2u||k==5u||k==7u||k==9u||k==12u||k==14u||k==17u;frost_side_begin();
    if(k==0)frost_tape_block(&bench_tape,bench_x,bench_y,64u,bench_p,0);
    else if(k==3)frost_reverse_block(&bench_rev,bench_x,bench_y,64u,bench_p,0);
    else if(k==4||k==5)frost_lofi_block(&bench_lofi,bench_x,bench_y,64u,bench_p,0);
    else if(k==6||k==7)frost_duckverb_block(&bench_duck,bench_x,bench_y,64u,bench_p,0);
    else if(k==8||k==9)frost_clearcoat_block(&bench_cc,bench_x,bench_y,64u,bench_p,0);
    else if(k==10)frost_clipper_block(&bench_clip,bench_x,bench_y,64u,bench_p,0);
    else if(k==11||k==12)frost_doubler_block(&bench_dbl,bench_x,bench_y,64u,bench_p,0);
    else if(k==13||k==14)frost_dualecho_block(&bench_dual,bench_x,bench_y,64u,bench_p,0);
    else if(k==15)frost_octavia_block(&bench_oct,bench_x,bench_y,64u,bench_p,0);
    else if(k==16||k==17)frost_slicer_block(&bench_slc,bench_x,bench_y,64u,bench_p,0);
    else if(k==18)frost_opto_block(&bench_opt,bench_x,bench_y,64u,bench_p,0);
    else if(k==19)frost_bassamp_block(&bench_ba,bench_x,bench_y,64u,bench_p,0);
    else if(k==22){bench_p[2]=bench_p[2]==80.0f?81.0f:80.0f;frost_bassamp_block(&bench_ba,bench_x,bench_y,64u,bench_p,0);}   /* BASS turning: the EQ recomputed every block */
    else if(k==20)frost_suboct_block(&bench_so,bench_x,bench_y,64u,bench_p,0);
    else if(k==21)frost_basswah_block(&bench_bw,bench_x,bench_y,64u,bench_p,0);
    else frost_shimmer_block(&bench_shim,bench_x,bench_y,64u,bench_p,0);
}
void _start(void){for(;;);}
