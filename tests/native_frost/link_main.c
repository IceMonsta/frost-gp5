#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
void ct_files(const char *,const char *);void ct_init(void);void ct_exchange(const void *,void *,unsigned,unsigned);void ct_service(unsigned,unsigned,unsigned);unsigned ct_stage(void),ct_warm(void);uint32_t ct_refused(void);const float *ct_taps(void);extern uint32_t ct_rec[64];
int ds_init(void);const void *ds_begin(void);void *ds_rx(void);void ds_nam(const float *,float *);unsigned ds_cab(void);void ds_ir(const float *,float *);void ds_pair(const float *,float *,unsigned);void ct_ir_block(unsigned,unsigned);void ds_end(void);void ds_record(unsigned);uint32_t ds_played(unsigned),ds_stat(unsigned);
int ds_control(unsigned);void ds_loader(void),ds_busy(int);void ct_watch(void),ct_poll(unsigned),ct_fail(unsigned,unsigned);unsigned ct_watched(unsigned);
void *rf_new(const uint32_t *,unsigned,const float *,int);void rf_run(void *,int,const float *,float *);
enum{NONE,NAM,IR,PAIR,PAIR_DRY};static unsigned B,lag=8,bad;static float in[1<<16][64],out[1<<16][64];static unsigned model,cab=1,ir,rec_bad,play_bad;static uint32_t lastplay;static int checkmedia;
static void step(int kind,unsigned lose){unsigned i;static uint32_t s=1;static float lp;for(i=0;i<64;++i){s=s*1664525u+1013904223u;lp+=0.1f*((float)(int32_t)s*0x1p-31f*0.2f*(1.1f+sinf(B*0.03f))-lp);in[B][i]=lp;}
 ds_record(B);const void *t=ds_begin();if(t)ct_exchange(t,ds_rx(),lag,lose);
 if(checkmedia){for(i=0;i<64;++i){uint32_t w=(B*64+(i&~1u)+(i&1u))&0x7fff;/* mono: low half of each sample */if(ct_rec[i]!=(w|w<<16))++rec_bad;}
  uint32_t p=ds_played(0);if(p!=lastplay+1||ds_played(63)!=p+63)++play_bad;lastplay=p;}
 if(kind==NAM)ds_nam(in[B],out[B]);else if(kind==IR)ds_ir(in[B],out[B]);else if(kind>=PAIR)ds_pair(in[B],out[B],kind==PAIR);else memset(out[B],0,256);ds_end();
 ct_service(model,cab,ir);++B;}
static void run(int k,unsigned n){while(n--)step(k,0);}
static void check(const char *what,int ok){printf("%-58s %s\n",what,ok?"ok":"FAIL");bad|=!ok;}
/* the last n blocks against the reference that heard the input from `from` on, four blocks late */
static double snr(void *r,int m,unsigned from,unsigned n){double e=0,p=0;float y[64];unsigned b,i;for(b=from;b+4<B;++b){rf_run(r,m,in[b],y);if(b+4>=B-n)for(i=0;i<64;++i){double d=out[b+4][i]-y[i];e+=d*d;p+=(double)y[i]*y[i];}}return p>0?10*log10(p/(e+1e-30)):-99;}
static double power(unsigned a,unsigned b){double p=0;for(;a<b;++a)for(int i=0;i<64;++i)p+=out[a][i]*out[a][i];return p;}
int main(int c,char **v){char t[120];double d;(void)c;ct_files(v[1],v[2]);static uint32_t f[1152];FILE *h=fopen(v[1],"rb");unsigned n=(unsigned)fread(f,1,sizeof f,h);fclose(h);const float *stored=ct_taps();   /* the IR file that plays, at 48 kHz */
 if(!ds_init())return 8;ct_init();
 run(NAM,900);d=snr(rf_new(0,0,0,0),0,0,300);sprintf(t,"no capture: the guitar through the built-in cab, %.1f dB",d);check(t,d>70);check("no resync",!ds_stat(2));
 checkmedia=1;lastplay=ds_played(0);step(NAM,0);rec_bad=play_bad=0;run(NAM,300);check("USB: recording mono on both sides, playback in order",!rec_bad&&!play_bad);
 unsigned b0=B;model=1;run(NAM,800);d=snr(rf_new(f,n,0,0),1,b0-1,300);sprintf(t,"stored model: %.1f dB",d);check(t,d>70);check("USB unbroken by the model change",!rec_bad&&!play_bad);
 {unsigned q=0,b;for(b=b0;b<B;++b)if(power(b,b+1)==0)++q;sprintf(t,"silence at the model change: %u blocks (%.0f ms)",q,q*64/48.0);check(t,q>50&&q<130);}
 b0=B;model=0;run(NAM,400);d=snr(rf_new(0,0,0,0),0,b0-10,200);sprintf(t,"capture taken away: the guitar again, %.1f dB",d);check(t,d>70);
 b0=B;model=3;run(NAM,100);{unsigned q=0,b;for(b=b0;b<B;++b)q+=power(b,b+1)==0;d=snr(rf_new(0,0,0,0),0,b0-100,50);sprintf(t,"an empty place is no capture either: %.1f dB",d);check(t,d>70&&!q);}
 b0=B;model=1;run(NAM,800);d=snr(rf_new(f,n,0,0),1,b0-1,300);sprintf(t,"and back to the stored one: %.1f dB",d);check(t,d>70);
 model=2;run(NAM,300);check("damaged model refused, the sound goes on",ct_refused()==0x77777&&ds_stat(8)&&ct_stage()==0);model=1;run(NAM,20);
 b0=B;ir=2;run(NAM,400);d=snr(rf_new(f,n,stored,0),1,b0-300,200);sprintf(t,"an IR file as the NAM's cab: %.1f dB",d);check(t,d>70);
 {unsigned q=0,b;for(b=b0;b<B;++b)if(power(b,b+1)==0)++q;sprintf(t,"silence at the cab change: %u blocks",q);check(t,q<20);}
 check("the DSP knows a cab plays",ds_cab());b0=B;cab=ir=0;run(NAM,400);check("the DSP knows no cab plays",!ds_cab());d=snr(rf_new(f,n,0,1),1,b0-300,200);sprintf(t,"cab NONE: %.1f dB",d);check(t,d>70);
 cab=1;run(NAM,400);check("the DSP knows a cab plays again",ds_cab());d=snr(rf_new(f,n,0,0),1,B-800,200);sprintf(t,"back to the built-in one: %.1f dB",d);check(t,d>70);
 cab=1;run(NAM,50);b0=B;run(NONE,100);check("no block: link stays in step",ds_stat(7)&&!ds_stat(2));cab=1;ir=1;run(NONE,20);check("cab change without any block completes",ct_stage()==0);
 model=0;run(NAM,400);model=1;run(NONE,200);check("a capture change without any block (the tuner is open) completes",ct_stage()==0&&!ds_stat(2));
 b0=B;ir=0;run(NAM,800);d=snr(rf_new(f,n,0,0),1,b0,300);sprintf(t,"and plays afterwards: %.1f dB",d);check(t,d>70);b0=B;ir=1;run(NONE,100);
 run(IR,300);d=snr(rf_new(0,0,ct_taps(),0),0,b0+120,150);sprintf(t,"IR block, 44.1 kHz file: %.1f dB",d);check(t,d>70);
 {const float *w=ct_taps();float s=0,m=0;for(int i=0;i<512;++i){s+=w[i];m+=w[i]*i;}sprintf(t,"its tap 40 lands at %.2f (43.54), gain %.4f (1)",m/s,s);check(t,fabsf(m/s-43.54f)<.05f&&fabsf(s-1.0f)<.002f);}
 ir=0;run(IR,200);check("IR cab change completes, sound on",ct_stage()==0&&ds_stat(8));
 b0=B;run(NAM,60);{int quiet=power(b0+8,b0+60)==0;check("NAM back after IR: silent until its history is clean",quiet);}run(NAM,500);d=snr(rf_new(f,n,0,0),1,b0,200);sprintf(t,"and then right: %.1f dB",d);check(t,d>70);
 /* an IR block right after the NAM: one trip for both, and either one off at any time without a gap */
 {unsigned q,b;ct_ir_block(1,1);ir=2;run(PAIR,700);d=snr(rf_new(f,n,stored,0),1,B-690,200);sprintf(t,"NAM, then an IR block: %.1f dB",d);check(t,d>70);check("the NAM has no cab of its own then",!ds_cab());
  b0=B;run(PAIR_DRY,400);d=snr(rf_new(0,0,stored,0),0,b0-10,200);sprintf(t,"NAM off: the input through the cabinet, %.1f dB",d);check(t,d>70);
  run(PAIR,300);d=snr(rf_new(f,n,stored,0),1,b0-300,100);sprintf(t,"NAM on again: %.1f dB",d);check(t,d>70);
  ct_ir_block(1,0);run(PAIR,300);d=snr(rf_new(f,n,0,1),1,b0-300,100);sprintf(t,"IR block off: the NAM alone, %.1f dB",d);check(t,d>70);
  ct_ir_block(1,1);run(PAIR,300);d=snr(rf_new(f,n,stored,0),1,b0-300,100);sprintf(t,"IR block on again: %.1f dB",d);check(t,d>70);
  for(q=0,b=b0;b<B;++b){q+=power(b,b+1)==0;}check("no silent block at any of these switches",!q);
  /* the same without a capture */
  model=0;run(PAIR,300);b0=B;d=snr(rf_new(0,0,stored,0),0,B-200,100);sprintf(t,"no capture, then an IR block: the guitar through the cabinet, %.1f dB",d);check(t,d>70);
  run(PAIR_DRY,200);d=snr(rf_new(0,0,stored,0),0,b0-10,100);sprintf(t,"NAM off as well: %.1f dB",d);check(t,d>70);
  run(PAIR,100);ct_ir_block(1,0);run(PAIR,200);d=snr(rf_new(0,0,0,1),0,B-150,100);sprintf(t,"IR block off: the guitar alone, %.1f dB",d);check(t,d>70);
  for(q=0,b=b0;b<B;++b){q+=power(b,b+1)==0;}check("no silent block at any of these switches either",!q);model=1;
  ct_ir_block(0,0);ir=0;run(NAM,700);d=snr(rf_new(f,n,0,0),1,B-690,100);sprintf(t,"a NAM with its own cab after that: %.1f dB",d);check(t,d>70);}
 checkmedia=0;for(int k=0;k<40;++k){run(NAM,9);step(NAM,1);}run(NAM,20);{int fin=1;for(unsigned b=0;b<B;++b)for(int i=0;i<64;++i)if(!isfinite(out[b][i])||fabsf(out[b][i])>1.0f)fin=0;check("lost frames: no resync, output finite and below 1",fin&&!ds_stat(2));}
 b0=B;run(NAM,500);d=snr(rf_new(f,n,0,0),1,b0-0,200);sprintf(t,"after the losses: %.1f dB",d);check(t,d>70);
 for(int k=0;k<60;++k)step(NAM,1);run(NAM,300);check("a long break recovers",ds_stat(8));
 {int lb=0;for(lag=0;lag<33;lag+=(lag<5?1:7)){run(NAM,10);if(!ds_stat(8)){printf("lag %u\n",lag);lb=1;}}check("every offset of the reply",!lb);}
 /* the DSP's transfer never ends: it pauses, sets its side up again and the sound comes back */
 lag=8;run(NAM,20);{unsigned r=ds_stat(2);ds_busy(1);for(int k=0;k<60 && ds_stat(2)==r;++k)step(NAM,1);ds_busy(0);check("a stuck transfer is ended by one resync",ds_stat(2)==r+1);run(NAM,300);check("and the sound returns",ds_stat(8)&&ds_stat(2)==r+1);}
 /* the controller's watch: nothing while frames come; on a quiet wire first its own side, then an acknowledged pause */
 ct_watch();for(int k=0;k<50;++k){run(NAM,1);ct_poll(1);}check("no re-arm while frames come",!ct_watched(0)&&!ct_watched(1));
 ct_poll(21);check("20 ms of silence: its own side only",ct_watched(0)==1&&ct_watched(1)==0);
 ct_poll(21);check("still silent: pause, re-arm, resume",ct_watched(0)==2&&ct_watched(1)==2&&ds_control(0)==0);
 run(NAM,300);check("in step after both",ds_stat(8)&&ds_stat(7));
 ct_watch();ct_fail(1,0);ct_poll(42);check("an unanswered pause re-arms nothing",ct_watched(0)==1&&ct_watched(1)==1);
 ct_watch();ct_fail(0,1);ct_poll(21);check("a latched transfer error is cleared in place",!ct_watched(0)&&!ct_watched(1)&&!ct_watched(2));
 run(NAM,300);
 {unsigned r=ds_stat(2);int once=ds_control(2)==2&&ds_control(2)==2&&!ds_begin();ds_end();once&=ds_control(3)==0&&ds_control(3)==0;check("pause and resume, each twice, count once",once&&ds_stat(2)==r+1);run(NAM,300);check("and the sound returns",ds_stat(8)!=0);}
 ds_loader();check("a resume never undoes the loader's stop",ds_control(2)==1&&ds_control(3)==1&&!ds_begin());
 printf("frames good %u, bad %u, resyncs %u\n%s\n",ds_stat(0),ds_stat(1),ds_stat(2),bad?"FAILED":"PASSED");return bad;}
