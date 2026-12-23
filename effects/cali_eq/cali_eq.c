#include "cali_eq.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
/* Five-band graphic EQ at the slider frequencies of the classic California
 * lead amp (80, 240, 750, 2200, 6600 Hz). Same Regalia-Mitra sections as
 * EQ-9 (effects/dynamics): H = (1+K)/2 + (1-K)/2 * A(z) with a fixed
 * second-order lattice allpass A, so each band gives exactly K (the slider in
 * dB) at its centre when the others are flat and unity far away. The bands
 * are about 1.6 octaves apart, so each section is 1.6 octaves wide (EQ-9 uses
 * one octave): neighbouring sliders overlap like the original's broad
 * gyrator bands, and the famous "V" (lows and highs up, 750 down) needs no
 * extreme settings. k1 = -cos(w0), k2 = (1-tan(B/2))/(1+tan(B/2)),
 * B = w0*(2^0.8 - 2^-0.8), fs 48 kHz. Gains are recomputed only on change. */
const float frost_cali_eq_centres[FROST_CALI_EQ_BANDS]={80.0f,240.0f,750.0f,2200.0f,6600.0f};
static const float cali_eq_k[FROST_CALI_EQ_BANDS][2]={
    {-0.999945169f,0.987855841f},{-0.99950656f,0.964001138f},{-0.995184727f,0.891547185f},
    {-0.958819735f,0.709988045f},{-0.649448048f,0.289067994f}};
/* INSTR BASS: the same sections at a bass amp's five bands, 50, 125, 400, 1000 and 4000 Hz (same 1.6-octave
 * width; the sliders keep their names). A cold table: read once a sample by the band loop. */
static const float cali_eq_k_bass[FROST_CALI_EQ_BANDS][2] FROST_XRODATA={
    {-0.999978582f,0.992392636f},{-0.999866138f,0.981089006f},{-0.998629535f,0.940701858f},
    {-0.991444861f,0.857851129f},{-0.866025404f,0.520538674f}};
void frost_cali_eq_reset(FrostCaliEq *s)
{unsigned i;for(i=0;i<FROST_CALI_EQ_BANDS;++i)s->s[i][0]=s->s[i][1]=0.0f;for(i=0;i<=FROST_CALI_EQ_BANDS;++i){s->db[i]=0.0f;s->k[i]=1.0f;}}
/* 2026-12-19: block entry. The slider caches and the band table are settled once a block and the
 * ten section states stay in locals across the samples; each sample runs the same five sections with
 * the same expressions, so it is bit-identical to the old per-sample kernel (tests/block_reference.h
 * ref_cali_eq_sample). The sample entry is a one-sample block. */
FROST_HOT FROST_NOINLINE FROST_OVL(cali_eq) void frost_cali_eq_block(void *state,const float *xs,float *ys,unsigned n,const float *p,const float *p_start)
{
    FrostCaliEq *s=(FrostCaliEq *)state;unsigned i,j;const float (*kt)[2]=p[FROST_CALI_EQ_BANDS+1]>0.5f?cali_eq_k_bass:cali_eq_k;
    float st[FROST_CALI_EQ_BANDS][2],K[FROST_CALI_EQ_BANDS],k1[FROST_CALI_EQ_BANDS],k2[FROST_CALI_EQ_BANDS],out;(void)p_start;
    FROST_UNROLL(6)
    for(i=0;i<=FROST_CALI_EQ_BANDS;++i)if(p[i]!=s->db[i]){s->db[i]=p[i];s->k[i]=frost_db_to_gain(p[i]);}
    FROST_UNROLL(5)
    for(i=0;i<FROST_CALI_EQ_BANDS;++i){st[i][0]=s->s[i][0];st[i][1]=s->s[i][1];K[i]=s->k[i];k1[i]=kt[i][0];k2[i]=kt[i][1];}
    out=s->k[FROST_CALI_EQ_BANDS];
    for(j=0;j<n;++j){
        float x=xs[j];
        FROST_UNROLL(5)
        for(i=0;i<FROST_CALI_EQ_BANDS;++i){
            float v,u,a;
            v=x-k2[i]*st[i][1];u=v-k1[i]*st[i][0];
            a=k2[i]*v+st[i][1];
            st[i][1]=k1[i]*u+st[i][0];st[i][0]=u;
            x=0.5f*(1.0f+K[i])*x+0.5f*(1.0f-K[i])*a;
        }
        ys[j]=frost_rail(x*out,12.0f);
    }
    FROST_UNROLL(5)
    for(i=0;i<FROST_CALI_EQ_BANDS;++i){s->s[i][0]=st[i][0];s->s[i][1]=st[i][1];}
}
FROST_HOT FROST_NOINLINE FROST_OVL(cali_eq) float frost_cali_eq_sample(FrostCaliEq *s,float x,const float *p)
{float y;frost_cali_eq_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
