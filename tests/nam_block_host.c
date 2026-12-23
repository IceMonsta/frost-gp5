/* The NAM block's own controls through the engine, with a wire in place of the controller (firmware/dsp/nam_link.h). */
#include "library_host.c"
#include "../engine/load_budget.h"
static unsigned nb_cab_on=1;static float nb_scale=1.0f;
static unsigned nb_wire(const float *x,float *y,unsigned on){(void)on;unsigned i;for(i=0;i<64u;++i)y[i]=x[i]*nb_scale;return nb_cab_on;}
static FrostInstance nb;static FrostModulation nb_ring;
API void nb_start(unsigned cab,float scale){nb_cab_on=cab;nb_scale=scale;frost_nam_fn=nb_wire;frost_instance_init_workspace(&nb,FROST_NAM,&nb_ring);nb.wet=nb.wet_target=1.0f;}
API void nb_cab(unsigned cab){nb_cab_on=cab;}
API int nb_set(unsigned p,float v){const FrostParameter *q=&frost_effect_find(FROST_NAM)->parameters[p];if(v<q->minimum || v>q->maximum)return 0;nb.target[p]=v;return 1;}
/* Whole blocks in place: samples before the first one the chain would refuse. */
API unsigned nb_run(float *x,unsigned blocks){unsigned b,n;for(b=0;b<blocks;++b){n=frost_instance_process(&nb,x+64u*b,64u);if(n!=64u)return 64u*b+n;}return 64u*blocks;}
API float nb_kept(void){float v=0.0f;unsigned i;for(i=0;i<2u;++i)v+=nb.state.nam.tone[i]*nb.state.nam.tone[i];for(i=0;i<FROST_IR_CUT_STATE;++i)v+=nb.state.nam.cut[i]*nb.state.nam.cut[i];return v;}
API void nb_on(unsigned on){nb.wet_target=(float)(on!=0u);}
/* The NAM, and what an IR block right after it hears. */
API unsigned nb_pair(float *x,float *ir,unsigned blocks)
{unsigned b,i;for(b=0;b<blocks;++b){float *p=x+64u*b;if(frost_instance_process(&nb,p,64u)!=64u)return 0;for(i=0;i<64u;++i)ir[64u*b+i]=frost_nam_pair.from?frost_nam_pair.from[i]:p[i];}return 1;}
/* The IR block's cuts and the EQ block's bands on their own, for comparison. */
API void nb_cut(float *x,unsigned blocks,float low,float high)
{float z[FROST_IR_CUT_STATE]={0};unsigned b;for(b=0;b<blocks;++b)(void)frost_ir_cut_block(z,low,high,x+64u*b,x+64u*b);}
API void nb_tone(float *x,unsigned n,const float *db)
{float z[2]={0,0},g[3];unsigned i;for(i=0;i<3u;++i)g[i]=frost_db_to_gain(db[i]);for(i=0;i<n;++i)x[i]=frost_tone_sample(x[i],g,z);}
/* Whether a full chain takes an edit: the NAM beside `used` hundred cycles of other effects is decided by its mode. */
API unsigned nb_mode(const float *p){return frost_load_nam_mode(p);}
API unsigned nb_cost(unsigned mode){return frost_load_mode_cost(FROST_NAM,mode);}
