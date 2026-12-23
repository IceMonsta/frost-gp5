/* BASSEQ: a seven-band bass graphic EQ for the Frost GP-5, written for this firmware (see basseq.h). */
#include "basseq.h"
#include <stdint.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

const float frost_basseq_centres[FROST_BASSEQ_BANDS] FROST_XRODATA={50.0f,120.0f,400.0f,500.0f,800.0f,4500.0f,10000.0f};
/* k1 = -cos(w0), k2 = (1 - tan(B/2)) / (1 + tan(B/2)) at 48 kHz; B one octave or, for the mids, two thirds. */
static const float bq_k[FROST_BASSEQ_BANDS][2] FROST_XRODATA={
    {-0.999978582f,0.995382673f},   /* 50 Hz, 1 octave */
    {-0.999876632f,0.988954024f},   /* 120 Hz, 1 octave */
    {-0.998629535f,0.975881929f},   /* 400 Hz, 2/3 octave */
    {-0.997858923f,0.969942199f},   /* 500 Hz, 2/3 octave */
    {-0.994521895f,0.952331675f},    /* 800 Hz, 2/3 octave */
    {-0.831469612f,0.651085629f},   /* 4.5 kHz, 1 octave */
    {-0.258819045f,0.334275047f}};  /* 10 kHz, 1 octave */
void frost_basseq_reset(FrostBassEq *s)
{unsigned i;for(i=0;i<FROST_BASSEQ_BANDS;++i){s->s[i][0]=s->s[i][1]=0.0f;s->db[i]=0.0f;s->k[i]=1.0f;}}
/* One call per block, as EQ-9: the knob check runs once, then each band runs over the whole block (a plain
 * cascade, so the order of operations per sample is the same in a block and a sample: bit-identical). */
FROST_HOT FROST_NOINLINE FROST_OVL(basseq) void frost_basseq_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostBassEq *s=(FrostBassEq *)state;unsigned i,f;(void)p_start;
    for(i=0;i<FROST_BASSEQ_BANDS;++i){union {float f;uint32_t u;} a,b;a.f=p[i];b.f=s->db[i];
        if(a.u!=b.u){s->db[i]=p[i];s->k[i]=frost_db_to_gain(p[i]);}}
    for(f=0;f<n;++f)y[f]=x[f];
    for(i=0;i<FROST_BASSEQ_BANDS;++i){
        const float k1=bq_k[i][0],k2=bq_k[i][1],K=s->k[i],g0=0.5f*(1.0f+K),g1=0.5f*(1.0f-K);float s0=s->s[i][0],s1=s->s[i][1];
        for(f=0;f<n;++f){
            float xv=y[f],v,u,a;
            v=xv-k2*s1;u=v-k1*s0;
            a=k2*v+s1;
            s1=k1*u+s0;s0=u;
            y[f]=g0*xv+g1*a;
        }
        s->s[i][0]=s0;s->s[i][1]=s1;
    }
    {const float kl=frost_db_to_gain(p[FROST_BASSEQ_BANDS]);for(f=0;f<n;++f)y[f]=frost_rail(y[f]*kl,12.0f);}
}
FROST_HOT FROST_NOINLINE FROST_OVL(basseq) float frost_basseq_sample(FrostBassEq *s,float x,const float *p)
{float y;frost_basseq_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
