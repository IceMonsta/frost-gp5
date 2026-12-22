#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
void ct_files(const char *,const char *);void ct_init(void);void ct_exchange(const void *,void *,unsigned,unsigned);void ct_service(unsigned,unsigned,unsigned);unsigned ct_stage(void),ct_warm(void);uint32_t ct_refused(void);const float *ct_taps(void);extern uint32_t ct_rec[64];
int ds_init(void);const void *ds_begin(void);void *ds_rx(void);void ds_nam(const float *,float *);void ds_ir(const float *,float *);void ds_end(void);void ds_record(unsigned);uint32_t ds_played(unsigned),ds_stat(unsigned);
void *rf_new(const uint32_t *,unsigned,const float *,int);void rf_run(void *,int,const float *,float *);
enum{NONE,NAM,IR};static unsigned B,lag=8,bad;static float in[1<<16][64],out[1<<16][64];static unsigned model,cab=1,ir,rec_bad,play_bad;static uint32_t lastplay;static int checkmedia;
static void step(int kind,unsigned lose){unsigned i;static uint32_t s=1;static float lp;for(i=0;i<64;++i){s=s*1664525u+1013904223u;lp+=0.1f*((float)(int32_t)s*0x1p-31f*0.2f*(1.1f+sinf(B*0.03f))-lp);in[B][i]=lp;}
 ds_record(B);const void *t=ds_begin();if(t)ct_exchange(t,ds_rx(),lag,lose);
 if(checkmedia){for(i=0;i<64;++i){uint32_t w=(B*64+(i&~1u)+(i&1u))&0x7fff;/* mono: low half of each sample */if(ct_rec[i]!=(w|w<<16))++rec_bad;}
  uint32_t p=ds_played(0);if(p!=lastplay+1||ds_played(63)!=p+63)++play_bad;lastplay=p;}
 if(kind==NAM)ds_nam(in[B],out[B]);else if(kind==IR)ds_ir(in[B],out[B]);else memset(out[B],0,256);ds_end();
 ct_service(model,cab,ir);++B;}
static void run(int k,unsigned n){while(n--)step(k,0);}
static void check(const char *what,int ok){printf("%-58s %s\n",what,ok?"ok":"FAIL");bad|=!ok;}
/* the last n blocks against the reference that heard the input from `from` on, four blocks late */
static double snr(void *r,int m,unsigned from,unsigned n){double e=0,p=0;float y[64];unsigned b,i;for(b=from;b+4<B;++b){rf_run(r,m,in[b],y);if(b+4>=B-n)for(i=0;i<64;++i){double d=out[b+4][i]-y[i];e+=d*d;p+=(double)y[i]*y[i];}}return p>0?10*log10(p/(e+1e-30)):-99;}
static double power(unsigned a,unsigned b){double p=0;for(;a<b;++a)for(int i=0;i<64;++i)p+=out[a][i]*out[a][i];return p;}
int main(int c,char **v){char t[120];double d;(void)c;ct_files(v[1],v[2]);static uint32_t f[1152];FILE *h=fopen(v[1],"rb");unsigned n=(unsigned)fread(f,1,sizeof f,h);fclose(h);static uint32_t cb[516];h=fopen(v[2],"rb");if(fread(cb,1,sizeof cb,h)<100)return 9;fclose(h);const float *stored=(const float *)(cb+4);
 if(!ds_init())return 8;ct_init();
 run(NAM,900);d=snr(rf_new(0,0,0,0),1,0,300);sprintf(t,"built-in model and cab against one processor: %.1f dB",d);check(t,d>70);check("loaded at once, none refused, no resync",ds_stat(3)>=1&&ds_stat(3)<=3&&!ds_stat(4)&&!ds_stat(2));
 checkmedia=1;lastplay=ds_played(0);step(NAM,0);rec_bad=play_bad=0;run(NAM,300);check("USB: recording mono on both sides, playback in order",!rec_bad&&!play_bad);
 unsigned b0=B;model=1;run(NAM,800);d=snr(rf_new(f,n,0,0),1,b0-1,300);sprintf(t,"stored model: %.1f dB",d);check(t,d>70);check("USB unbroken by the model change",!rec_bad&&!play_bad);
 {unsigned q=0,b;for(b=b0;b<B;++b)if(power(b,b+1)==0)++q;sprintf(t,"silence at the model change: %u blocks (%.0f ms)",q,q*64/48.0);check(t,q>50&&q<130);}
 model=2;run(NAM,300);check("damaged model refused, the sound goes on",ct_refused()==0x77777&&ds_stat(8)&&ct_stage()==0);model=1;run(NAM,20);
 b0=B;cab=2;run(NAM,400);d=snr(rf_new(f,n,stored,0),1,b0-300,200);sprintf(t,"stored cab: %.1f dB",d);check(t,d>70);
 {unsigned q=0,b;for(b=b0;b<B;++b)if(power(b,b+1)==0)++q;sprintf(t,"silence at the cab change: %u blocks",q);check(t,q<20);}
 b0=B;cab=0;run(NAM,400);d=snr(rf_new(f,n,0,1),1,b0-300,200);sprintf(t,"cab NONE: %.1f dB",d);check(t,d>70);
 cab=3;run(NAM,400);d=snr(rf_new(f,n,0,0),1,B-800,200);sprintf(t,"damaged cab plays the built-in one: %.1f dB",d);check(t,d>70);
 cab=1;run(NAM,50);b0=B;run(NONE,100);check("no block: link stays in step",ds_stat(7)&&!ds_stat(2));cab=1;ir=1;run(NONE,20);check("cab change without any block completes",ct_stage()==0);
 run(IR,300);d=snr(rf_new(0,0,ct_taps(),0),0,b0+120,150);sprintf(t,"IR block, 44.1 kHz file: %.1f dB",d);check(t,d>70);
 {const float *w=ct_taps();float s=0,m=0;for(int i=0;i<512;++i){s+=w[i];m+=w[i]*i;}sprintf(t,"its tap 40 lands at %.2f (43.54), gain %.4f (1)",m/s,s);check(t,fabsf(m/s-43.54f)<.05f&&fabsf(s-1.0f)<.002f);}
 ir=0;run(IR,200);check("IR cab change completes, sound on",ct_stage()==0&&ds_stat(8));
 b0=B;run(NAM,60);{int quiet=power(b0+8,b0+60)==0;check("NAM back after IR: silent until its history is clean",quiet);}run(NAM,500);d=snr(rf_new(f,n,0,0),1,b0,200);sprintf(t,"and then right: %.1f dB",d);check(t,d>70);
 checkmedia=0;for(int k=0;k<40;++k){run(NAM,9);step(NAM,1);}run(NAM,20);{int fin=1;for(unsigned b=0;b<B;++b)for(int i=0;i<64;++i)if(!isfinite(out[b][i])||fabsf(out[b][i])>1.0f)fin=0;check("lost frames: no resync, output finite and below 1",fin&&!ds_stat(2));}
 b0=B;run(NAM,500);d=snr(rf_new(f,n,0,0),1,b0-0,200);sprintf(t,"after the losses: %.1f dB",d);check(t,d>70);
 for(int k=0;k<60;++k)step(NAM,1);run(NAM,300);check("a long break recovers",ds_stat(8));
 {int lb=0;for(lag=0;lag<33;lag+=(lag<5?1:7)){run(NAM,10);if(!ds_stat(8)){printf("lag %u\n",lag);lb=1;}}check("every offset of the reply",!lb);}
 printf("frames good %u, bad %u, resyncs %u, loads %u\n%s\n",ds_stat(0),ds_stat(1),ds_stat(2),ds_stat(3),bad?"FAILED":"PASSED");return bad;}
