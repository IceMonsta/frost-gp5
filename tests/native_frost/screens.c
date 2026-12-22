/* The controller's screens and the DSP's admission in one program, driven by knob, press and footswitch. */
#include <stdio.h>
#include <string.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#define FROST_FACTORY_PRESETS 1
#include "host.c"
FrostFcmRx frost_fcm_rx;
static unsigned bad;static const char *dir;static unsigned shot;
static void check(const char *w,int ok){printf("%-62s %s\n",w,ok?"ok":"FAIL");bad|=!ok;}
static void settle(void){unsigned i,k=0;for(i=0;i<600 && k<4;++i){ge_pump(1);(void)ge_paint();k=ge_ready()?k+1:0;}if(k<4){printf("not idle\n");bad=1;}}
static void snap(const char *name){char p[400];(void)ge_paint();snprintf(p,sizeof p,"%s/%02u-%s.ppm",dir,shot++,name);FILE *f=fopen(p,"wb");fprintf(f,"P6 160 80 255\n");
 for(unsigned i=0;i<12800;++i){unsigned v=pixels[i];uint8_t c[3]={(uint8_t)((v>>11)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(c,1,3,f);}fclose(f);if(bad_blit){printf("drew outside the screen at %s\n",name);bad=1;}}
static void back(void){for(int i=0;i<6 && ge_view()!=0;++i)ge_foot();}
static void slot(unsigned s){back();for(int i=0;i<24 && ge_selected()!=s;++i)ge_turn(1);check("block selectable",ge_selected()==s);}
/* what a press on the picker's row for this effect does */
static void put(unsigned s,unsigned type){slot(s);settle();ge_press();settle();ge_press();settle();   /* block menu -> picker */
 for(unsigned c=0;c<FROST_CATEGORIES;++c)for(unsigned i=0;i<picker_count(c);++i)if(picker_type(c,i)==type){pick_category=c;pick_model=i;view=TYPE_MODEL;++generation;}
 (void)ge_paint();ge_press();settle();}
int main(int c,char **v){(void)c;FILE *h=fopen(v[1],"rb");ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);dir=v[3];
 static uint8_t before[sizeof host_files];ge_init();host_load_budget=211000u;memcpy(before,host_files,sizeof before);host_flash_ops=0;
 settle();settle();check("starts with the NAM alone",ge_type(0)==FROST_FCM && ge_type(1)==FROST_EMPTY);check("the NAM is on at power-up, on the DSP too",editor.desired_enabled[0]&&editor.enabled[0]&&frost_chain.slots[0].wet_target==1.0f);snap("start");
 slot(0);ge_press();settle();snap("nam-block");
 check("NAM rows: MODEL, CAB, GAIN, LEVEL",editor.types[0]==FROST_FCM&&row_kind(frost_control_find(FROST_FCM),0,0)==ROW_PARAM&&row_kind(frost_control_find(FROST_FCM),1,0)==ROW_CAB&&row_kind(frost_control_find(FROST_FCM),2,0)==ROW_PARAM&&row_kind(frost_control_find(FROST_FCM),3,0)==ROW_PARAM);
 ge_turn(1);snap("nam-model");ge_press();settle();check("model list opens",view==NAM_LIST&&list_total()==32);snap("nam-models");ge_turn(1);snap("nam-models-1");ge_press();settle();
 check("model 1 chosen",nam_model_wanted==1 && ge_value(0,0)==1);snap("nam-model-1");
 ge_turn(1);snap("nam-cab");ge_press();settle();check("cab list opens",view==IR_LIST&&list_total()==23);snap("nam-cabs");ge_turn(1);ge_press();settle();check("cab file 1 chosen",ir_cabs[0]==2);
 ge_turn(1);snap("nam-gain");ge_turn(1);snap("nam-level");
 {static const unsigned char set[]={FROST_GATE,FROST_AUTOWAH,FROST_DYNACOMP,FROST_TS,FROST_EQ,FROST_CHORUS,FROST_DELAY,FROST_RV6,FROST_REVERB,FROST_IR};unsigned i;
  for(i=0;i<sizeof set;++i){char t[80];put(1,set[i]);if(set[i]==FROST_IR){check("a second cab block is refused with a reason",ge_type(1)!=FROST_IR&&popup_kind==4);snap("only-one");settle();now+=5000;settle();}
   else if(set[i]==FROST_REVERB){check("MONO REVERB next to the NAM: refused as over the limit",ge_type(1)!=FROST_REVERB&&popup_kind==2);settle();now+=5000;settle();}
   else {snprintf(t,sizeof t,"%s can be added next to the NAM",frost_control_find(set[i])->name);check(t,ge_type(1)==set[i]);}}}
 {unsigned n=0,i;for(i=0;i<FROST_CATEGORIES;++i)n+=picker_count(i);sprintf((char[80]){0},"%u",n);slot(1);ge_press();settle();ge_press();settle();view=TYPE_CATEGORY;pick_category=0;snap("categories");
  int empty=0;for(i=0;i<30;++i){ge_turn(i&1?1:3);if(pick_category<FROST_CATEGORIES&&!picker_count(pick_category))empty=1;if(ge_paint())empty=1;}for(i=0;i<20;++i){ge_turn(-1);if(pick_category<FROST_CATEGORIES&&!picker_count(pick_category))empty=1;}check("empty categories are skipped both ways",!empty);}
 put(1,FROST_GATE);put(2,FROST_DYNACOMP);put(3,FROST_EQ);put(4,FROST_CHORUS);check("NAM, gate, compressor, EQ and chorus fit together",ge_type(4)==FROST_CHORUS);back();settle();snap("chain");
 {unsigned i,n=0,t[FROST_SLOT_COUNT];for(i=0;i<FROST_SLOT_COUNT;++i)n+=ge_type(i)!=FROST_EMPTY,t[i]=ge_type(i);printf("   chain NAM GATE COMP EQ CHORUS: %u blocks, estimate %u of 211000\n",n,frost_load_estimate(t)*100u);}
 put(5,FROST_TS);check("a drive on top is refused with a reason",ge_type(5)!=FROST_TS&&popup_kind==2);{unsigned i,t[FROST_SLOT_COUNT];for(i=0;i<FROST_SLOT_COUNT;++i)t[i]=ge_type(i);printf("   with DRIVE: types %u %u, estimate %u, popup %u\n",t[5],t[6],frost_load_estimate(t)*100u,popup_kind);snap("limit");}
 {unsigned i,r=1;for(i=0;i<FROST_EFFECTS;++i){unsigned t[FROST_SLOT_COUNT],k,ok=0,fits;for(k=0;k<FROST_SLOT_COUNT;++k)t[k]=FROST_EMPTY;t[0]=i;fits=frost_load_fits(t);for(k=0;k<sizeof frost_picker_types;++k)ok|=frost_picker_types[k]==i;if((fits!=0)!=(ok!=0)){printf("   type %u fits %u, in picker %u\n",i,fits,ok);r=0;}}check("the DSP takes exactly the effects in the picker",r);}
 {unsigned k,ty[FROST_SLOT_COUNT],o[FROST_SLOT_COUNT],r1,r2;static FrostChain ch;frost_chain_init(&ch);ch.started=1;for(k=0;k<FROST_SLOT_COUNT;++k){ty[k]=FROST_EMPTY;o[k]=k;}ty[0]=FROST_FCM;r1=(unsigned)frost_chain_request_route_large(&ch,ty,o,FROST_SLOT_COUNT);frost_chain_init(&ch);ch.started=1;ty[1]=FROST_FCM;r2=(unsigned)frost_chain_request_route_large(&ch,ty,o,FROST_SLOT_COUNT);ty[1]=FROST_IR;r2|=(unsigned)frost_chain_request_route_large(&ch,ty,o,FROST_SLOT_COUNT);check("the DSP takes one NAM, refuses NAM+NAM and NAM+IR",r1&&!r2);}
 /* every control of every offered effect, by knob, at both ends, down to the DSP */
 {unsigned i,k,q,n=0,wrong=0;for(k=1;k<FROST_SLOT_COUNT;++k)if(ge_type(k)!=FROST_EMPTY)put(k,FROST_EMPTY);
  for(i=0;i<sizeof frost_picker_types;++i){unsigned ty=frost_picker_types[i],s=ty==FROST_FCM?0u:1u;const FrostControlEffect *e;if(ty==FROST_EMPTY)continue;now+=5000;settle();
   if(ty==FROST_IR||ty==FROST_REVERB){put(0,FROST_EMPTY);s=1;}put(s,ty);e=frost_control_find(ty);if(ge_type(s)!=ty){printf("   %s not placed\n",e->name);wrong=1;continue;}
   for(q=0;q<e->count;++q){int end;for(end=0;end<2;++end){int j;float want;const FrostEffect *d=frost_effect_find(ty);
     if(ty==FROST_FCM&&!q){++n;continue;}   /* MODEL: the list, checked above */
     view=PARAMETERS;for(j=0;j<30;++j){unsigned pk=99;if(row_kind(e,(unsigned)j,&pk)==ROW_PARAM&&pk==q)break;}parameter=(unsigned)j;param_head=0;view=VALUE;++generation;settle();
     for(j=0;j<40;++j)ge_turn(end?200:-200);settle();want=end?d->parameters[q].maximum:d->parameters[q].minimum;(void)want;
     {int v=ge_value(s,q),lim=end?e->p[q].maximum:e->p[q].minimum;float a=frost_chain.slots[s].target[q];++n;
      if(ty==FROST_RV6&&q==3&&end){if(v==3||popup_kind!=2)wrong=1;now+=5000;settle();continue;}   /* the heaviest MODE next to the NAM: over the limit, says so */
      if(v!=lim||ge_type(s)!=ty||!(a>=d->parameters[q].minimum-1e-3f&&a<=d->parameters[q].maximum+1e-3f)){printf("   %s %s: %d, limit %d, DSP %.3f, popup %u, view %u row %u\n",e->name,e->p[q].name,v,lim,a,popup_kind,view,parameter);wrong=1;now+=5000;settle();}
      if(end&&!(ty==FROST_REVERB&&q==1)&&frost_chain.slots[s].target[q]==0.0f&&lim!=0&&d->parameters[q].maximum!=0.0f){printf("   %s %s stays 0\n",e->name,e->p[q].name);wrong=1;}}
     }}if(ty==FROST_IR)put(1,FROST_EMPTY);}
  printf("   %u control ends turned\n",n);check("every control reaches the DSP at both ends",!wrong&&n>40);back();}
 {unsigned r=fw_flash_save(0);settle();const char *m=editor_message();printf("   save: started %u, error %u, message %s\n",r,capture_client.error,m?m:"-");check("saving says it is off",m&&!strcmp(m,"SAVING IS OFF"));snap("save");}now+=5000;settle();back();
 globals.brightness=50;check("a setting counts as kept",globals_save(now)==1);settle();for(int i=0;i<40;++i){now+=1000;settle();}
 check("presets are not listed",!store_preset(0)&&preset_step(255,1)==255);
 check("nothing written to the flash",host_flash_ops==0&&!memcmp(before,host_files,sizeof before));
 printf("%s\n",bad?"FAILED":"PASSED");return bad;}
