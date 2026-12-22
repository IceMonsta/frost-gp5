#ifndef FROST_REVERB_VOICING_H
#define FROST_REVERB_VOICING_H
#include "../common/frost_dsp.h"
/* The compact target retains unreachable float kernels for boot layout.
 * Keep their generated instructions unchanged; host/float builds use the
 * same voicing as the active compact backend. No workspace layout changes. */
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(FROST_REVERB_INT16)
#define FROST_REVERB_VOICING 0
#else
#define FROST_REVERB_VOICING 1
#endif
#define FROST_RV6_STATE_COUNT (FROST_REVERB_VOICING ? 22u : 16u)
#if defined(__GNUC__)
#define FROST_VOICE_INLINE static inline __attribute__((always_inline))
#else
#define FROST_VOICE_INLINE static inline
#endif
/* Wet excitation only: two 180 Hz poles. Dry audio never enters this filter. */
FROST_VOICE_INLINE float frost_reverb_send(float *z,float x)
{return frost_hp(z+1,frost_hp(z,x,frost_onepole(180.0f)),frost_onepole(180.0f));}
FROST_VOICE_INLINE float frost_reverb_send_a(float *z,float x,float a)
{return frost_hp(z+1,frost_hp(z,x,a),a);}
FROST_VOICE_INLINE float frost_reverb_half_coeff(float hz)
{float a=frost_onepole(hz);return 1.0f-(1.0f-a)*(1.0f-a);}
/* Empirical 1.4-step shelf coefficient for STD (between the unmapped
 * full-rate coefficient and the exact two-step mapping): measured on a
 * noise burst against HQ, it keeps all DAMP settings within ~3 dB of the
 * full-rate tail level, where the exact mapping drifted at DAMP 0 and the
 * unmapped coefficient drifted at DAMP 1 (same kind of tweak as rv6's
 * PLATE rt factor). */
FROST_VOICE_INLINE float frost_reverb_bass_half_coeff(void)
{float a=frost_onepole(300.0f);return 1.0f-(1.0f-a)*frost_exp2(frost_log2(1.0f-a)*0.4f);}
/* Feedback low shelf below 300 Hz. amount=1-g gives DC loop gain g*g:
 * about half the main decay time, with unity shelf gain at high frequency. */
FROST_VOICE_INLINE float frost_reverb_bass(float *z,float x,float amount)
{return x-amount*frost_lp(z,x,frost_onepole(300.0f));}
FROST_VOICE_INLINE float frost_reverb_bass_a(float *z,float x,float amount,float a)
{return x-amount*frost_lp(z,x,a);}
/* Jot/Moorer: a comb length L_i with feedback g decays 20*log10(g)/L_i dB/sample,
 * so equal gains make short combs die first and the longest ring alone (metallic).
 * g_i=decay^(L_i/Lmean) (Lmean=1218.5) gives all combs the same decay rate. */
FROST_VOICE_INLINE void frost_reverb_comb_gains(float *z,float decay)
{float step=decay-z[0];if(step<0.0f)step=-step;
if(step<=0.001f)return; /* settled, or still gliding within one step: keep the last gains, so a knob turn does not pay log2+exp2 per sample (the cached decay is not updated, so the step stays anchored) */
z[0]=decay;
if(decay<=0.0f){z[1]=z[2]=z[3]=z[4]=0.0f;return;}
float lg=frost_log2(decay);
#ifndef FROST_NATIVE_48K
z[1]=frost_exp2(lg*0.8280673f);if(z[1]>0.999f)z[1]=0.999f;
z[2]=frost_exp2(lg*0.9462454f);if(z[2]>0.999f)z[2]=0.999f;
z[3]=frost_exp2(lg*1.057858f);if(z[3]>0.999f)z[3]=0.999f;
z[4]=frost_exp2(lg*1.167829f);if(z[4]>0.999f)z[4]=0.999f;}
#else
z[1]=frost_exp2(lg*0.7607868f);if(z[1]>0.999f)z[1]=0.999f;
z[2]=frost_exp2(lg*0.869363f);if(z[2]>0.999f)z[2]=0.999f;
z[3]=frost_exp2(lg*0.971907f);if(z[3]>0.999f)z[3]=0.999f;
z[4]=frost_exp2(lg*1.072943f);if(z[4]>0.999f)z[4]=0.999f;}
#endif
/* 4x4 Walsh/Hadamard feedback matrix (0.5 scale: strictly orthogonal, so the
 * mix preserves the feedback energy the per-line gains then decay). f holds
 * the scaled feedbacks g_i*fb_i on entry and the line inputs on exit, with
 * the diffused excitation s_in added to every line. */
FROST_VOICE_INLINE void frost_reverb_hadamard(float *f,float s_in)
{float a=f[0]+f[1],b=f[0]-f[1],c=f[2]+f[3],d=f[2]-f[3];
f[0]=s_in+0.5f*(a+c);f[1]=s_in+0.5f*(b+d);f[2]=s_in+0.5f*(a-c);f[3]=s_in+0.5f*(b-d);}
/* QUALITY STD (half-rate FDN, 22,050 Hz): primes near length/2, same delay
 * in seconds. The segment starts at the full partition start, so no state
 * or memory change is needed; the mapping mirrors rv6's r16_rv6_half. */
#ifndef FROST_NATIVE_48K
static const unsigned frost_reverb_half_lengths[FROST_REVERB_COMBS]={503u,577u,647u,683u};
#else
static const unsigned frost_reverb_half_lengths[FROST_REVERB_COMBS]={547u,631u,701u,743u};
#endif
/* Input-diffuser lengths at half rate (primes near 149/2, 211/2, as in
 * rv6's half modes): the diffusers must keep their delay in seconds, or
 * their recirculating tail lasts twice as long in STD. */
#ifndef FROST_NATIVE_48K
static const unsigned frost_reverb_half_ap_lengths[2]={73u,107u};
#else
static const unsigned frost_reverb_half_ap_lengths[2]={79u,113u};
#endif
FROST_VOICE_INLINE float frost_reverb_half_gain(float g,unsigned length,unsigned half_length)
{return frost_exp2(frost_log2(g)*(2.0f*(float)half_length/(float)length));}
/* Cached half-rate gains gh_i = g_i^(Lh_i/L_i), same anchored 0.001 step as
 * frost_reverb_comb_gains (call both with the same decay sequence so the
 * anchors move together; z[0] is the anchored decay, z[1..4] the gains).
 * g supplies the current full-rate gains. */
FROST_VOICE_INLINE void frost_reverb_half_gains(float *z,float decay,const float *g)
{float step=decay-z[0];unsigned i;if(step<0.0f)step=-step;
if(step<=0.001f)return;
z[0]=decay;
if(decay<=0.0f){z[1]=z[2]=z[3]=z[4]=0.0f;return;}
for(i=0;i<FROST_REVERB_COMBS;++i){
    float v=g[i]>0.0f?frost_reverb_half_gain(g[i],frost_reverb_lengths[i],frost_reverb_half_lengths[i]):0.0f;
    z[1u+i]=v>0.999f?0.999f:v;}}
/* Slow triangle LFO for the FDN modulated taps: z[0] phase in [-1,1], z[1] dir.
 * Returns the parabolic shaping l*(1.5-0.5*l*l) (smooth at the turnarounds,
 * no sin()) and advances one sample at 4*0.6/44100 per step (~0.6 Hz full
 * cycle). State is sanitized on entry so a stale or poisoned slot can never
 * push a read tap out of its line. */
FROST_VOICE_INLINE float frost_reverb_mod(float *z)
{float l=z[0],dir=z[1];
if(!(dir==1.0f||dir==-1.0f))dir=1.0f;
if(l>1.0f)l=1.0f;else if(l<-1.0f)l=-1.0f;
{float shaped=l*(1.5f-0.5f*l*l);
#ifndef FROST_NATIVE_48K
l+=dir*5.4421769e-05f;
#else
l+=dir*5.0e-05f;
#endif
if(l>1.0f){l=2.0f-l;dir=-1.0f;}else if(l<-1.0f){l=-2.0f-l;dir=1.0f;}
z[0]=l;z[1]=dir;return shaped;}}
/* Half-rate variant: one full cycle every other half-rate sample, so the
 * modulation rate in Hz matches HQ. z holds [phase, dir]. */
FROST_VOICE_INLINE float frost_reverb_mod_half(float *z)
{float l=z[0],dir=z[1];
if(!(dir==1.0f||dir==-1.0f))dir=1.0f;
if(l>1.0f)l=1.0f;else if(l<-1.0f)l=-1.0f;
{float shaped=l*(1.5f-0.5f*l*l);
#ifndef FROST_NATIVE_48K
l+=dir*0.0001088035f;
#else
l+=dir*0.0001f;
#endif
if(l>1.0f){l=2.0f-l;dir=-1.0f;}else if(l<-1.0f){l=-2.0f-l;dir=1.0f;}
z[0]=l;z[1]=dir;return shaped;}}
#endif
