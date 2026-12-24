/* The controller's screens and the DSP's admission in one program, driven by knob, press and footswitch. */
#include <stdio.h>
#include <string.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#include "host.c"
#include "flash_pieces.h"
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
/* CAB 42 as the website stores it: the last record of the file ir-13 */
static void put_last_cab(void){const unsigned bytes=3u*FROST_IR_RECORD_BYTES;uint8_t *h=host_files+20*4096u,*r=h+64+2u*FROST_IR_RECORD_BYTES;union{float f;uint32_t u;}s={1.0f/32768.0f};
 memset(h,0,64+bytes);strcpy((char *)r,"LAST CAB");frost_wire_put32(r+16,s.u);r[20+41]=64;frost_wire_put32(r+1044,store_crc_ram(r,1044));
 frost_wire_put32(h,FROST_FILE_MAGIC);frost_wire_put32(h+4,1);frost_wire_put32(h+8,FROST_IR_FIRM);frost_wire_put32(h+12,bytes);frost_wire_put32(h+16,store_crc_ram(h+64,bytes));h[20]=1;strcpy((char *)h+24,"ir-13");frost_wire_put32(h+56,store_crc_ram(h,56));++files_epoch;}
int main(int c,char **v){(void)c;FILE *h=fopen(v[1],"rb");ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);dir=v[3];
 static uint8_t before[sizeof host_files];ge_init();host_load_budget=211000u;put_last_cab();memcpy(before,host_files,sizeof before);host_flash_ops=0;
 settle();settle();check("starts with a NAM and an IR block",ge_type(0)==FROST_NAM && ge_type(1)==FROST_IR && ge_type(2)==FROST_EMPTY);check("both are on at power-up, on the DSP too",editor.desired_enabled[0]&&editor.enabled[0]&&frost_chain.slots[0].wet_target==1.0f&&editor.enabled[1]&&frost_chain.slots[1].wet_target==1.0f);snap("start");
 slot(0);ge_press();settle();snap("nam-block");
 {const FrostControlEffect *e=frost_control_find(FROST_NAM);unsigned r,p,seen=0,cabs=0;
  for(r=0;r<row_total(e);++r){p=99;if(row_kind(e,r,&p)==ROW_PARAM)seen|=1u<<p;cabs+=row_kind(e,r,&p)==ROW_CAB;}check("the NAM has MODEL, GAIN, LEVEL and the tone, no cab",!ir_cabs[0]&&seen==0x3fu&&!cabs&&row_total(e)==11u);}
 ge_turn(1);snap("nam-model");ge_press();settle();check("model list opens",view==NAM_LIST&&list_total()==57);{char n[24];check("  its first row is no capture",pick_row(0,0,n)==1&&!strcmp(n,"00 NONE"));}snap("nam-models");ge_turn(1);snap("nam-models-1");ge_press();settle();
 check("model 1 chosen",nam_model_wanted==1 && ge_value(0,0)==1);snap("nam-model-1");
 ge_turn(1);snap("nam-gain");ge_turn(1);snap("nam-level");ge_turn(1);snap("nam-bass");
 slot(1);ge_press();settle();ge_turn(1);snap("ir-block");ge_press();settle();check("cab list opens: built in, 42 IR files",view==IR_LIST&&list_total()==44);snap("ir-cabs");
 ge_turn(41);ge_press();settle();check("an empty one is refused",!ir_cabs[1]&&view==IR_LIST);ge_turn(1);snap("ir-cabs-42");ge_press();settle();check("the last one chosen",ir_cabs[1]==42&&view==PARAMETERS);snap("ir-cab-42");
 /* a NAM that still has a cab of its own (a full old preset) */
 slot(1);put(1,FROST_EMPTY);slot(0);ge_press();settle();ir_cabs[0]=1;++generation;
 {const FrostControlEffect *e=frost_control_find(FROST_NAM);unsigned char was=ir_cabs[0];unsigned r,p,seen=0;
  for(r=0;r<row_total(e);++r){p=99;if(row_kind(e,r,&p)==ROW_PARAM)seen|=1u<<p;}check("with a cab every knob has its row",seen==0x1ffu);
  ir_cabs[0]=0;seen=0;for(r=0;r<row_total(e);++r){p=99;if(row_kind(e,r,&p)==ROW_PARAM)seen|=1u<<p;}check("without a cab its three knobs are gone",seen==0x3fu&&row_total(e)==11u);snap("nam-nocab");ir_cabs[0]=was;}
  check("a new IR block takes the NAM's own cab over",ir_cabs[0]==1);put(1,FROST_IR);check("  as the same built-in cab",ge_type(1)==FROST_IR&&!ir_cabs[1]&&!ir_cabs[0]);
 put(2,FROST_IR);check("a second IR block is refused with a reason",ge_type(2)!=FROST_IR&&popup_kind==4);snap("only-one");now+=5000;settle();put(2,FROST_NAM);check("  a second NAM too",ge_type(2)!=FROST_NAM&&popup_kind==4);now+=5000;settle();
 {uint8_t o[9]={0,2,1,3,4,5,6,7,8};put(2,FROST_TS);ge_web_order(o,9);settle();check("an effect cannot go between NAM and IR",ge_order(0)==0&&ge_order(1)==1&&ge_order(2)==2);
  {static const uint8_t m[9]={1,2,0,3,4,5,6,7,8};ge_web_order(m,9);settle();check("the IR block follows the NAM",ge_order(0)==2&&ge_order(1)==0&&ge_order(2)==1);}
  ge_web_order((const uint8_t[9]){0,1,2,3,4,5,6,7,8},9);settle();put(2,FROST_EMPTY);}
 {static const unsigned char set[]={FROST_GATE,FROST_AUTOWAH,FROST_DYNACOMP,FROST_TS,FROST_EQ,FROST_CHORUS,FROST_DELAY,FROST_RV6,FROST_REVERB};unsigned i;
  for(i=0;i<sizeof set;++i){char t[80];put(1,set[i]);{snprintf(t,sizeof t,"%s can be added next to the NAM",frost_control_find(set[i])->name);check(t,ge_type(1)==set[i]);check("  and starts on",editor.desired_enabled[1]&&editor.enabled[1]);}}
  (void)editor_queue_enable(&editor,1,0);settle();put(1,FROST_REVERB);check("the same effect picked again stays off",ge_type(1)==FROST_REVERB&&!editor.enabled[1]);}
 {unsigned n=0,i;for(i=0;i<FROST_CATEGORIES;++i)n+=picker_count(i);sprintf((char[80]){0},"%u",n);slot(1);ge_press();settle();ge_press();settle();view=TYPE_CATEGORY;pick_category=0;snap("categories");
  int empty=0;for(i=0;i<30;++i){ge_turn(i&1?1:3);if(pick_category<FROST_CATEGORIES&&!picker_count(pick_category))empty=1;if(ge_paint())empty=1;}for(i=0;i<20;++i){ge_turn(-1);if(pick_category<FROST_CATEGORIES&&!picker_count(pick_category))empty=1;}check("empty categories are skipped both ways",!empty);}
 put(1,FROST_GATE);put(2,FROST_AUTOWAH);put(3,FROST_DYNACOMP);put(4,FROST_TS);put(5,FROST_EQ);put(6,FROST_CHORUS);put(7,FROST_DELAY);
 put(8,FROST_REVERB);check("the heavier reverb as the ninth block is refused with a reason",ge_type(8)!=FROST_REVERB&&popup_kind==2);snap("limit");now+=5000;settle();
 put(8,FROST_RV6);check("NAM and eight effects fit together",ge_type(7)==FROST_DELAY&&ge_type(8)==FROST_RV6);
 /* the estimate counts the link in both blocks, so that heaviest chain is 600 cycles over with an IR in GATE's place */
 put(1,FROST_IR);check("an IR in GATE's place there is refused with a reason",ge_type(1)!=FROST_IR&&popup_kind==2);now+=5000;settle();
 put(2,FROST_GATE);put(1,FROST_IR);check("NAM, IR and seven effects fit together",ge_type(1)==FROST_IR&&ge_type(2)==FROST_GATE&&ge_type(8)==FROST_RV6);snap("chain-ir");
 put(1,FROST_GATE);put(2,FROST_AUTOWAH);back();settle();snap("chain");
 {unsigned i,n=0,t[FROST_SLOT_COUNT];for(i=0;i<FROST_SLOT_COUNT;++i)n+=ge_type(i)!=FROST_EMPTY,t[i]=ge_type(i);printf("   chain NAM GATE ENVWAH COMP DRIVE EQ CHORUS DELAY REVERB: %u blocks, estimate %u of 211000\n",n,frost_load_estimate(t));}
 {unsigned i,r=1;for(i=0;i<FROST_EFFECTS;++i){unsigned t[FROST_SLOT_COUNT],k,ok=0,fits;for(k=0;k<FROST_SLOT_COUNT;++k)t[k]=FROST_EMPTY;t[0]=i;fits=frost_load_fits(t);for(k=0;k<sizeof frost_picker_types;++k)ok|=frost_picker_types[k]==i;if(i==FROST_BOOST||i==FROST_LOWPASS)continue;   /* old presets' types: loaded as GAIN and HLPF */
  if((fits!=0)!=(ok!=0)){printf("   type %u fits %u, in picker %u\n",i,fits,ok);r=0;}}check("the DSP takes exactly the effects in the picker",r);}
 {unsigned k,ty[FROST_SLOT_COUNT],o[FROST_SLOT_COUNT],r1,r2;static FrostChain ch;frost_chain_init(&ch);ch.started=1;for(k=0;k<FROST_SLOT_COUNT;++k){ty[k]=FROST_EMPTY;o[k]=k;}ty[0]=FROST_NAM;r1=(unsigned)frost_chain_request_route_large(&ch,ty,o,FROST_SLOT_COUNT);frost_chain_init(&ch);ch.started=1;ty[1]=FROST_NAM;r2=(unsigned)frost_chain_request_route_large(&ch,ty,o,FROST_SLOT_COUNT);ty[1]=ty[2]=FROST_IR;r2|=(unsigned)frost_chain_request_route_large(&ch,ty,o,FROST_SLOT_COUNT);ty[2]=FROST_EMPTY;r1&=(unsigned)frost_chain_request_route_large(&ch,ty,o,FROST_SLOT_COUNT);check("the DSP takes a NAM and an IR, refuses two of either",r1&&!r2);}
 /* every control of every offered effect, by knob, at both ends, down to the DSP */
 {unsigned i,k,q,n=0,wrong=0;for(k=1;k<FROST_SLOT_COUNT;++k)if(ge_type(k)!=FROST_EMPTY)put(k,FROST_EMPTY);
  for(i=0;i<sizeof frost_picker_types;++i){unsigned ty=frost_picker_types[i],s=ty==FROST_NAM?0u:1u;const FrostControlEffect *e;if(ty==FROST_EMPTY)continue;now+=5000;settle();
   if(ty==FROST_REVERB){put(0,FROST_EMPTY);s=1;}put(s,ty);e=frost_control_find(ty);if(ge_type(s)!=ty){printf("   %s not placed\n",e->name);wrong=1;continue;}
   if(ty==FROST_NAM){ir_cabs[0]=1;++generation;}   /* a full old preset's NAM: its cab's three knobs too */
   for(q=0;q<e->count;++q){int end;for(end=0;end<2;++end){int j;float want;const FrostEffect *d=frost_effect_find(ty);
     if(ty==FROST_NAM&&!q){++n;continue;}   /* MODEL: the list, checked above */
     view=PARAMETERS;for(j=0;j<30;++j){unsigned pk=99;if(row_kind(e,(unsigned)j,&pk)==ROW_PARAM&&pk==q)break;}parameter=(unsigned)j;param_head=0;view=VALUE;++generation;settle();
     for(j=0;j<40;++j)ge_turn(end?200:-200);settle();want=end?d->parameters[q].maximum:d->parameters[q].minimum;(void)want;
     {int v=ge_value(s,q),lim=end?e->p[q].maximum:e->p[q].minimum;float a=frost_chain.slots[s].target[q];++n;
      if(v!=lim||ge_type(s)!=ty||!(a>=d->parameters[q].minimum-1e-3f&&a<=d->parameters[q].maximum+1e-3f)){printf("   %s %s: %d, limit %d, DSP %.3f, popup %u, view %u row %u\n",e->name,e->p[q].name,v,lim,a,popup_kind,view,parameter);wrong=1;now+=5000;settle();}
      if(end&&!(ty==FROST_REVERB&&q==1)&&frost_chain.slots[s].target[q]==0.0f&&lim!=0&&d->parameters[q].maximum!=0.0f){printf("   %s %s stays 0\n",e->name,e->p[q].name);wrong=1;}}
     }}if(ty==FROST_IR)put(1,FROST_EMPTY);}
  printf("   %u control ends turned\n",n);check("every control reaches the DSP at both ends",!wrong&&n>40);back();}
 check("no preset is listed yet",!store_preset(0)&&preset_step(255,1)==255);
 check("playing and editing write nothing to the flash",host_flash_ops==0&&!memcmp(before,host_files,sizeof before));
 printf("%s\n",bad?"FAILED":"PASSED");return bad;}
