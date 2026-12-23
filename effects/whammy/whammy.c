/* WHAMMY: a pedal pitch shifter for the Frost GP-5, written for this firmware (see whammy.h). */
#include "whammy.h"
#include <stddef.h>
#include "../common/frost_dsp.h"
#include "../wah/wah.h"   /* frost_expression_q: the expression pedal, as WAH reads it */
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
#define FROST_PS_PREFIX whammy
#define FROST_PS_FN FROST_HOT FROST_NOINLINE FROST_OVL(whammy) static
#define FROST_PS_SMALL FROST_COLD
#include "../common/pitch_shift_impl.h"
#undef FROST_PS_PREFIX
#undef FROST_PS_FN
typedef char frost_whammy_history_fits[(sizeof(FrostPsHistory)==sizeof(FrostModulation))?1:-1];
#define WH_DOWN_MIN 64.0f     /* lowering: DROP's band */
#define WH_UP_MIN 32.0f       /* raising: OCTAVE's up voice */
#define WH_HOLD 1197u         /* no splice for 25 ms after a pick attack */
#define WH_GLIDE (1.0f/(0.010f*FROST_FS))
#define WH_XFADE 0.5f         /* semitones: dry .. shifted crossfade near the heel */

static inline __attribute__((always_inline)) float wh_exp2(float x)   /* 2^x, x in [-20, 20], inline (as STEPS) */
{
    union {float f;uint32_t u;} v;int i;float fr;
    if(x<-20.0f)x=-20.0f;else if(x>20.0f)x=20.0f;
    i=(int)(x+32.0f)-32;fr=x-(float)i;v.u=(uint32_t)(i+127)<<23;
    return v.f*(1.0f+fr*(0.6960656f+fr*(0.2244002f+fr*0.0794938f)));
}
/* Splicer bands, built per call with field stores (the constants stay in this module's code). */
static inline __attribute__((always_inline)) void wh_config(FrostPsConfig *c,float dmin,float dmax,unsigned jmin,unsigned jmax,unsigned every,unsigned refresh,unsigned fade_min,unsigned fade_max)
{c->ratio=1.0f;c->dmin=dmin;c->dmax=dmax;c->jmin=jmin;c->jmax=jmax;c->good=0.97f;c->every=every;c->phase=0u;c->refresh=refresh;c->fade_min=fade_min;c->fade_max=fade_max;}

void frost_whammy_reset(FrostWhammy *s)
{
    if(s->ring)frost_ps_zero(s->ring,sizeof(FrostPsHistory));
    frost_ps_zero(&s->in,sizeof *s-offsetof(FrostWhammy,in));
    s->head.d=s->head.d_old=WH_DOWN_MIN;s->ratio=1.0f;
}
FROST_HOT FROST_NOINLINE FROST_COLD FROST_OVL(whammy) void frost_whammy_block(void *state,const float *x,float *y,unsigned count,const float *p,const float *p_start)
{
    FrostWhammy *s=(FrostWhammy *)state;FrostPsHistory *h=(FrostPsHistory *)(void *)s->ring;FrostPsConfig down,up;unsigned i;
    const unsigned k=p[0]<=0.0f?0u:p[0]>=6.0f?6u:(unsigned)(p[0]+0.5f);
    const uint32_t q=frost_expression_q;
    const float pedal=p[2]>=0.5f && q?(float)(q-1u)*(1.0f/127.0f):frost_clampf(p[1],0.0f,100.0f)*0.01f,
        top=k==0u?-12.0f:k==1u?-7.0f:k==2u?5.0f:k==3u?7.0f:k==4u?12.0f:k==5u?24.0f:-24.0f,
        semis=p[3]>=0.5f?0.25f*pedal:top*pedal,
        target=wh_exp2(semis*(1.0f/12.0f)),
        wtarget=(semis<0.0f?-semis:semis)>=WH_XFADE?1.0f:(semis<0.0f?-semis:semis)*(1.0f/WH_XFADE),
        mix=frost_clampf(p[4],0.0f,100.0f)*0.01f,
        level=frost_clampf(p[5],0.0f,100.0f)*0.02f;
    float ratio=s->ratio,wet=s->wet;
    (void)p_start;
    if(!h){for(i=0;i<count;++i)y[i]=level*x[i];return;}   /* no workspace: dry */
    /* Two octaves away the head moves 0.75 (down) or 3 (up) samples a sample: shorter fades and a faster scan keep
     * it inside the history between splices. */
    if(target<0.4f)wh_config(&down,WH_DOWN_MIN,1600.0f,512u,1400u,2u,1u,64u,256u);
    else wh_config(&down,WH_DOWN_MIN,1600.0f,32u,1400u,4u,1u,128u,1024u);
    if(target>2.5f)wh_config(&up,WH_UP_MIN,1900.0f,512u,1600u,1u,0u,32u,128u);
    else wh_config(&up,WH_UP_MIN,1650.0f,64u,1336u,2u,0u,64u,256u);
    for(i=0;i<count;++i){
        const float in=x[i];float v=0.0f;
        const unsigned was=ratio>1.0f;
        ratio+=WH_GLIDE*(target-ratio);wet+=WH_GLIDE*(wtarget-wet);if(wet<1e-6f)wet=0.0f;
        {const unsigned raising=ratio>1.0f;FrostPsConfig *c=raising?&up:&down;
         if(raising!=was){s->head.state=FROST_PS_IDLE;s->head.best=0;}   /* crossing unity: a search for the other direction starts fresh */
         if(whammy_ps_input(&s->in,h,in,raising,WH_HOLD)){
             if(raising)s->head.best=0;   /* a new note: the raising search starts again from the minimum jump */
             else if(s->head.d>WH_DOWN_MIN+32.0f)frost_ps_jump(&s->head,WH_DOWN_MIN,48u);
         }
         if(wet>0.0f){c->ratio=ratio;if(raising && target<=2.5f)c->every=frost_ps_up_every(ratio);v=whammy_ps_splice(&s->head,h,c,raising || !h->hold);}
         else frost_ps_splicer_reset(&s->head,WH_DOWN_MIN);   /* at the heel: dry, the head waits at its shortest delay */
        }
        v=in+wet*(v-in);
        y[i]=level*(in+mix*(v-in));
    }
    s->ratio=ratio;s->wet=wet;
}
FROST_HOT FROST_NOINLINE FROST_OVL(whammy) float frost_whammy_sample(FrostWhammy *s,float x,const float *p)
{float y;frost_whammy_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
