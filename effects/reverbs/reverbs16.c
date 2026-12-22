/* Compact alternate backend. Original legacy helpers/callers remain intact. */
#include "reverbs16.h"
#include <stddef.h>
#include <stdint.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../reverb/voicing.h"
#include "../delay/delay.h"   /* FROST_DR_POLE */
/* ---------------- RV-6-style family --------------------------------------
 * Four-line feedback delay network with a Householder (orthogonal) mixing
 * matrix, per-line damping and per-line gains set from a target RT60
 * (g = 10^(-3 L / (fs RT))), preceded by Schroeder allpass diffusers.
 * ROOM: short lines, 0.3..2 s. HALL: longest lines, 1..8 s. PLATE: four
 * dense diffusers, brighter damping, 0.7..5 s. MOD: hall lines with two
 * slowly modulated read taps (chorused tail). (A fifth mode, SHIMMER, was removed on
 * 2026-12-12: effects/shimmer does that sound. Presets that used it load as HALL.)
 * MIX is the reverb's level (direct sound stays at unity, as SPRING's MIX); TONE damping
 * 1.5..12 kHz, higher = brighter; TIME sets RT60 within the mode range. */
typedef struct { unsigned short fdn[4],ap[4]; float rt_min,rt_log2,ap_gain,tone,mod; } Rv6Mode16;
const Rv6Mode16 rv6_modes16[FROST_RV6_MODES]={
    {{293,401,499,587},{113,157,0,0},0.3f,2.737f,0.6f,0.8f,0.0f},
    {{1009,1151,1291,1373},{149,211,0,0},1.0f,3.0f,0.6f,1.0f,0.0f},
    {{659,773,887,1013},{89,127,163,211},0.7f,2.837f,0.7f,1.5f,0.0f},
    {{1009,1151,1291,1373},{149,211,0,0},1.0f,3.0f,0.6f,1.0f,6.0f}};
/* Nine slots (2026-12-01): ROOM, HALL, PLATE and MOD run the wet network at 22,050 Hz
 * (frost_16_rv6_block -> r16_rv6_half): the input is low-passed (0.25/0.5/0.25) and
 * halved, every line is about half as long (primes near fdn/2, ap/2: same delay in
 * seconds), every coefficient is set for the half rate, and the wet output is linearly
 * interpolated back to 44,100 Hz and mixed with the untouched dry signal. About half the
 * cost; the tail loses the octave above ~10 kHz. */
#ifndef FROST_RV6_PLATE_HALF_TONE
#define FROST_RV6_PLATE_HALF_TONE 1.0f   /* 0.7 and 0.5 tried: the whole tail decayed faster (2026-12-01) */
#endif
typedef struct { unsigned short fdn[4],ap[4]; float tone,rt; } Rv6Half16;   /* tone: TONE cutoff factor, rt: decay-time factor at the half rate */
const Rv6Half16 rv6_half16[FROST_RV6_MODES]={
#ifndef FROST_NATIVE_48K
    {{149,199,251,293},{59,79,0,0},1.0f,1.0f},
    {{503,577,647,683},{73,107,0,0},1.0f,1.0f},
    {{331,389,443,509},{43,61,83,107},FROST_RV6_PLATE_HALF_TONE,1.04f},   /* rt: half rate decays lows ~8% faster, mids right; 1.04 splits it */
    {{503,577,647,683},{73,107,0,0},1.0f,1.0f}};
#else
    {{163,223,271,317},{61,83,0,0},1.0f,1.0f},
    {{547,631,701,743},{79,113,0,0},1.0f,1.0f},
    {{359,421,479,557},{47,67,89,113},FROST_RV6_PLATE_HALF_TONE,1.04f},   /* rt: half rate decays lows ~8% faster, mids right; 1.04 splits it */
    {{547,631,701,743},{79,113,0,0},1.0f,1.0f}};
#endif
unsigned frost_16_rv6_mode_samples(unsigned mode)
{
    unsigned i,n=0;if(mode>=FROST_RV6_MODES)return 0;
    for(i=0;i<4;++i)n+=rv6_modes16[mode].fdn[i]+rv6_modes16[mode].ap[i];
    return n;
}
void r16_model_clear(FrostReverbModelState *m)
{/* Reverse traversal also prevents GCC from merging this helper with the
   * frozen boot-region model_clear (its original callers must stay intact). */
 unsigned i;for(i=FROST_REVERB_MODEL_LINES;i;){--i;m->position[i]=m->valid[i]=0;}
 for(i=32;i;)m->z[--i]=0.0f;m->index=0;}
void frost_16_rv6_reset(FrostReverbModel16 *s){if(s->ws){r16_model_clear(&s->ws->model);s->ws->model.mode=255u;for(unsigned i=0;i<12;++i)s->ws->error[i]=0.0f;}}
/* Always inlined (never emitted out of line: no new boot-region code). */
#define R16_FINLINE static inline __attribute__((always_inline))
/* 27b: no fused multiply-add contraction in the target RV-6 code, so the
 * target evaluates exactly the IEEE single-precision operations written here
 * (as the host does). The host test proves the block/steady paths bitwise
 * equal to the per-sample reference under these rules. Versus 26b (whose
 * compiler fused some products) RV-6 output differs only by rounding. */
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize("fp-contract=off")
#endif
/* 27b: one RV-6 body for both forms. frost_16_rv6_block(s,x,out,n,p) produces,
 * bit for bit, what n successive per-sample calls with the same p produce (the
 * original per-sample implementation is kept as a host-only reference and
 * compared bitwise by the tests). Mode/TIME caches can only change on a block's
 * first sample because p is constant, so they are handled once; tone and HP
 * coefficients are pure functions of constants and are hoisted.
 * Validity counters are replaced by zero-filling the mode's memory whenever the
 * model is cleared (reset or mode change): a read of a never-written slot then
 * returns the same +0.0f the counter check returned (no RV-6 read uses delay 0
 * or a delay beyond its line), so outputs are identical. */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA float r16_rv6_get(const int16_t *b,unsigned pos,unsigned length,unsigned delay)
{if(!delay)return 0.0f;return frost_rv16f_get(b[pos>=delay?pos-delay:pos+length-delay]);}
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_NOINLINE FROST_COLD float r16_rv6_get_frac(const int16_t *b,unsigned pos,unsigned length,float delay)
{
    unsigned d=(unsigned)delay;float f=delay-(float)d,a=r16_rv6_get(b,pos,length,d);
    return a+f*(r16_rv6_get(b,pos,length,d+1u)-a);
}
/* MOD chorused read tap (out of line). */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_NOINLINE FROST_COLD float r16_rv6_mod_read(const int16_t *b,unsigned pos,unsigned length,float mod,float phase)
{return r16_rv6_get_frac(b,pos,length,(float)length-1.0f-mod*(1.0f+frost_sin01(phase)));}
/* Steady body for every mode (32f MOD chorused taps).
 * ROOM/HALL/PLATE (no modulated taps): every line is read exactly at
 * its length, i.e. at the slot about to be written, so each sample reads and
 * then writes the same slot of each line, as the per-sample reference does.
 * 28a: the block is cut into stretches in which no line wraps; inside a
 * stretch every line is a plain array indexed by k (no wrap tests, no copies).
 * Same arithmetic, same order, same railed stores: bit-identical. */
/* Bit-exact frost_rail(v,8.0f) on the IEEE bits: |v|>8 (finite or infinite)
 * becomes +/-8 with v's sign; NaN, +/-0 and |v|<=8 pass unchanged. Integer
 * compares avoid the FPU compare/status transfers of the float form. */
R16_FINLINE uint32_t r16_rv6_rail_bits(uint32_t u)
{uint32_t a=u&0x7fffffffu;if(a>0x41000000u && a<=0x7f800000u)u=(u&0x80000000u)|0x41000000u;return u;}
typedef union { float f; uint32_t u; } Rv6Bits16;
R16_FINLINE float r16_rv6_rail(float v)
{Rv6Bits16 w;w.f=v;w.u=r16_rv6_rail_bits(w.u);return w.f;}
FROST_HOT FROST_CORE FROST_NOINLINE FROST_DSP_RAM_NOFMA FROST_COLD void r16_rv6_steady(int16_t *samples,const unsigned *offs,const unsigned *len,unsigned lines,
                                               unsigned *pos,float *z,float *error,float a,float ap_gain,float hp60,float lvl,
                                               const float *x,float *out,unsigned count,float mod,
                                               float send_a,float bass_a,float rate)
{
    float l0=z[0],l1=z[1],l2=z[2],l3=z[3],g0=z[4],g1=z[5],g2=z[6],g3=z[7],h=z[15];
    int16_t *ap[4];unsigned base,n,i,k,nap=lines-4u;
    for(base=0;base<count;base+=n){
        int16_t *f0,*f1,*f2,*f3;const float *xs=x+base;float *os=out+base;
        n=count-base;
        for(i=0;i<lines;++i)if(len[i]-pos[i]<n)n=len[i]-pos[i];   /* >=1: pos<len */
        f0=samples+offs[0]+pos[0];f1=samples+offs[1]+pos[1];
        f2=samples+offs[2]+pos[2];f3=samples+offs[3]+pos[3];
        for(i=0;i<nap;++i)ap[i]=samples+offs[4+i]+pos[4+i];
        for(k=0;k<n;++k){
            float in=0.35f*xs[k],r0,r1,r2,r3,sum,wet;
            in=frost_hp(&z[17],frost_hp(&z[16],in,send_a),send_a);   /* frost_reverb_send at this rate */
            for(i=0;i<nap;++i){float d=frost_rv16f_get(ap[i][k]),y=d-ap_gain*in;ap[i][k]=frost_rv16f_put(r16_rv6_rail(in+ap_gain*y),&error[4+i]);in=y;}
            /* 32f MOD: lines 0 and 2 read at their chorused fractional delay,
             * from the slot about to be written (same reads as the old
             * per-sample MOD loop); other lines and modes read at length. */
            r0=frost_lp(&l0,mod!=0.0f?r16_rv6_mod_read(samples+offs[0],pos[0]+k,len[0],mod,z[10]):frost_rv16f_get(f0[k]),a)*g0;
            r1=frost_lp(&l1,frost_rv16f_get(f1[k]),a)*g1;
            r2=frost_lp(&l2,mod!=0.0f?r16_rv6_mod_read(samples+offs[2],pos[2]+k,len[2],mod,z[11]):frost_rv16f_get(f2[k]),a)*g2;
            r3=frost_lp(&l3,frost_rv16f_get(f3[k]),a)*g3;
            {
                r0-=(1.0f-g0)*frost_lp(&z[18],r0,bass_a);r1-=(1.0f-g1)*frost_lp(&z[19],r1,bass_a);   /* frost_reverb_bass */
                r2-=(1.0f-g2)*frost_lp(&z[20],r2,bass_a);r3-=(1.0f-g3)*frost_lp(&z[21],r3,bass_a);
            }
            if(mod!=0.0f){z[10]=frost_phase_advance(z[10],0.7f*rate);z[11]=frost_phase_advance(z[11],0.93f*rate);}
            sum=0.5f*(r0+r1+r2+r3);
            f0[k]=frost_rv16f_put(r16_rv6_rail(r0-sum+in),&error[0]);f1[k]=frost_rv16f_put(r16_rv6_rail(r1-sum+in),&error[1]);
            f2[k]=frost_rv16f_put(r16_rv6_rail(r2-sum+in),&error[2]);f3[k]=frost_rv16f_put(r16_rv6_rail(r3-sum+in),&error[3]);
            wet=0.6f*(r0-r1+r2-r3);
            wet=frost_hp(&h,wet,hp60);
            os[k]=r16_rv6_rail(xs[k]+lvl*wet);   /* 31o: == frost_rail(v,8.0f) */
        }
        for(i=0;i<lines;++i){pos[i]+=n;if(pos[i]==len[i])pos[i]=0;}
    }
    z[0]=l0;z[1]=l1;z[2]=l2;z[3]=l3;z[15]=h;
}
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(FROST_OVERLAYS) && defined(FROST_LARGE_CODE)
#define FROST_RV6_BATCH_CLEAR 1
/* The fresh-block setup stays inside this LARGE-resident body. Calls into
 * flash code (model clear, memcpy, memset, a clear helper) each cost about
 * 3.4k extra cycles on the pedal after TS/KLON/BD2 route changes. The empty
 * asm keeps GCC from turning these short loops back into library calls. */
#define R16_RV6_KEEP_LOOP() __asm__("")
#else
#define R16_RV6_KEEP_LOOP() ((void)0)
#endif
/* Never called: the room the removed SHIMMER mode's code took in LARGE, so every hot function after
 * it keeps its address (moving them has cost DSP on the pedal: compare builds by symbol address). */
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(FROST_LARGE_CODE)
#define R16_LAYOUT_GAP(name,bytes) __attribute__((section(".lcode"),naked,noinline,used)) void name(void);\
    __attribute__((section(".lcode"),naked,noinline,used)) void name(void){__asm__ volatile(".space " #bytes);}
#else
#define R16_LAYOUT_GAP(name,bytes)
#endif
#undef SPRING_A   /* reverbs.c (full rate) in the single-file host builds */
#undef SPRING_B
#define SPRING_A 772u
#define SPRING_B 906u
#define SPRING_RING 1024u
#define SPRING_HALF 32u
#define SPRING_BRIGHT 0.8f   /* pre-emphasis above 1 kHz */
#define SPRING_TREBLE -0.07f /* zero of the TONE filter: gives back the treble the two resamplers take */
/* One pole, one zero: the full-rate one-pole low-pass (coefficient a) at the half rate, within 0.02 dB up to
 * 5 kHz (the bare mapped pole is 0.5 dB too bright there, at every pass of the loop). */
typedef struct { float b0,b1,p; } SpringLp;
R16_FINLINE SpringLp spring_lp(float a,float zero){SpringLp c;c.p=(1.0f-a)*(1.0f-a);c.b1=zero*(1.0f-c.p);c.b0=(1.0f-c.p)-c.b1;return c;}
R16_FINLINE float spring_lp_run(float *s,float x,const SpringLp *c){float y=c->b0*x+*s;*s=c->b1*x+c->p*y;return y;}
/* Four sections on one sample. The new value takes the place of the [n-2] one, so the next sample calls it
 * with each pair swapped: no copies. */
#define SPRING_4(io,x1,x2,c1,c2,d1,d2,e1,e2,f1,f2) {\
    const float x=(io),c=x2+a1*(x1-c1)+a2*(x-c2),d=c2+a1*(c1-d1)+a2*(c-d2),e=d2+a1*(d1-e1)+a2*(d-e2),f=e2+a1*(e1-f1)+a2*(e-f2);\
    x2=x;c2=c;d2=d;e2=e;f2=f;(io)=f;}
/* n half-rate samples (1..SPRING_HALF) of spring j: its line read and the twelve sections. No line is shorter than a run, so each step is a loop of its own with its states in registers.
 * Here since 2026-12-12, in the room of the removed SHIMMER code; padded, so no other LARGE function moves. */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_NOINLINE void r16_spring_sections(FrostReverb16 *w,unsigned j,float *b,unsigned n);
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_NOINLINE void r16_spring_sections(FrostReverb16 *w,unsigned j,float *b,unsigned n)
{
    const FrostReverbModelState *m=&w->model;
    const unsigned len=j?SPRING_B:SPRING_A,pos=m->position[0],valid=m->valid[0];const int16_t *line=w->samples+j*SPRING_RING;
    /* r^2 and -2 r cos(72 deg) with r = a^(2/5), a = 0.62 and 0.66 */
    const float a2=j?0.717190f:0.682200f,a1=j?-0.523400f:-0.510470f;float *q=w->spring_allpass+j*30u;
    unsigned k,g;
    for(k=0;k<n;++k)b[k]=valid+k<len?0.0f:frost_rv16f_get(line[(pos+k-len)&(SPRING_RING-1u)]);
    /* y[n] = a2 (x[n] - y[n-2]) + a1 (x[n-1] - y[n-1]) + x[n-2]; a section's output is the next one's input. */
    for(g=0;g<FROST_SPRING_STAGES/4u;++g,q+=10){
        float x1=q[0],x2=q[1],c1=q[2],c2=q[3],d1=q[4],d2=q[5],e1=q[6],e2=q[7],f1=q[8],f2=q[9];
        for(k=0;k+1u<n;k+=2u){SPRING_4(b[k],x1,x2,c1,c2,d1,d2,e1,e2,f1,f2)SPRING_4(b[k+1u],x2,x1,c2,c1,d2,d1,e2,e1,f2,f1)}
        if(k<n){SPRING_4(b[k],x1,x2,c1,c2,d1,d2,e1,e2,f1,f2)
            q[0]=x2;q[1]=x1;q[2]=c2;q[3]=c1;q[4]=d2;q[5]=d1;q[6]=e2;q[7]=e1;q[8]=f2;q[9]=f1;}
        else{q[0]=x1;q[1]=x2;q[2]=c1;q[3]=c2;q[4]=d1;q[5]=d2;q[6]=e1;q[7]=e2;q[8]=f1;q[9]=f2;}
    }
}
R16_LAYOUT_GAP(r16_rv6_gap_steady,88)
/* Half-rate wrapper (see rv6_half16). Per full-rate sample: z[24] phase, z[25..26] the two
 * previous inputs, z[27..29] the last three half-rate wet samples h1, h2, h3. On odd phases a
 * decimated input u = 0.25 x[n-2] + 0.5 x[n-1] + 0.25 x[n] feeds the network (run with dry
 * = u and level 1, so wet = output - u) and the full-rate wet is the half-band midpoint
 * (9 (h2 + h1) - (h3 + h0)) / 16 of the newest four; on even phases it is h1. Any chunking
 * gives the same result. External linkage (boot layout rule). */
void r16_rv6_half(FrostReverbModelState *m,int16_t *samples,const unsigned *offs,const unsigned *len,unsigned lines,
                  unsigned *pos,float *z,float *error,float a,float ap_gain,float lvl,const float *x,float *out,unsigned count,float mod);
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_CORE FROST_NOINLINE FROST_COLD void r16_rv6_half(FrostReverbModelState *m,int16_t *samples,const unsigned *offs,const unsigned *len,unsigned lines,
                  unsigned *pos,float *z,float *error,float a,float ap_gain,float lvl,const float *x,float *out,unsigned count,float mod)
{
    float xd[33],od[33],x1=m->z[25],x2=m->z[26],h1=m->z[27],h2=m->z[28],h3=m->z[29];
    unsigned i,k=0,ph=m->z[24]!=0.0f,fast=!ph && !(count&1u);
    /* fast: the usual call (even phase, even count), the same operations pair by pair */
    if(fast){for(k=0;k<count>>1;++k){xd[k]=0.25f*x1+0.5f*x[2u*k]+0.25f*x[2u*k+1u];x1=x[2u*k+1u];}x2=x[count-2u];}
    else for(i=0;i<count;++i){if(ph)xd[k++]=0.25f*x2+0.5f*x1+0.25f*x[i];x2=x1;x1=x[i];ph^=1u;}
    /* One-pole coefficients as two full-rate steps (a' = 1 - (1-a)^2): the same decay per
     * second as the full-rate filters. a arrives already mapped (frost_16_rv6_block). */
    if(k){float h60=1.0f-frost_onepole(60.0f),snd=1.0f-frost_onepole(180.0f),bas=1.0f-frost_onepole(300.0f);
        r16_rv6_steady(samples,offs,len,lines,pos,z,error,a,ap_gain,1.0f-h60*h60,1.0f,xd,od,k,mod,
                       1.0f-snd*snd,1.0f-bas*bas,2.0f);}
    if(fast){
        for(k=0;k<count>>1;++k){
            float h0=od[k]-xd[k],y=0.0625f*(9.0f*(h2+h1)-(h3+h0));
            out[2u*k]=r16_rv6_rail(x[2u*k]+lvl*h2);out[2u*k+1u]=r16_rv6_rail(x[2u*k+1u]+lvl*y);
            h3=h2;h2=h1;h1=h0;
        }
    }else{
        ph=m->z[24]!=0.0f;k=0;
        for(i=0;i<count;++i){
            float y;
            if(ph){float h0=od[k]-xd[k];++k;y=0.0625f*(9.0f*(h2+h1)-(h3+h0));h3=h2;h2=h1;h1=h0;}else y=h2;
            out[i]=r16_rv6_rail(x[i]+lvl*y);ph^=1u;
        }
    }
    m->z[24]=ph?1.0f:0.0f;m->z[25]=x1;m->z[26]=x2;m->z[27]=h1;m->z[28]=h2;m->z[29]=h3;
}
R16_LAYOUT_GAP(r16_rv6_gap_half,4)
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_CORE FROST_NOINLINE FROST_COLD void frost_16_rv6_block(FrostReverbModel16 *s,const float *x,float *out,unsigned count,const float *p)
{
    FrostReverb16 *w=s->ws;FrostReverbModelState *m=&w->model;
    unsigned mode=(unsigned)(p[3]+0.5f),i,off=0,nap,fresh=0,offs[8],len[8],pos[8];const Rv6Mode16 *c;const Rv6Half16 *hv;
    const unsigned short *fdn,*apl;
    float a,z[22u],ap_gain,lvl,mod,tone;
    if(!count)return;
    if(mode>=FROST_RV6_MODES)mode=FROST_RV6_HALL;
    if(mode!=m->mode){
#ifdef FROST_RV6_BATCH_CLEAR
        /* r16_model_clear plus the fresh error[] clear in one word loop: the
         * model (mode is rewritten below) is directly followed by error[]. */
        _Static_assert(offsetof(FrostReverbModelState,position)==0 && offsetof(FrostReverb16,error)==offsetof(FrostReverb16,model)+sizeof(FrostReverbModelState),"RV6 model/error layout");
        {typedef uint32_t __attribute__((may_alias)) w32;w32 *q=(w32 *)(void *)m,*e=(w32 *)(void *)(w->error+12);
         do{*q++=0;R16_RV6_KEEP_LOOP();}while(q!=e);}
#else
        r16_model_clear(m);
#endif
        m->mode=mode;m->z[8]=-1.0f;fresh=1;}
    /* Every mode runs its wet network at half rate. */
    c=&rv6_modes16[mode];hv=&rv6_half16[mode];fdn=hv->fdn;apl=hv->ap;
    if(p[2]!=m->z[8]){float rt=c->rt_min*frost_exp2(c->rt_log2*p[2]*0.01f)*hv->rt;m->z[8]=p[2];
#ifndef FROST_NATIVE_48K
        for(i=0;i<4;++i)m->z[4+i]=frost_exp2(-9.9657843f*(float)fdn[i]/(22050.0f*rt));}
#else
        for(i=0;i<4;++i)m->z[4+i]=frost_exp2(-9.9657843f*(float)fdn[i]/(24000.0f*rt));}
#endif
    tone=p[1]*0.01f;a=frost_onepole(frost_clampf(1500.0f*frost_exp2(3.0f*tone)*c->tone*hv->tone,500.0f,15000.0f));
    a=1.0f-(1.0f-a)*(1.0f-a);   /* two full-rate steps per half-rate sample */
    for(i=0;i<4;++i){offs[i]=off;len[i]=fdn[i];off+=c->fdn[i];}
    for(nap=0;nap<4 && apl[nap];++nap){offs[4+nap]=off;len[4+nap]=apl[nap];off+=c->ap[nap];}
    for(i=nap;i<4;++i){offs[4+i]=off;len[4+i]=1u;off+=c->ap[i];}
    /* Clear exactly the active partition (off == frost_16_rv6_mode_samples(mode): the half-rate lines
     * use the start of each full-length line's area), two int16 samples per word. The
     * target clears four words per iteration inline; the host retains the original loop. */
    if(fresh){typedef uint32_t __attribute__((may_alias)) w32;w32 *q=(w32 *)(void *)w->samples;unsigned nw=off>>1;
#ifdef FROST_RV6_BATCH_CLEAR
        register uint32_t *clear_p __asm__("r0")=q;
        register unsigned clear_n __asm__("r1")=nw;
        /* Self-contained: saves and restores r0-r5 itself and uses no FPU
         * registers, so only r12, flags and memory are clobbered. */
        __asm__ volatile("push {r0-r5}\n\t"
                         "movs r2,#0\n\tmovs r3,#0\n\tmovs r4,#0\n\tmovs r5,#0\n\t"
                         "lsrs r12,r1,#2\n\tbeq 2f\n\t"
                         "1: stmia r0!,{r2-r5}\n\tsubs r12,r12,#1\n\tbne 1b\n\t"
                         "2: ands r1,r1,#3\n\tbeq 4f\n\t"
                         "3: str r2,[r0],#4\n\tsubs r1,r1,#1\n\tbne 3b\n\t"
                         "4: pop {r0-r5}"
                         : : "r"(clear_p),"r"(clear_n) : "r12","cc","memory");
#else
        for(i=0;i<nw;++i)q[i]=0;
#endif
        if(off&1u)w->samples[off-1u]=0;
#ifndef FROST_RV6_BATCH_CLEAR
        for(i=0;i<12;++i)w->error[i]=0.0f;
#endif
    }
    for(i=0;i<8u;++i){pos[i]=m->position[i];R16_RV6_KEEP_LOOP();}
    for(i=0;i<22u;++i){z[i]=m->z[i];R16_RV6_KEEP_LOOP();}
    ap_gain=c->ap_gain;lvl=1.4f*p[0]*0.01f;mod=c->mod;
    for(i=0;i<count;i+=64u)r16_rv6_half(m,w->samples,offs,len,4u+nap,pos,z,w->error,a,ap_gain,lvl,x+i,out+i,count-i<64u?count-i:64u,0.5f*mod);
    for(i=0;i<8u;++i){m->position[i]=pos[i];R16_RV6_KEEP_LOOP();}
    for(i=0;i<22u;++i){m->z[i]=z[i];R16_RV6_KEEP_LOOP();}
}
R16_LAYOUT_GAP(r16_rv6_gap_block,172)   /* 220 until SPRING needed 48 of it (2026-12-12): only frost_16_rv6_sample moves */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_CORE float frost_16_rv6_sample(FrostReverbModel16 *s,float x,const float *p)
{float y;frost_16_rv6_block(s,&x,&y,1u,p);return y;}
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(__GNUC__)
#pragma GCC pop_options
#endif
/* ---------------- 6G15-style spring ---------------------------------------
 * DWELL drives a saturating, bright (pre-emphasized) tube driver into a
 * two-spring tank. Each spring is a ~35/41 ms delay loop containing a cascade
 * of 12 stretched first-order allpass sections A(z^5), the parametric
 * dispersion approach of Valimaki, Parker and Abel (JAES 2010) used to make
 * the chirped echoes ("drip") of real springs, plus a ~4.5 kHz loss filter,
 * 100 Hz high-pass and a fixed ~1.8 s nominal tank decay (legacy boot copy: ~2.7 s). Recovery: 150 Hz HP; TONE
 * is the passive high cut after recovery (2..10 kHz, higher = brighter); MIX
 * (the 6G15 MIXER) adds the wet spring to the unity dry signal. */
/* 2026-12-12: the tank runs at 22,050 Hz; the dry signal and the mix stay at 44,100 Hz (input low-passed
 * 0.25/0.5/0.25 and halved, output through the half-band midpoint, as r16_rv6_half).
 * Dispersion: a stretch of 5 has no half. Below 11 kHz each old section A(z^5) has one pole pair, at
 * 4,410 Hz with radius a^(1/5); a second-order allpass with those poles at the half rate (radius a^(2/5),
 * angle 72 degrees) gives the same group delay within 0.005 ms, so the chirp ("drip") is the same.
 * Lines: half the old lengths plus the 0.03 ms the new sections lack, so the tank's modes stay where they
 * were (the primes 773 and 907 move them by about 1 Hz at 1 kHz: up to 4 dB on held notes). Both
 * springs use one write position in two 1,024-word rings. */
unsigned frost_16_spring_samples(void){return 2u*SPRING_RING;}
void frost_16_spring_reset(FrostReverbModel16 *s){if(s->ws){r16_model_clear(&s->ws->model);s->ws->model.mode=255u;for(unsigned i=0;i<12;++i)s->ws->error[i]=0.0f;}}
/* n half-rate samples of the tank: u in, wet out. */
R16_FINLINE void spring_tank(FrostReverb16 *w,const float *u,float *wet,unsigned n,float drive,float den,float tone)
{
    FrostReverbModelState *m=&w->model;const SpringLp loss=spring_lp(frost_onepole(4500.0f),0.07f),cut=spring_lp(tone,SPRING_TREBLE);
    const unsigned pos=m->position[0],valid=m->valid[0];unsigned k,j;float r[2][SPRING_HALF];
    for(j=0;j<2u;++j){
        float *b=r[j],z=m->z[1u+j],h=m->z[3u+j];
        r16_spring_sections(w,j,b,n);
        for(k=0;k<n;++k)b[k]=frost_hp(&h,spring_lp_run(&z,b[k],&loss),FROST_DR_POLE(frost_onepole(100.0f)));
        m->z[1u+j]=z;m->z[3u+j]=h;
    }
    {
        float z0=m->z[0],z5=m->z[5],z6=m->z[6],z7=m->z[7],z10=m->z[10];
        for(k=0;k<n;++k){
            const float x=u[k],ca=r[0][k],cb=r[1][k];const unsigned i=(pos+k)&(SPRING_RING-1u);
            float in=drive*(x+SPRING_BRIGHT*frost_hp(&z0,x,FROST_DR_POLE(frost_onepole(1000.0f)))),q;
            if(in>3.0f)in=1.0f;else if(in< -3.0f)in=-1.0f;else{q=in*in;in=in*(27.0f+q)/(27.0f+9.0f*q);}   /* frost_soft_clip */
            in=1.037f*0.5f*in*den;   /* 1.037 and 1.00718 (loop): passband loss of the mapped high-passes */
            in=frost_hp(&z7,in,FROST_DR_POLE(frost_onepole(180.0f)));in=frost_hp(&z10,in,FROST_DR_POLE(frost_onepole(180.0f)));
            w->samples[i]=frost_rv16f_put(r16_rv6_rail(in+1.00718f*0.8905f*ca),&w->error[0]);
            w->samples[SPRING_RING+i]=frost_rv16f_put(r16_rv6_rail(in+1.00718f*0.8725f*cb),&w->error[1]);
            wet[k]=spring_lp_run(&z6,frost_hp(&z5,ca+cb,FROST_DR_POLE(frost_onepole(150.0f))),&cut);
        }
        m->z[0]=z0;m->z[5]=z5;m->z[6]=z6;m->z[7]=z7;m->z[10]=z10;
    }
    m->position[0]=(pos+n)&(SPRING_RING-1u);m->valid[0]=valid+n<SPRING_RING?valid+n:SPRING_RING;
}
/* Settled block; the per-sample entry is a one-sample block. Resampler state as r16_rv6_half's:
 * z[24] phase, z[25..26] the two previous inputs, z[27..29] the last three wet samples. */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_NOINLINE void frost_16_spring_block(FrostReverbModel16 *s,const float *x,float *out,unsigned count,const float *p)
{
    FrostReverb16 *w=s->ws;FrostReverbModelState *m=&w->model;unsigned base,n,i,k;
    const float d=p[0]*0.01f,drive=0.4f+6.0f*d*d,den=1.0f/(0.4f+0.6f*d),lvl=1.4f*p[1]*0.01f;
    float u[SPRING_HALF],wet[SPRING_HALF];
    if(!count)return;
    if(m->mode!=254u){
        r16_model_clear(m);m->mode=254u;
        for(i=0;i<60u;++i){w->spring_allpass[i]=0.0f;R16_RV6_KEEP_LOOP();}
        m->z[8]=-1.0f;
    }
    if(p[2]!=m->z[8]){m->z[8]=p[2];m->z[9]=frost_onepole(2000.0f*frost_exp2(2.32f*p[2]*0.01f));}
    for(base=0;base<count;base+=n){
        const float *xs=x+base;float *os=out+base,x1=m->z[25],x2=m->z[26],h1=m->z[27],h2=m->z[28],h3=m->z[29];
        const unsigned ph=m->z[24]!=0.0f;unsigned odd=ph;
        n=count-base;if(n>64u-ph)n=64u-ph;
        for(i=k=0;i<n;++i){const float v=xs[i];if(odd)u[k++]=0.25f*x2+0.5f*x1+0.25f*v;x2=x1;x1=v;odd^=1u;}
        if(k)spring_tank(w,u,wet,k,drive,den,m->z[9]);
        for(i=k=0,odd=ph;i<n;++i){
            float y=h2;
            if(odd){const float h0=wet[k++];y=0.0625f*(9.0f*(h2+h1)-(h3+h0));h3=h2;h2=h1;h1=h0;}
            os[i]=r16_rv6_rail(xs[i]+lvl*y);odd^=1u;
        }
        m->z[24]=odd?1.0f:0.0f;m->z[25]=x1;m->z[26]=x2;m->z[27]=h1;m->z[28]=h2;m->z[29]=h3;
    }
}
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_NOINLINE float frost_16_spring_sample(FrostReverbModel16 *s,float x,const float *p)
{float y;frost_16_spring_block(s,&x,&y,1u,p);return y;}
