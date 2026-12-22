#include "modulation.h"
#include "../../engine/hot_code.h"
void frost_modulation_reset(FrostModulation *s)
{s->position=s->valid=0;s->phase=s->distance=0.0f;}
FROST_HOT static float modulation_tap(const FrostModulation *s,unsigned distance)
{
    unsigned i;if(distance>s->valid)return 0.0f;
    i=s->position>=distance?s->position-distance:s->position+FROST_MOD_SAMPLES-distance;
    return s->line.samples[i];
}
FROST_HOT FROST_LARGE_ONLY float frost_modulation_sample(FrostModulation *s,float input,const float *p,unsigned flanger)
{
    /* Cubic easing of a triangle: periodic C1 LFO in [-1,1], no sin/table IO.
     * Rate Hz [.05,5], depth [0,1]. Chorus p2=mix[0,1], flanger p2=regen[-.9,.9]. */
    float triangle=s->phase<0.5f?4.0f*s->phase-1.0f:3.0f-4.0f*s->phase;
    float lfo=triangle*(1.5f-0.5f*triangle*triangle);
#ifndef FROST_NATIVE_48K
    float desired=(flanger?3.0f+2.5f*p[1]*lfo:15.0f+10.0f*p[1]*lfo)*44.1f;
#else
    float desired=(flanger?3.0f+2.5f*p[1]*lfo:13.95f+10.0f*p[1]*lfo)*48.0f;
#endif
    float fraction,near,far,echo,write,mix=flanger?0.5f:p[2];unsigned distance;
    if(s->distance==0.0f)s->distance=desired;
    else if(desired>s->distance+0.5f)s->distance+=0.5f;
    else if(desired<s->distance-0.5f)s->distance-=0.5f;
    else s->distance=desired;
    distance=(unsigned)s->distance;fraction=s->distance-(float)distance;
    near=modulation_tap(s,distance);far=modulation_tap(s,distance+1u);
    echo=near+fraction*(far-near);
    write=input+(flanger?p[2]*echo:0.0f);
    if(write>16.0f)write=16.0f;else if(write< -16.0f)write=-16.0f;
    s->line.samples[s->position]=write;
    if(++s->position==FROST_MOD_SAMPLES)s->position=0;
    if(s->valid<FROST_MOD_SAMPLES)++s->valid;
#ifndef FROST_NATIVE_48K
    s->phase+=p[0]*(1.0f/44100.0f);if(s->phase>=1.0f)s->phase-=1.0f;
#else
    s->phase+=p[0]*(1.0f/48000.0f);if(s->phase>=1.0f)s->phase-=1.0f;
#endif
    return input+mix*(echo-input);
}
/* 9-slot work: a settled block in one call, with the ring position, LFO phase and
 * read distance in locals and the knobs read once. Same arithmetic in the same
 * order as n calls of frost_modulation_sample (bit-identical). */
FROST_HOT FROST_LARGE_ONLY void frost_modulation_block(FrostModulation *s,const float *x,float *y,unsigned n,const float *p,unsigned flanger)
{
    const float p0=p[0],depth=p[1],p2=p[2],mix=flanger?0.5f:p2;
    float *line=s->line.samples,phase=s->phase,dist=s->distance;unsigned position=s->position,valid=s->valid,i;
    for(i=0;i<n;++i){
        float input=x[i],triangle=phase<0.5f?4.0f*phase-1.0f:3.0f-4.0f*phase;
        float lfo=triangle*(1.5f-0.5f*triangle*triangle);
#ifndef FROST_NATIVE_48K
        float desired=(flanger?3.0f+2.5f*depth*lfo:15.0f+10.0f*depth*lfo)*44.1f;
#else
        float desired=(flanger?3.0f+2.5f*depth*lfo:13.95f+10.0f*depth*lfo)*48.0f;
#endif
        float fraction,near,far,echo,write;unsigned distance,k;
        if(dist==0.0f)dist=desired;
        else if(desired>dist+0.5f)dist+=0.5f;
        else if(desired<dist-0.5f)dist-=0.5f;
        else dist=desired;
        distance=(unsigned)dist;fraction=dist-(float)distance;
        if(distance>valid)near=0.0f;else{k=position>=distance?position-distance:position+FROST_MOD_SAMPLES-distance;near=line[k];}
        if(distance+1u>valid)far=0.0f;else{k=position>=distance+1u?position-(distance+1u):position+FROST_MOD_SAMPLES-(distance+1u);far=line[k];}
        echo=near+fraction*(far-near);
        write=input+(flanger?p2*echo:0.0f);
        if(write>16.0f)write=16.0f;else if(write< -16.0f)write=-16.0f;
        line[position]=write;
        if(++position==FROST_MOD_SAMPLES)position=0;
        if(valid<FROST_MOD_SAMPLES)++valid;
#ifndef FROST_NATIVE_48K
        phase+=p0*(1.0f/44100.0f);if(phase>=1.0f)phase-=1.0f;
#else
        phase+=p0*(1.0f/48000.0f);if(phase>=1.0f)phase-=1.0f;
#endif
        y[i]=input+mix*(echo-input);
    }
    s->phase=phase;s->distance=dist;s->position=position;s->valid=valid;
}
