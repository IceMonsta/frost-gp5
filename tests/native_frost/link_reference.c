/* the whole model on one processor, then the same cab */
#include <string.h>
#include <stdlib.h>
#include "firmware/native_link/ctl/a2r.c"
#include "firmware/native_link/ctl/a2r_blob.c"
#include "firmware/native_link/ctl/native_model.h"
#include "firmware/native_link/ctl/native_cab.h"
#define CABQ_MAX_TAPS 512
#include "firmware/native_link/ctl/cab/cabq.h"
typedef struct{a2r_capture_t c;a2r_state_t s;cabq_t cab;int32_t h[60000];uint32_t f[1152];int off;} Ref;
void *rf_new(const uint32_t *f,unsigned n,const float *taps,int off){Ref *r=calloc(1,sizeof *r);float t[512];if(!f){f=frost_native_model;n=sizeof frost_native_model;}memcpy(r->f,f,n);
 if(a2r_capture_parse(&r->c,r->f,n)||a2r_bind_range(&r->s,&r->c.m,0,23,r->h,sizeof r->h))return 0;cabq_tables();r->cab.variant=1;for(int i=0;i<512;++i)t[i]=taps?taps[i]:frost_native_cab[i];cabq_set(&r->cab,t,512);r->off=off;return r;}
void rf_run(void *p,int model,const float *x,float *y){Ref *r=p;int32_t q[64],m[64],o[64];static int32_t res[192];for(int i=0;i<64;++i)q[i]=(int32_t)(x[i]*2147483648.0f);
 if(model)a2r_run(&r->s,q,0,res,m,1);else memcpy(m,q,256);if(r->off)memcpy(o,m,256);else cabq_run(&r->cab,m,o);for(int i=0;i<64;++i)y[i]=(float)o[i]*0x1p-31f;}
