/* One effect alone, fed the same quiet tones (50 Hz .. 15 kHz) at the build's sample rate: its level in four bands.
 * tests/test_native_rate.py compares them with the levels measured the same way when the effects ran at 44.1 kHz. */
#define FROST_REVERB_INT16
#include "engine/bundle.c"
#include <math.h>
#include <string.h>
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
#define RATE 48000
static FrostChain chain;static FrostDelay ring;static FrostModulation mods[FROST_MOD_WORKSPACES];static FrostReverbWorkspace reverb;
static float in[2*RATE+64],out[2*RATE+64];
API unsigned rate_effects(void){return FROST_EFFECTS;}
API const char *rate_name(unsigned type){return frost_effect_find(type)->name;}
/* dB in bands around 120, 500, 2,000 and 7,000 Hz over the last 1.6 of 2 s; setting 0: the defaults; 1: the
 * parameters in turn at 85 % and 30 % of their ranges; 2: the other way round. Returns the chain's faults, or -1. */
API int rate_levels(unsigned type,unsigned setting,float *db)
{
    const FrostEffect *e=frost_effect_find(type);
    static const double centre[4]={120,500,2000,7000};unsigned types[FROST_SLOTS],i,k;const double w=6.283185307179586/RATE;
    if(in[100]==0.0f)for(i=0;i<2*RATE;++i){double t=(double)i/RATE,s=0;for(k=0;k<66;++k)s+=sin(6.283185307179586*50*pow(300.0,k/65.0)*t+k*k*2.4);in[i]=(float)(0.004*s*(1-exp(-t*50)));}
    memset(&ring,0,sizeof ring);memset(mods,0,sizeof mods);memset(&reverb,0,sizeof reverb);
    for(i=0;i<FROST_SLOTS;++i)types[i]=FROST_EMPTY;
    types[0]=type;frost_chain_commit_alone=1;frost_chain_init(&chain);
    frost_chain_bind_delay(&chain,&ring);frost_chain_bind_modulation(&chain,mods);frost_chain_bind_reverb(&chain,&reverb);
    if(!frost_chain_configure(&chain,types,FROST_SLOTS))return -1;
    frost_chain_enable(&chain,0,1);
    if(setting)for(k=0;k<e->parameter_count;++k){
        const FrostParameter *q=&e->parameters[k];float v=q->minimum+(((k^setting)&1u)?0.85f:0.3f)*(q->maximum-q->minimum);
        frost_chain_set(&chain,0,k,q->maximum-q->minimum<20.0f && q->maximum==(float)(int)q->maximum?(float)(int)(v+0.5f):v);
    }
    for(i=0;i<2*RATE;i+=64)frost_chain_process_guarded(&chain,in+i,out+i,64,0);
    for(k=0;k<4;++k){
        double a=sin(w*centre[k])/1.4,c=cos(w*centre[k]),n=1/(1+a),x1=0,x2=0,y1=0,y2=0,sum=0;
        for(i=0;i<2*RATE;++i){double x=out[i],y=n*(a*(x-x2)+2*c*y1-(1-a)*y2);x2=x1;x1=x;y2=y1;y1=y;if(i>=2*RATE/5)sum+=y*y;}
        db[k]=(float)(10*log10(sum/(1.6*RATE)+1e-12));
    }
    return (int)chain.faults;
}
