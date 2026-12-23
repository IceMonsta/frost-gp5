#include "bass.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
/* State: 0 input high-pass, 1..4 fundamental low-pass (four one-poles at
 * 70 Hz: 24 dB/octave, so the second harmonic of the lowest guitar note,
 * E2, ends up ~18 dB under its fundamental), 5 envelope of the fundamental,
 * 6 envelope of the input, 7 flip-flop (+1/-1), 8 Schmitt armed (0/1),
 * 9 gate, 10/11 TONE low-pass, 12 TONE knob cached, 13 its coefficient. */
#define BASS_UNSET (-1000.0f)
#define BASS_RELEASE 0.999586555f      /* peak followers: ~50 ms */
#define BASS_FLOOR 0.004f          /* below this input peak (about -48 dBFS) the sub fades out */
#define BASS_ARM (-0.25f)          /* the fundamental must swing this far below zero before the next cycle counts */
void frost_bass_reset(FrostBass *s)
{unsigned i;for(i=0;i<FROST_BASS_STATE;++i)s->z[i]=0.0f;s->z[7]=1.0f;s->z[12]=BASS_UNSET;}
FROST_HOT FROST_NOINLINE FROST_OVL(bass) float frost_bass_sample(FrostBass *s,float x,const float *p)
{
    float *z=s->z,h,f,a,u,sub,y,ef,ei;
    const float lp70=0.00907978074f;  /* frost_onepole(70 Hz) */
    h=frost_hp(&z[0],x,0.00520871499f);   /* 40 Hz: hum and thumps out of the tracker */
    f=frost_lp(&z[1],h,lp70);f=frost_lp(&z[2],f,lp70);f=frost_lp(&z[3],f,lp70);f=frost_lp(&z[4],f,lp70);
    a=frost_absf(f);ef=z[5]*BASS_RELEASE;if(a>ef)ef=a;z[5]=ef;
    a=frost_absf(h);ei=z[6]*BASS_RELEASE;if(a>ei)ei=a;z[6]=ei;
    /* The fundamental, normalized to about +/-1 whatever the note's level, so
     * the same thresholds work on a soft high note and a hard low one. */
    u=ef>1e-7f?f/ef:0.0f;
    if(u<BASS_ARM)z[8]=1.0f;
    else if(z[8]!=0.0f && u>=0.0f){z[8]=0.0f;z[7]=-z[7];}   /* upward zero crossing: one more cycle */
    /* Every other cycle inverted: half the frequency, joined at the zero crossings;
     * 0.75 below brings it back to about the input level (Node model, 30/11). */
    sub=z[7]*u*ei;
    z[9]+=0.00413513204f*((ei>BASS_FLOOR?1.0f:0.0f)-z[9]);   /* gate, ~5 ms */
    if(p[2]!=z[12]){z[12]=p[2];z[13]=frost_onepole(frost_taper_log(p[2],100.0f,4.32192809f));}   /* TONE 100 Hz .. 2 kHz */
    sub=frost_lp(&z[10],sub*z[9],z[13]);sub=frost_lp(&z[11],sub,z[13]);
    y=0.75f*p[0]*0.01f*sub+p[1]*0.01f*x;
    return frost_rail(y*frost_level(p[3]),8.0f);
}
