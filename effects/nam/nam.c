/* The native NAM block. The model runs on the controller: all work is in firmware/dsp/nam_link.h. */
#include "nam.h"
#include "../common/frost_dsp.h"
#include "../eq/tone.h"
#include "../../engine/hot_code.h"
#include "../../engine/metadata.h"
#include "../../engine/overlay_far_on.h"
unsigned (*frost_nam_fn)(const float *x,float *y,unsigned on);
#ifdef FROST_OVERLAYS
FrostBlockFn frost_nam_block_kernel=0;
#else
FrostBlockFn frost_nam_block_kernel=frost_nam_block;
#endif
void frost_nam_reset(FrostNam *s){unsigned i;s->tone[0]=s->tone[1]=0.0f;s->wet=-1.0f;for(i=0;i<FROST_IR_CUT_STATE;++i)s->cut[i]=0.0f;}
/* A knob's glide can stop a hair before its flat value. */
#define FROST_NAM_FLAT(db) ((db)<0.001f && (db)>-0.001f)
FROST_TONE_INLINE unsigned nam_tone_flat(const float *p){return FROST_NAM_FLAT(p[3]) && FROST_NAM_FLAT(p[4]) && FROST_NAM_FLAT(p[5]);}
/* The gains of x and of the two filters of frost_tone_sample, whose sum is that function's result. */
FROST_TONE_INLINE void nam_tone(const float *p,float *g)
{float b=frost_db_to_gain(p[3]),m=frost_db_to_gain(p[4]),t=frost_db_to_gain(p[5]);g[0]=t;g[1]=m-t;g[2]=b-m;}
/* p[1] input drive, p[2] level, p[3..5] tone, p[6..8] the cab's volume and cuts; ramped across the block like every
 * other block (the cuts move once a block). The NAM needs whole blocks. */
FROST_HOT FROST_OVL(nam) void frost_nam_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostNam *s=(FrostNam *)state;float t[64],top,g=p[FROST_PARAMETERS]!=0.0f?frost_db_to_gain(p[1]):1.0f,l=frost_level(p[2]),g0=g,l0=l,dg,dl;unsigned i,cab,flat,on=p[FROST_PARAMETERS]!=0.0f;
    if(n!=64u || !frost_nam_fn){for(i=0;i<n;++i)y[i]=0.0f;return;}
    if(p_start){g0=p_start[FROST_PARAMETERS]!=0.0f?frost_db_to_gain(p_start[1]):1.0f;l0=frost_level(p_start[2]);}
    dg=(g-g0)*(1.0f/64.0f);
    for(i=0;i<64u;++i){g0+=dg;t[i]=x[i]*g0;}
    cab=frost_nam_fn(t,y,on);
    frost_nam_pair.from=0;
    if(!on || p_start){for(i=0;i<64u;++i)frost_nam_pair.mix[i]=y[i];frost_nam_pair.from=frost_nam_pair.mix;}
    if(!on && !p_start){s->tone[0]=s->tone[1]=s->cut[0]=s->wet=0.0f;return;}   /* off: the chain passes the input */
    flat=nam_tone_flat(p) && (!p_start || nam_tone_flat(p_start));
    if(flat)s->tone[0]=s->tone[1]=0.0f;
    else{
        float a[3],d[3],z0=s->tone[0],z1=s->tone[1];
        nam_tone(p,d);nam_tone(p_start?p_start:p,a);
        for(i=0;i<3u;++i)d[i]=(d[i]-a[i])*(1.0f/64.0f);
        for(i=0;i<64u;++i){
            float v=y[i];
            z0+=0.03219703f*(v-z0);z1+=0.2790958f*(v-z1);a[0]+=d[0];a[1]+=d[1];a[2]+=d[2];
            y[i]=v*a[0]+z1*a[1]+z0*a[2];
        }
        s->tone[0]=z0;s->tone[1]=z1;
    }
    if(cab){
        l*=frost_level(p[6]);l0*=frost_level(p_start?p_start[6]:p[6]);
        if(p[7]>=20.0f || p[8]<19999.0f)(void)FROST_FAR(frost_ir_cut_block)(s->cut,p[7],p[8]<19999.0f?p[8]:20000.0f,y,y);
        else s->cut[0]=0.0f;   /* the filters start from rest */
    }
    dl=(l-l0)*(1.0f/64.0f);top=l>l0?l:l0;
    if(flat && top<=4.0f)for(i=0;i<64u;++i){l0+=dl;y[i]*=l0;}   /* no more than LEVEL alone can add */
    /* Everything up together can pass the chain's limit of 16, which would mute it. */
    else for(i=0;i<64u;++i){float v;l0+=dl;v=y[i]*l0;y[i]=v>8.0f?8.0f:v<-8.0f?-8.0f:v;}
    if(p_start){   /* the same glide as the block's own on/off fade, between the cabinet alone and NAM with cabinet */
        float w=s->wet<0.0f?p_start[FROST_PARAMETERS]:s->wet,to=p[FROST_PARAMETERS],*m=frost_nam_pair.mix;
        for(i=0;i<64u;++i){w+=0.004525f*(to-w);m[i]+=w*(y[i]-m[i]);}
        s->wet=w;
    }else s->wet=1.0f;
}
FROST_HOT FROST_NOINLINE FROST_OVL(nam) float frost_nam_sample(FrostNam *s,float x,const float *p)
{(void)s;(void)x;(void)p;return 0.0f;}
#include "../../engine/overlay_far_off.h"
/* spare: unused. It keeps the overlay pool behind it at its address, which the pedal's timing depends on. */
#if defined(__arm__) && defined(GP5_FIRMWARE)
FROST_LARGE_WORKSPACE
#endif
__attribute__((used)) FrostNamPair frost_nam_pair;
