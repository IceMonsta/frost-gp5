#include "amp_heads.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"

/* Original behavioral parameters, not extracted weights or component values.
 * Deluxe/Twin blackface, AC30 Top Boost, JC clean, 2203 crunch,
 * Rectifier Modern lead, 5150III 6L6 lead are the intended starting voices.
 * beta.11: the lead voices (UK-800, CALI, BROWN) are tighter, like the real amps.
 * A second input high-pass pole (once per input sample) and higher inter-stage high-passes keep a
 * single-coil neck pickup's bass out of the clipping stages (host two-tone
 * 82 Hz + 700 Hz IMD at GAIN 80: CALI +2.6 -> -14.4 dB, BROWN +1.1 -> -19.6,
 * UK-800 -7.6 -> -28.9); a post-clip ~120 Hz shelf restores the low end,
 * sag is reduced and the trims keep the old loudness within about 0.5 dB. */
FROST_XCODE FROST_COLD void frost_amphead_reset(FrostAmpHead *s,unsigned voice)
{
    static const float cfg[7][12] FROST_XRODATA={
        /* HP, inter HP, gain, stage gain, power, bias, sag, mids, low/high, bright, trim */
        {38,  55,  7,1.5f,2.2f,.12f,.40f,.48f,180,1100,.45f,.75f},
        {30,  45,  4,1.2f,1.0f,.05f,.06f,.55f,160,1000,.65f,.85f},
        {65, 100, 10,1.8f,1.8f,.16f,.22f,.75f,250,1500,.85f,.65f},
        {20,  30,  2,1.0f,1.0f,   0,   0,1.0f,160,1800,.30f,1.15f},
        {120,250, 28,2.8f,1.4f,.08f,.08f,1.1f,250,1600,.55f,.55f},
        {110,220, 55,3.6f,1.5f,.18f,.12f,.65f,160,1200,.35f,.54f},
        {140,300, 69,4.2f,1.3f,.10f,.06f,.85f,210,1700,.65f,.51f}
    };
    const float *c;
    if(voice>6u)voice=0;
    memset(s,0,sizeof(*s));c=cfg[voice];
    s->input_hp=frost_onepole(c[0]*.5f);s->inter_hp=frost_onepole(c[1]*.5f);
    s->drive=c[2];s->stage_drive=c[3];s->power_drive=c[4];s->bias=c[5];
    s->sag=c[6];s->mid_voice=c[7];s->low_hz=frost_onepole(c[8]*.5f);
    s->high_hz=frost_onepole(c[9]*.5f);s->brightness=c[10];s->trim=c[11];
    s->voice=voice;
}

#include "../../engine/overlay_far_on.h"
/* Voice structure: input high-pass and drive, then one (clean voices) or three
 * (lead voices UK-800, CALI, BROWN) asymmetric triode-like clip stages at 2x
 * (two nonlinear substeps with linear interpolation and two-pole reduction;
 * reduces aliasing, does not make high gain alias-free), the loaded tone
 * network (a compact approximation, not an exact passive RC solver), the power
 * stage with sag, presence/AC30 CUT and the low shelf. The lead voices add a
 * second pre-clip high-pass (once per input sample), a ~5 kHz Miller low-pass
 * before each stage and decimation low-passes at 8 kHz on the 2x rate (host,
 * GAIN 80: aliasing 26-33 dB -> 43-51 dB below the note). The lead reduction
 * filter now adds two zeros at the 2x Nyquist frequency, keeping those poles
 * and the same two state floats; no higher oversampling rate is required. */
#include "../common/amp_clip.h"
/* Factored clip(x+b)-clip(b): unlike subtracting nearly equal numerators,
 * the explicit input factor preserves weak signals and exact zero. The
 * saturation branches retain the same biased rails. Denominators are bounded
 * by 108 (or 1 at a rail), so the shared reciprocal cannot overflow. */
FROST_FINLINE FROST_AMP_CLIP_OPT void frost_head_clip2b(float *u,float *v,float bias,float skew,float zero)
{
    float in=*u,x=in+bias,nx,dx,ny,dy,r;
    if(x>3.0f){nx=1.0f-zero;dx=1.0f;}else if(x< -3.0f){nx=-1.0f-zero;dx=1.0f;}
    else{float x2=x*x;nx=in*(27.0f+x2-skew*(x+bias));dx=27.0f+9.0f*x2;}
    in=*v;x=in+bias;
    if(x>3.0f){ny=1.0f-zero;dy=1.0f;}else if(x< -3.0f){ny=-1.0f-zero;dy=1.0f;}
    else{float x2=x*x;ny=in*(27.0f+x2-skew*(x+bias));dy=27.0f+9.0f*x2;}
    r=1.0f/(dx*dy);*u=nx*dy*r;*v=ny*dx*r;
}
/* Lead voices (2026-12-08): first-order antiderivative anti-aliasing (ADAA) on
 * the first and third preamp clips and the power clip. Each 2x substep plays
 * the curve's mean between the previous and the current input instead of the
 * curve at the current input, which removes most of the fold-back the cascaded
 * clips make at 2x. Host (1-4 kHz notes, GAIN 50/80/100, median / worst alias
 * energy re the note): UK-800 -57.8/-56.0 -> -63.6/-61.6 dB, CALI -48.4/-40.5
 * -> -58.5/-56.2, BROWN -44.6/-35.5 -> -55.2/-52.8. The first clip sets the
 * worst case, the power and third clips the median; the second clip adds about
 * 1-3 dB for a quarter of the extra cost and keeps the plain curve. Pedal: a
 * lead head adds 73,026 cycles per block, was 56,441 (local-build/amp-lead-adaa-20261208).
 * Curve f(t) = t(27+t^2)/(27+9t^2) = t/9 + (8/3) t/(t^2+3) for |t| <= 3, +-1
 * beyond. Its mean over [t0,t1] inside the knees is
 *   (t0+t1) (1/18 + (8/3) (1+A1)/S),   S = t0^2+t1^2+6,
 * A1 = atanh(s)/s - 1, s = (t1^2-t0^2)/S, |s| <= .6: the antiderivative's log
 * ratio is 2 atanh(s), so the step t1-t0 cancels and small steps need no
 * fallback. A1 = z(c1+z(c2+z c3)), z = s^2 (fit, relative error 8e-5). When an
 * end is beyond a knee (cold path) the flat parts (+-1) are added and the sum
 * is divided by the step once; both ends on one rail give the rail. Inside, the
 * two substeps share one reciprocal. cb is this same arithmetic at t = b (per
 * block), so silence stays exactly zero. Half a 2x sample of delay per clip;
 * the 4.25 kHz lead reduction poles (were 4 kHz) restore the treble the
 * averaging takes: harmonics within 0.2 dB to 8 kHz at GAIN 80, loudness within
 * 0.2 dB. */
#define FROST_HEAD_A1(z) ((z)*(0.33509916f+(z)*(0.1721681f+(z)*0.26165375f)))
/* Mean over [t0,t1] when an end is beyond a knee (cold: rails, knee crossings). */
FROST_NOINLINE FROST_OVL(ampleads) FROST_AMP_CLIP_OPT static float frost_head_mean_slow(float t0,float t1)
{
    float c0,c1,q0,q1,r,z,m,d,l;
    if(t0>3.0f && t1>3.0f)return 1.0f;             /* both on one rail */
    if(t0< -3.0f && t1< -3.0f)return -1.0f;
    c0=frost_clampf(t0,-3.0f,3.0f);c1=frost_clampf(t1,-3.0f,3.0f);q0=c0*c0;q1=c1*c1;
    r=(8.0f/3.0f)/(q0+q1+6.0f);z=(q1-q0)*r*(3.0f/8.0f);z*=z;
    m=(c0+c1)*(1.0f/18.0f+(1.0f+FROST_HEAD_A1(z))*r);
    d=t1-t0;
    if((c0==t0 && c1==t1) || __builtin_fabsf(d)<1e-3f)return m;   /* inside, or a tiny span */
    l=c1-c0;
    return (l*m+((t1>3.0f?t1:3.0f)-(t0>3.0f?t0:3.0f))-((t1< -3.0f?t1:-3.0f)-(t0< -3.0f?t0:-3.0f)))/d;
}
/* *last: this clip's previous input; b: bias; cb: the mean at t = b. */
FROST_FINLINE FROST_AMP_CLIP_OPT void frost_head_adaa2(float *u,float *v,float *last,float b,float cb)
{
    float t0=*last+b,t1=*u+b,t2=*v+b,mu,mv;
    *last=*v;
    /* The M4 can take each magnitude directly before testing the knees. */
    if(__builtin_fabsf(t0)<=3.0f && __builtin_fabsf(t1)<=3.0f && __builtin_fabsf(t2)<=3.0f){
        float q0=t0*t0,q1=t1*t1,q2=t2*t2,su=q0+q1+6.0f,sv=q1+q2+6.0f,r=(8.0f/3.0f)/(su*sv),ru=sv*r,rv=su*r;
        float zu=(q1-q0)*ru*(3.0f/8.0f),zv=(q2-q1)*rv*(3.0f/8.0f);
        zu*=zu;zv*=zv;
        mu=(t0+t1)*(1.0f/18.0f+(1.0f+FROST_HEAD_A1(zu))*ru);
        mv=(t1+t2)*(1.0f/18.0f+(1.0f+FROST_HEAD_A1(zv))*rv);
    }else{mu=frost_head_mean_slow(t0,t1);mv=frost_head_mean_slow(t1,t2);}
    *u=mu-cb;*v=mv-cb;
}
/* 9-slot work (2026-11-30): the block path runs both 2x substeps of a sample
 * side by side, stage by stage. Every filter still sees the same inputs in
 * the same order as frost_amphead_sample (substep 0, then 1), so only the
 * shared clip divide and the per-block reciprocals differ, at float-rounding
 * level. State lives in locals for the whole block, with lead (3-stage) and
 * clean (1-stage) paths. The sample entry uses this same kernel for ramps. */
FROST_FINLINE FROST_AMP_CLIP_OPT void frost_amphead_run(FrostAmpHead *s,const float *x,float *out,unsigned n,const float *p,unsigned lead)
{
    float gain=p[0]*.01f,master=p[5]*.02f,detail=p[4]*.01f;
    float b=p[1]*.01f,m=p[2]*.01f,t=p[3]*.01f;
    float drive=.2f+s->drive*gain*gain,power=(.2f+master*master)*s->power_drive;
    float low=.2f+2.4f*b*b,mid=(.12f+2.0f*m*m)*s->mid_voice,high=.2f+2.4f*t*t;
    float inv_den=1.0f/(.7f+.25f*b+.2f*t),inv_power=1.0f/(.2f+s->power_drive);
    float lt=(low-high)*inv_den,mt=(mid-high)*inv_den,ht=high*inv_den;
    /* CUT blends toward the low-pass without crossing into treble inversion.
     * detail*(2-detail) matches the old default (CUT 50 -> .75). */
    float presence=s->voice==2u?-detail*(2.0f-detail):s->brightness*2.0f*detail;
    float aa=lead?frost_onepole(4250.0f):frost_onepole(8000.0f),ml=frost_onepole(2500.0f);
    float pc=frost_onepole(1500.0f),bc=frost_onepole(60.0f),dcc=frost_onepole(15.0f),bass_mix=lead?1.0f:.05f;
    float attack=frost_time_ms(20.0f),release=frost_time_ms(180.0f),out_gain=s->trim*master*frost_level(p[6]);
    float tight=2.0f*s->input_hp,ihp=s->input_hp,ihp2=s->inter_hp,sd=s->stage_drive,bias=s->bias;
    float skew=216.0f*bias/(27.0f+9.0f*bias*bias),zero=skew*(27.0f+bias*bias)*(1.0f/216.0f);
    float pl=s->power_last,cb=0.0f;
    /* H_old(z) * ((1+z^-1)/2)^2: same poles/DC gain, stronger image
     * rejection, <0.2 dB additional attenuation through 4 kHz. Symmetric
     * low-pass numerator in transposed DF-II; three multiplies per substep.
     * See https://www.w3.org/TR/audio-eq-cookbook/ for biquad conventions. */
    float ar=1.0f-aa,ab=.25f*aa*aa,ac1=-2.0f*ar,ac2=ar*ar;
    float lo_hz=s->low_hz,hi_hz=s->high_hz,sag=s->sag;
    float zt=s->tight,h0=s->hp[0],h1=s->hp[1],h2=s->hp[2],m0=s->miller[0],m1=s->miller[1],m2=s->miller[2];
    float zl=s->low,zm=s->mid,zp=s->presence,zb=s->bass,a0=s->aa[0],a1=s->aa[1],zd=s->dc,env=s->envelope,prev=s->previous;
    unsigned i;
    if(lead){float a=0.0f,b2=0.0f,l=0.0f;frost_head_adaa2(&a,&b2,&l,bias,0.0f);cb=a;}   /* the mean at t = bias */
    for(i=0;i<n;++i){
        float in=x[i],u,v,lu,lv,ru,rv,mu,mv,c,w;
        if(lead){zt+=tight*(in-zt);in-=zt;}
        u=.5f*(prev+in);v=in;
        h0+=ihp*(u-h0);u-=h0;u*=drive;
        h0+=ihp*(v-h0);v-=h0;v*=drive;
        if(lead){
            /* An ADAA clip's previous input is its Miller low-pass state. */
            float l=m0;
            m0+=ml*(u-m0);u=m0;m0+=ml*(v-m0);v=m0;
            frost_head_adaa2(&u,&v,&l,bias,cb);
            h1+=ihp2*(u-h1);u=(u-h1)*sd;h1+=ihp2*(v-h1);v=(v-h1)*sd;
            m1+=ml*(u-m1);u=m1;m1+=ml*(v-m1);v=m1;
            frost_head_clip2b(&u,&v,bias,skew,zero);
            h2+=ihp2*(u-h2);u=(u-h2)*sd;h2+=ihp2*(v-h2);v=(v-h2)*sd;
            l=m2;m2+=ml*(u-m2);u=m2;m2+=ml*(v-m2);v=m2;
            frost_head_adaa2(&u,&v,&l,bias,cb);
        }else{
            frost_head_clip2b(&u,&v,bias,skew,zero);
        }
        zl+=lo_hz*(u-zl);lu=zl;ru=u-lu;zm+=hi_hz*(ru-zm);mu=zm;
        zl+=lo_hz*(v-zl);lv=zl;rv=v-lv;zm+=hi_hz*(rv-zm);mv=zm;
        u=u*ht+lu*lt+mu*mt;
        v=v*ht+lv*lt+mv*mt;
        c=power/(1.0f+sag*env);u*=c;v*=c;
        /* Presence, bass and reduction are linear: normalize once after
         * reduction, rather than multiplying both oversampled values. Their
         * histories use raw power-stage units; envelope/DC stay normalized. */
        if(lead)frost_head_adaa2(&u,&v,&pl,0.0f,0.0f);else frost_amp_clip2(&u,&v);
        zp+=pc*(u-zp);u+=(u-zp)*presence;zb+=bc*(u-zb);u+=bass_mix*zb;if(lead){c=ab*u;w=c+a0;a0=c+c-ac1*w+a1;a1=c-ac2*w;}else{a0+=aa*(u-a0);a1+=aa*(a0-a1);w=a1;}
        zp+=pc*(v-zp);v+=(v-zp)*presence;zb+=bc*(v-zb);v+=bass_mix*zb;if(lead){float y;c=ab*v;y=c+a0;a0=c+c-ac1*y+a1;a1=c-ac2*y;w+=y;}else{a0+=aa*(v-a0);a1+=aa*(a0-a1);w+=a1;}
        prev=in;w*=.5f*inv_power;
        c=frost_absf(w);env+=(c-env)*(c>env?attack:release);
        zd+=dcc*(w-zd);out[i]=(w-zd)*out_gain;
    }
    s->tight=zt;s->hp[0]=h0;s->hp[1]=h1;s->hp[2]=h2;s->miller[0]=m0;s->miller[1]=m1;s->miller[2]=m2;
    s->low=zl;s->mid=zm;s->presence=zp;s->bass=zb;s->aa[0]=a0;s->aa[1]=a1;s->dc=zd;s->envelope=env;s->previous=prev;s->power_last=pl;
}
#ifdef FROST_OVERLAYS
/* Clean and lead in their own modules (2026-12-17): ampheads (US-DLX, US-DBL, CHIME, JAZZ) and ampleads
 * (UK-800, CALI, BROWN, with the lead ADAA and frost_head_mean_slow), so a chain with a clean amp copies
 * about 1.5 KB instead of 4.4 KB. The engine has one amp block pointer (frost_amphead_block_kernel, VARS
 * code): the planner points it at the clean block when ampheads is loaded, else at the lead block; each
 * block hands a voice of the other kind to the other module's loaded copy (frost_ovl_block), so a chain
 * with both kinds runs each through its own module. Same arithmetic, same output. */
extern FrostBlockFn frost_ovl_block[];
static inline __attribute__((always_inline)) void frost_amphead_other(unsigned type,void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{FrostBlockFn f=frost_ovl_block[type];volatile float *o=out;unsigned i;if(f)f(state,x,out,n,p,p_start);else for(i=0;i<n;++i)o[i]=0.0f;}   /* volatile: no memset call (a relative branch out of the pool copy) */
/* One hand-over per module (a call out of a module must not leave its pool copy). */
FROST_NOINLINE FROST_OVL(ampheads) static void frost_amphead_to_lead(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{frost_amphead_other(49u,state,x,out,n,p,p_start);}   /* FROST_JCM800: ampleads */
FROST_NOINLINE FROST_OVL(ampleads) static void frost_amphead_to_clean(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{frost_amphead_other(45u,state,x,out,n,p,p_start);}   /* FROST_DELUXE: ampheads */
/* The hand-over is a call of its own and the clean block is built without tree-PRE: alone in its function the clean loop otherwise
 * kept more on the stack than in the old shared block (ARM, 64 samples: 12,207 instructions shared, 12,317
 * split, 12,126 now; lead 28,284 -> 28,068; same arithmetic, output bit for bit as before). */
FROST_NOINLINE FROST_OVL(ampheads) __attribute__((optimize("fp-contract=off","no-tree-pre"))) void frost_amphead_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostAmpHead *s=(FrostAmpHead *)state;
    if(s->voice<4u){frost_amphead_run(s,x,out,n,p,0u);return;}
    frost_amphead_to_lead(state,x,out,n,p,p_start);
}
FROST_NOINLINE FROST_OVL(ampleads) FROST_AMP_CLIP_OPT void frost_amplead_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostAmpHead *s=(FrostAmpHead *)state;
    if(s->voice<4u){frost_amphead_to_clean(state,x,out,n,p,p_start);return;}
    frost_amphead_run(s,x,out,n,p,1u);
}
/* The per-sample entries (knob ramps, CUT policy) are the block kernels with one
 * sample, so both paths produce identical output by construction. */
FROST_NOINLINE FROST_OVL(ampheads) float frost_amphead_sample(FrostAmpHead *s,float x,const float *p)
{float y;frost_amphead_block(s,&x,&y,1u,p,0);return y;}
FROST_NOINLINE FROST_OVL(ampleads) float frost_amplead_sample(FrostAmpHead *s,float x,const float *p)
{float y;frost_amplead_block(s,&x,&y,1u,p,0);return y;}
#else
FROST_NOINLINE FROST_OVL(ampheads) FROST_AMP_CLIP_OPT void frost_amphead_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostAmpHead *s=(FrostAmpHead *)state;(void)p_start;
    /* Lead and clean get their own loop (2026-12-08): no per-sample voice
     * branches; the clean loop is about 7% cheaper (emulator), same output. */
    if(s->voice>=4u)frost_amphead_run(s,x,out,n,p,1u);else frost_amphead_run(s,x,out,n,p,0u);
}
/* The per-sample entry (knob ramps, CUT policy) is the block kernel with one
 * sample, so both paths produce identical output by construction. */
FROST_NOINLINE FROST_OVL(ampheads) float frost_amphead_sample(FrostAmpHead *s,float x,const float *p)
{float y;frost_amphead_block(s,&x,&y,1u,p,0);return y;}
#endif
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
/* Layout gap (2026-12-08): lead ADAA made this module 1,800 bytes larger; the
 * gap after its end (.ovl_gap.ampheads: not part of the module, not copied into
 * the pool) makes the shift of every later dsp-data module 2,048 bytes, a
 * multiple of 512, so their alignment is the same as before.
 * 2026-12-17: the lead voices moved to ampleads (module 4,436 -> 1,596 bytes); the gap
 * grows by the 2,840 bytes, so every later module keeps its address (ampleads is last). */
__attribute__((section(".ovl_gap.ampheads"),used,noinline,naked)) void frost_amphead_layout_gap(void){ __asm__ volatile(".space 3088"); }   /* never called */
/* The ADAA magnitude checks save 180 bytes. Keep the following XFLASH code
 * at its previous addresses without copying the padding into LARGE. */
__attribute__((section(".ovl_gap.ampleads"),used,noinline,naked))
void frost_amplead_layout_gap(void){__asm__ volatile(".space 180");}
#endif
#include "../../engine/overlay_far_off.h"

#ifdef FROST_OVERLAYS
FrostBlockFn frost_amphead_block_kernel=0;
#else
FrostBlockFn frost_amphead_block_kernel=frost_amphead_block;
#endif
