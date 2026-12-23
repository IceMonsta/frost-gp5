#include "chorus.h"
#include "../common/frost_bass.h"
#include "../../engine/hot_code.h"
FROST_HOT float frost_chorus_sample(FrostModulation *s,float input,const float *parameters)
{return frost_modulation_sample(s,input,parameters,0);}
/* Settled block entry: state is the slot's effect state, whose first word is the
 * chorus's FrostModulation pointer (FrostEffectState.modulation), then FrostChorusState's blp.
 * INSTR BASS: the chorus takes only the highs above a 120 Hz split and the lows pass clean. The highs go
 * through the GTR kernel unchanged (y = lp + hi + mix * (echo - hi), so the lows keep unity gain and phase);
 * the second pass recomputes the same one-pole from the block's start value, so it needs x and y apart
 * (block_settled and the sample entry pass separate buffers). */
FROST_HOT FROST_LARGE_ONLY void frost_chorus_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostChorusState *c=(FrostChorusState *)state;
    (void)p_start;
    if(!frost_bass_on(p[3])){c->blp=0.0f;frost_modulation_block(c->ring,x,y,n,p,0);return;}
    {
        const float g=frost_onepole(120.0f);float lp=c->ring->valid?c->blp:0.0f,lo=lp;unsigned i;
        for(i=0;i<n;++i)y[i]=frost_bass_split(&lp,x[i],g);
        frost_modulation_block(c->ring,y,y,n,p,0);
        for(i=0;i<n;++i){lo+=g*(x[i]-lo);y[i]+=lo;}
        c->blp=lp;
    }
}
/* The slot's per-sample entry: a one-sample block (frost_modulation_block is bit-identical to
 * frost_modulation_sample, so GTR keeps the old samples). Out of line: one copy in LARGE. */
FROST_HOT FROST_NOINLINE FROST_LARGE_ONLY float frost_chorus_slot_sample(void *state,float input,const float *parameters)
{float y;frost_chorus_block(state,&input,&y,1u,parameters,0);return y;}
