#include "stutter.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define ST_EDGE (1.0f/144.0f)          /* HOLD on / off: 3 ms */
#define ST_RAMP (1.0f/(1.2f*FROST_FS)) /* MODE RAMP: 1.2 s */

void frost_stutter_reset(FrostStutter *s){s->phase=s->ramp=s->g=0.0f;s->env=1.0f;s->armed=0u;}

FROST_HOT FROST_NOINLINE FROST_OVL(stutter) void frost_stutter_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostStutter *s=(FrostStutter *)state;unsigned i;
    const unsigned hold=p[0]>=0.5f,mode=(unsigned)(p[4]+0.5f);
    const float inc=2.0f*frost_exp2(frost_clampf(p[1],0.0f,100.0f)*0.04f)*(1.0f/FROST_FS),   /* RATE: 2 .. 32 Hz */
        duty=frost_clampf(p[2],0.0f,100.0f)*0.01f,
        step=1.0f/(FROST_HALF_KHZ+6.96f*frost_clampf(p[3],0.0f,100.0f)),                             /* SLEW: 0.5 .. 15 ms */
        m0=mode==1u?0.5f:mode==2u?2.0f:1.0f,dm=(mode==1u?2.5f:mode==2u?0.35f:1.0f)-m0;
    float phase=s->phase,ramp=s->ramp,env=s->env,g=s->g;
    unsigned armed=s->armed|!hold,on=hold&&armed;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i];float e,target;
        if(on){
            if(g==0.0f){phase=ramp=0.0f;}   /* every press starts a new cycle, open */
            g+=ST_EDGE;if(g>1.0f)g=1.0f;
        }else{g-=ST_EDGE;if(g<0.0f)g=0.0f;}
        if(g==0.0f){env=1.0f;y[i]=xi;continue;}
        target=phase<duty?1.0f:0.0f;
        if(env<target){env+=step;if(env>target)env=target;}
        else if(env>target){env-=step;if(env<target)env=target;}
        e=env*env*(3.0f-2.0f*env);   /* rounded edges */
        y[i]=xi-xi*(g*(1.0f-e));
        phase+=inc*(m0+dm*ramp);if(phase>=1.0f)phase-=1.0f;
        ramp+=ST_RAMP;if(ramp>1.0f)ramp=1.0f;
    }
    s->phase=phase;s->ramp=ramp;s->env=env;s->g=g;s->armed=armed;
}
FROST_HOT FROST_NOINLINE FROST_OVL(stutter) float frost_stutter_sample(FrostStutter *s,float x,const float *p)
{float y;frost_stutter_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
