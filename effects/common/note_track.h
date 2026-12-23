#ifndef FROST_NOTE_TRACK_H
#define FROST_NOTE_TRACK_H
#include "frost_dsp.h"
/* A guitar note tracker for SYNTH and HARMNY: two of SUBOCT's comparator detectors, one with a 4-pole 180 Hz
 * Butterworth low-pass (the fundamental of the low strings, clear of their 2nd and 3rd harmonics), one with a
 * 700 Hz one (the high notes, which the 180 Hz filter leaves too weak). Each squares its signal with hysteresis
 * (15 % of its level), measures the time between rising crossings to a fraction of a sample and takes the median
 * of the last three periods. The low detector names the note unless its level is under FROST_NT_WEAK of the high
 * one's (a note well above its band) while the high one hears a note above 330 Hz. Both tests are relative, so
 * they do not depend on how loud the guitar is.
 *
 * Checked offline first (NOD's plan, section 3.4; tools in frost/new-effects/harmny): on a real DI clip of
 * single notes picked hard from E2 to B3, a 400 Hz detector named the wrong note in 36 % of the blocks, a 250 Hz
 * one in 0.3 %. On synthetic plucked strings with random harmonic phases (bridge pick, palm mute, 16ths, high
 * notes at three levels, low-high jumps) the 180 / 700 pair names a wrong note in at most 1.1 % of the blocks.
 * Inline only, no divide except once a period, no libm. */
#include <stdint.h>
#define FROST_NT_HYST 0.15f
#define FROST_NT_FLOOR 3e-5f       /* hysteresis on a silent detector */
#define FROST_NT_MINPER 26u        /* 1.8 kHz: a shorter period is a stray crossing */
#define FROST_NT_MAXPER 1197u      /* 40 Hz: a longer one is a pause, not a note */
#define FROST_NT_WEAK 0.05f        /* the low detector's level, of the high one's, under which the high one may take over */
#define FROST_NT_SPLIT (330.0f/FROST_FS)   /* ... if it hears a note above 330 Hz (cycles a sample) */
typedef struct {
    float z[4];            /* the two low-pass biquads */
    float fe;              /* detector level (sets the hysteresis) */
    float sq;              /* comparator, +1 / -1 */
    float dl;              /* previous detector sample */
    float frac;            /* how far past the last crossing its sample was, 0..1 */
    float per[3];          /* the last three periods, samples */
    float target,inv;      /* 1 / median period (cycles a sample) and the median period */
    uint32_t count;        /* whole samples since the last rising crossing */
} FrostNoteTrack;
static inline __attribute__((always_inline)) void frost_nt_reset(FrostNoteTrack *t)
{unsigned k;for(k=0;k<4u;++k)t->z[k]=0.0f;t->fe=t->dl=t->frac=0.0f;t->sq=-1.0f;t->per[0]=t->per[1]=t->per[2]=400.0f;t->target=1.0f/400.0f;t->inv=400.0f;t->count=0;}
static inline __attribute__((always_inline)) float frost_nt_lp(float *z,float x,float b0,float a1,float a2)
{float y=b0*x+z[0];z[0]=2.0f*b0*x-a1*y+z[1];z[1]=b0*x-a2*y;return y;}
static inline __attribute__((always_inline)) float frost_nt_median(float a,float b,float c)
{return a>b?(b>c?b:(a>c?c:a)):(a>c?a:(b>c?c:b));}
/* One sample of the high-passed input d through one detector (low-pass coefficients of its two biquads).
 * Returns 1 on a rising crossing (the comparator went up). */
static inline __attribute__((always_inline)) unsigned frost_nt_step(FrostNoteTrack *t,float d,float b0,float a1,float a2,float c0,float c1,float c2)
{
    unsigned up=0u;float hy;
    d=frost_nt_lp(t->z,d,b0,a1,a2);d=frost_nt_lp(t->z+2,d,c0,c1,c2);
    t->fe+=(1.0f/(0.01f*FROST_FS))*((d<0.0f?-d:d)-t->fe);
    ++t->count;hy=FROST_NT_HYST*t->fe+FROST_NT_FLOOR;
    if(t->sq<0.0f){
        if(d>hy){
            t->sq=1.0f;up=1u;
            if(t->count>=FROST_NT_MINPER){
                const float fr=(d-hy)/(d-t->dl);   /* once a period */
                if(t->count<=FROST_NT_MAXPER){float m;t->per[0]=t->per[1];t->per[1]=t->per[2];t->per[2]=(float)t->count-fr+t->frac;
                    m=frost_nt_median(t->per[0],t->per[1],t->per[2]);t->target=1.0f/m;t->inv=m;}
                t->count=0;t->frac=fr;
            }
        }
    }else if(d< -hy)t->sq=-1.0f;
    t->dl=d;
    if(t->count>4u*FROST_NT_MAXPER)t->count=4u*FROST_NT_MAXPER;
    return up;
}
#define FROST_NT_LOW(t,d) frost_nt_step((t),(d),0.000135828398f,-1.95685128f,0.957394597f,0.000137544797f,-1.98157908f,0.982129258f)    /* 180 Hz */
#define FROST_NT_HIGH(t,d) frost_nt_step((t),(d),0.00193403935f,-1.83636964f,0.8441058f,0.00202657341f,-1.9242307f,0.932336991f)   /* 700 Hz */
/* Which detector names the note: 1 = the high one. */
static inline __attribute__((always_inline)) unsigned frost_nt_use_high(const FrostNoteTrack *lo,const FrostNoteTrack *hi)
{return lo->fe<FROST_NT_WEAK*hi->fe && hi->target>FROST_NT_SPLIT;}
static inline __attribute__((always_inline)) float frost_nt_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
static inline __attribute__((always_inline)) void frost_nt_flush_all(FrostNoteTrack *t)
{unsigned k;for(k=0;k<4u;++k)t->z[k]=frost_nt_flush(t->z[k]);t->fe=frost_nt_flush(t->fe);t->dl=frost_nt_flush(t->dl);}
#endif
