/* Every MIDI command of docs/MIDI Command.md on the native NAM build: controller, link commands and DSP in one program. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#include "host.c"
#include "flash_pieces.h"
static unsigned bad;
static void check(const char *w,int ok){printf("%-74s %s\n",w,ok?"ok":"FAIL");bad|=!ok;}
static void run(unsigned n){while(n--){ge_pump(1);(void)ge_paint();}}
static void settle(void){unsigned i,k=0;for(i=0;i<3000 && k<4;++i){run(1);k=ge_ready() && !save_running() && !store_job.step?k+1:0;}if(k<4){printf("not idle\n");bad=1;}}
static void restart(void)
{static uint8_t keep[sizeof host_files];if(fp_left)fp_end(1);memcpy(keep,host_files,sizeof keep);fp_dead=fp_cut=fp_pieces=0;ge_init();host_load_budget=211000u;
 memcpy(host_files,keep,sizeof keep);++files_epoch;fw_init();fw_dsp_ready();boot_nam_on=0;settle();settle();}
static void type(unsigned s,unsigned t){if(ge_type(s)!=t && !ge_type_change(s,t)){printf("type %u refused\n",t);bad=1;}settle();if(ge_actual_type(s)!=t){printf("type %u not on the DSP\n",t);bad=1;}}
static unsigned mask(void){unsigned i,m=0;for(i=0;i<9;++i)m|=ge_actual_enabled(i)<<i;return m;}
static void save(unsigned n,const char *name){unsigned i;for(i=0;i<16 && name[i];++i)store_save_label[i]=name[i];store_save_label[i]=0;if(!fw_flash_save(n)){printf("save refused\n");bad=1;}settle();}
static void cc(unsigned n,unsigned v){ge_midi(11,0xb0,n,v);}
static void pc(unsigned n){ge_midi(12,0xc0,n,0);}
static void sw(unsigned n,unsigned v){ge_midi(11,0xbf,n,v);}
static void define(const uint8_t *d){unsigned i;for(i=0;i<12;++i)sw(16+i,d[i]);}
static int near(float a,float b){return fabsf(a-b)<=1e-4f*(1.0f+fabsf(b));}
/* what the DSP holds is what the screen shows */
static int on_dsp(unsigned s,unsigned p){unsigned t=ge_type(s);return near(ge_actual_value(s,p),frost_control_to_dsp(t,p,ge_value(s,p)));}
static int expected(const Parameter *p,unsigned v,int expression)
{double x=!expression && p->minimum>=0 && p->maximum<=127?v:p->minimum+floor(((double)(p->maximum-p->minimum)*v+63)/127);
 if(x<p->minimum)x=p->minimum;if(x>p->maximum)x=p->maximum;if(x<p->maximum && p->step>1)x=p->minimum+floor((x-p->minimum+p->step/2)/p->step)*p->step;return (int)(x>p->maximum?p->maximum:x);}
int main(int c,char **v)
{
 static const uint8_t full[9]={FROST_GATE,FROST_AUTOWAH,FROST_DYNACOMP,FROST_TS,FROST_NAM,FROST_EQ,FROST_CHORUS,FROST_DELAY,FROST_RV6};
 unsigned i,k;FILE *h=fopen(v[1],"rb");(void)c;ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);
 ge_init();host_load_budget=211000u;settle();settle();
 for(i=0;i<9;++i)type(i,FROST_EMPTY);
 {   /* every control of every effect, by its own CC and by the expression pedal */
  unsigned wrong=0,n=0,q;
  for(i=0;i<sizeof frost_picker_types;++i){unsigned t=frost_picker_types[i];const FrostControlEffect *e;static const uint8_t at[]={0,1,40,64,100,127};
   if(t==FROST_EMPTY)continue;type(0,FROST_EMPTY);type(0,t);e=frost_control_find(t);
   for(q=0;q<e->count;++q)for(k=0;k<sizeof at;++k){unsigned x;for(x=0;x<2;++x){int w=expected(&e->p[q],at[k],x);
     if(x){cc(102,0);cc(103,q);cc(101,at[k]<64?127:0);cc(101,at[k]);}else cc(10+q,at[k]);
     settle();++n;if(ge_value(0,q)!=w || !on_dsp(0,q)){printf("   %s %s, MIDI %u%s: %d, should be %d, DSP %g\n",e->name,e->p[q].name,at[k],x?" by pedal":"",ge_value(0,q),w,ge_actual_value(0,q));wrong=1;}}}}
  printf("   %u messages\n",n);check("every control of every effect takes its MIDI value, down to the DSP",!wrong && n>2000);
 }
 restart();for(i=0;i<9;++i)type(i,FROST_EMPTY);for(i=0;i<9;++i)type(i,full[i]);for(i=0;i<9;++i){ge_enable(i,1);settle();}
 {   /* nine blocks with the NAM among them */
  unsigned ok=1,m;
  for(i=0;i<9;++i){cc(1+i,0);settle();ok&=mask()==(0x1ffu&~(1u<<i));cc(1+i,127);settle();ok&=mask()==0x1ffu;}check("CC 1-9 switch each of nine blocks, the NAM too",ok);
  cc(3,63);settle();ok=mask()==0x1fbu;cc(3,64);settle();check("63 is off, 64 is on",ok && mask()==0x1ffu);
  for(m=0,ok=1;m<64;++m){cc(106,m);cc(107,m&7);settle();ok&=mask()==(m|(m&7)<<6);}check("CC 106 and 107: every scene",ok);
  cc(106,64);cc(107,8);settle();check("values above the scenes change nothing",mask()==(63|7<<6));
  {static const uint8_t turned[9]={4,0,1,2,3,5,6,7,8};(void)ge_web_order(turned,9);settle();ok=ge_order(0)==4;cc(1,0);settle();ok&=mask()==(0x1ffu&~16u);cc(1,127);cc(11,127);settle();
   check("after a move the CC follows the place in the chain",ok && mask()==0x1ffu && ge_value(4,1)==frost_control_find(FROST_NAM)->p[1].maximum);
   {static const uint8_t back[9]={0,1,2,3,4,5,6,7,8};(void)ge_web_order(back,9);settle();}}
  for(i=0;i<128;++i){cc(72,i);if(!(i&15))run(1);}settle();check("a fast knob ends on its last value",ge_value(6,2)==100 && on_dsp(6,2));
 }
 {   /* the NAM's captures */
  cc(50,1);settle();check("NAM MODEL by MIDI: capture 1 is asked for",ge_value(4,0)==1 && nam_model_wanted==1);
  for(i=0;i<128;++i)cc(50,i);settle();check("a sweep over the captures ends on one there can be",ge_value(4,0)==frost_control_find(FROST_NAM)->p[0].maximum && nam_model_wanted==FROST_CAPTURE_SLOTS);
  cc(50,0);settle();check("and back to none",nam_model_wanted==0);
  cc(51,64);settle();check("NAM GAIN: the middle is close to 0 dB",abs(ge_value(4,1))<=1 && on_dsp(4,1));
 }
 {   /* overall volume, bypass, tuner */
  unsigned was=mask(),ok;
  cc(100,0);ok=ge_midi_volume()==0;cc(100,127);check("CC 100: volume from silence to full",ok && ge_midi_volume()==127);
  cc(0,127);settle();ok=(ge_dsp_global_flags()&2)!=0;cc(0,0);settle();check("CC 0: the whole chain off and on, no block changed",ok && !(ge_dsp_global_flags()&2) && mask()==was);
  cc(105,127);run(60);ok=ge_view()==TUNER && ge_tuner(3)==1;cc(3,0);cc(105,0);settle();check("CC 105: the tuner opens and closes",ok && ge_view()!=TUNER && !ge_tuner(3));cc(3,127);settle();
  {static const uint8_t q[][4]={{11,0xb1,3,0},{27,0xb0,3,0},{12,0xb0,3,0},{11,0xb0,3,255},{9,0x90,3,100},{14,0xe0,3,0},{12,0xc1,0,0}};unsigned was=mask(),p=ge_current_preset();
   for(i=0;i<sizeof q/4;++i)ge_midi(q[i][0],q[i][1],q[i][2],q[i][3]);cc(112,127);for(i=114;i<128;++i)cc(i,127);settle();check("other channels, notes, damaged and unassigned messages do nothing",mask()==was && ge_current_preset()==p);}
 }
 {   /* the expression pedal */
  unsigned ok;restart();for(i=0;i<9;++i)type(i,FROST_EMPTY);type(0,FROST_WAH);type(1,FROST_NAM);type(2,FROST_DELAY);ge_enable(1,1);settle();ge_enable(0,0);settle();
  cc(101,64);settle();ok=near(ge_input_volume(),(64/127.0f)*(64/127.0f));cc(101,0);settle();ok&=ge_input_volume()==0;cc(101,127);settle();check("CC 101 is the input volume",ok && ge_input_volume()==1.0f);
  cc(101,50);settle();ok=ge_expression()==51;ge_enable(0,1);settle();check("a WAH that is on takes the pedal, the volume returns to full",ok && ge_input_volume()==1.0f);
  for(i=0;i<128;++i){cc(101,i);if(!(i&3))run(1);}settle();check("a fast sweep ends at the toe",ge_expression()==128);
  cc(101,90);settle();k=ge_expression();cc(101,91);settle();cc(101,90);settle();check("a pedal flickering between two values rests",k==91 && ge_expression()==91);
  ge_enable(0,0);settle();check("WAH off: the volume follows the foot again",near(ge_input_volume(),(90/127.0f)*(90/127.0f)));
  cc(102,2);cc(103,2);cc(101,127);settle();check("CC 102/103: the pedal turns the chosen control, full volume",ge_value(2,2)==100 && on_dsp(2,2) && ge_input_volume()==1.0f);
 }
 {   /* tempo */
  const FrostControlEffect *d=frost_control_find(FROST_DELAY);int most=d->p[0].maximum,ok=1;type(3,FROST_CHORUS);
  for(i=250;i<=1000;i+=50){int x=(int)i;cc(104,127);cc(104,0);ge_advance(i);cc(104,127);settle();while(x>most)x/=2;if(abs(ge_value(2,0)-x)>1 || !on_dsp(2,0)){printf("   beat %u: %d\n",i,ge_value(2,0));ok=0;}now+=3000;}
  check("CC 104: the delay follows taps from 250 to 1000 ms",ok);check("and so does a chorus rate",ge_value(3,0)==100 && on_dsp(3,0));
  cc(108,127);for(k=0;k<3;++k)for(i=0;i<24;++i){ge_advance(17);ge_midi(15,0xf8,0,0);}settle();check("CC 108: MIDI clock sets the delay",abs(ge_value(2,0)-408)<=2 && ge_midi_tempo()==408);
  cc(110,2);settle();check("CC 110: an eighth",abs(ge_value(2,0)-204)<=1);cc(110,1);settle();check("and a dotted eighth",abs(ge_value(2,0)-306)<=1);cc(110,0);
  ge_midi(15,0xfc,0,0);for(i=0;i<60;++i){ge_advance(10);ge_midi(15,0xf8,0,0);}settle();check("clock after STOP is ignored",ge_midi_tempo()==408);
  cc(108,0);cc(109,127);cc(111,127);ok=ge_tap_tempo_on() && ge_tap_target_on();cc(109,0);cc(111,0);check("CC 109 and 111: the footswitch's tap settings",ok && !ge_tap_tempo_on() && !ge_tap_target_on());
 }
 restart();
 {   /* stored presets */
  unsigned ops,one,ok;
  for(i=0;i<9;++i)type(i,FROST_EMPTY);type(0,FROST_NAM);ge_enable(0,1);settle();editor_queue_parameter(&editor,0,0,1);settle();save(20,"ONE");
  for(i=0;i<9;++i)type(i,full[i]);for(i=0;i<9;++i){ge_enable(i,1);settle();}cc(50,0);settle();save(24,"TWO");type(8,FROST_EMPTY);save(29,"THREE");
  pc(20);settle();check("PC 20: one block, with its capture",ge_current_preset()==20 && ge_type(0)==FROST_NAM && ge_type(1)==FROST_EMPTY && nam_model_wanted==1);
  pc(24);settle();check("PC 24: nine blocks, the other capture",ge_current_preset()==24 && ge_type(8)==FROST_RV6 && mask()==0x1ffu && nam_model_wanted==0);
  pc(101);settle();ok=ge_current_preset()==25 && ge_type(0)==FROST_EMPTY;pc(100);settle();ok&=ge_current_preset()==24 && ge_type(0)!=FROST_EMPTY;pc(59);settle();ok&=ge_current_preset()==24;(void)midi_go(59);settle();pc(101);settle();ok&=ge_current_preset()==0;pc(100);settle();check("PC 100 and 101 step through every place and around",ok && ge_current_preset()==59);pc(29);settle();
  now+=100;cc(113,1);cc(113,1);settle();ok=ge_current_preset()==30;now+=100;cc(113,127);settle();check("CC 113 steps once per click, both ways",ok && ge_current_preset()==29);
  pc(5);pc(77);settle();check("an empty place changes nothing",ge_current_preset()==29);
  run(150);settle();ops=host_flash_ops;for(i=0;i<30;++i){pc(i&1?20:24);run(i%4);}pc(20);settle();one=ge_current_preset()==20 && ge_type(1)==FROST_EMPTY;check("thirty changes in a row end on the last one",one && !ge_faults());
  check("and wrote nothing to the flash on the way",host_flash_ops==ops);
  cc(108,127);for(i=0;i<50;++i){ge_advance(15);ge_midi(15,0xf8,0,0);}pc(24);settle();run(10);settle();check("a loaded preset takes the clock's tempo",abs(ge_value(7,0)-360)<=2 && on_dsp(7,0));cc(108,0);
  cc(105,127);run(30);pc(20);run(40);check("a preset asked for while tuning loads at once, its capture too",ge_current_preset()==20 && ge_actual_type(0)==FROST_NAM && ge_actual_type(1)==FROST_EMPTY && nam_model_wanted==1);
  check("  the tuner stays open",ge_view()==TUNER && ge_tuner(3)==1);
  pc(24);pc(20);pc(24);run(60);check("  the last of several counts",ge_current_preset()==24 && mask()==0x1ffu && ge_tuner(3)==1);
  cc(105,0);settle();check("  and it is the chain once the tuner closes",ge_view()!=TUNER && !ge_tuner(3) && ge_current_preset()==24 && ge_actual_type(8)==FROST_RV6 && !ge_faults());
  for(k=0,ok=1;k<2;++k)for(i=0;i<60;++i){unsigned to=i&1?24:20;cc(105,127);run(i%6);pc(to);run(i%10);if(k)ge_foot();else cc(105,0);settle();run(5);settle();
   ok&=ge_current_preset()==to && ge_actual_type(1)==(to==20?FROST_EMPTY:FROST_AUTOWAH) && !ge_tuner(3) && ge_view()!=TUNER;}
  check("the tuner closes at any moment of a load, by MIDI and by foot",ok && !ge_faults());
  {unsigned list=globals.list_mode;globals.list_mode=LIST_SETLIST;view=SETLIST_HOME;cc(105,127);run(30);pc(20);run(40);ok=ge_view()==TUNER && ge_current_preset()==20;cc(105,0);run(5);check("from the song card the tuner closes to the chain",ok && ge_view()==CHAIN && ge_current_preset()==20);globals.list_mode=list;settle();}
  /* during a save */
  pc(24);settle();run(150);settle();fp_slow=40;if(!fw_flash_save(25))bad=1;for(i=0;i<300 && !(store_job.step && !capture_client.state && ge_editable());++i)run(1);
  check("a save is running",store_job.step!=0);cc(4,0);cc(72,33);cc(101,20);run(8);check("switches, knobs and the pedal work during it",store_job.step && mask()==0x1f7u && ge_value(6,2)==33 && on_dsp(6,2) && ge_input_volume()<.1f);
  pc(20);fp_slow=1;settle();run(10);settle();check("a preset asked for during it loads",ge_current_preset()==20);
  pc(25);settle();check("the saved one is the sound before those messages",ge_current_preset()==25 && mask()==0x1ffu && ge_value(6,2)!=33);cc(101,127);settle();
 }
 {   /* footswitch gestures of a controller, channel 16 */
  static const uint8_t block[12]={3,4,0,0,2,20,0,0,3,105,0,0},ctl[12]={5},two[12]={4,72,90,10};unsigned ok;pc(24);settle();
  define(block);sw(28,0);ge_advance(80);sw(29,0);settle();run(25);settle();ok=mask()==0x1f7u;define(block);sw(28,0);ge_advance(80);sw(29,0);run(25);settle();check("press: the drive goes off and on",ok && mask()==0x1ffu);
  define(block);sw(28,0);ge_advance(2100);run(60);ok=ge_view()==TUNER;sw(29,0);cc(105,0);settle();check("hold: the tuner",ok && mask()==0x1ffu);
  define(block);sw(28,0);ge_advance(60);sw(29,0);ge_advance(150);sw(28,0);ge_advance(60);sw(29,0);settle();run(25);settle();check("double press: a preset",ge_current_preset()==20);
  pc(24);settle();ge_set_ctl_mask(0x0eu);define(ctl);sw(28,1);sw(29,1);settle();check("the preset's CTL group",mask()==0x1f1u);sw(28,1);sw(29,1);settle();
  define(two);sw(28,2);sw(29,2);settle();ok=ge_value(6,2)==90;sw(28,2);sw(29,2);settle();check("two values in turn",ok && ge_value(6,2)==10 && mask()==0x1ffu);
  define(block);sw(31,0);sw(30,0);sw(33,0);sw(38,0);ge_advance(30);define(ctl);sw(38,1);run(10);settle();check("two footswitches together do neither of their own",mask()==0x1ffu);sw(29,0);sw(29,1);settle();
  /* pressed in the middle of a preset change */
  pc(20);run(2);define(block);sw(28,3);sw(29,3);pc(24);settle();run(30);settle();check("a press during a change is not lost",ge_current_preset()==24 && mask()==0x1f7u);
 }
 {   /* a flood: a bad cable, or a controller gone wild */
  unsigned s=7;for(i=0;i<60000;++i){s=s*1103515245u+12345u;unsigned a=s>>16&127,b=s>>8&127;if(a==105 || a==100)continue;ge_midi((s&3)?11:s&4?12:15,(s&3)?0xb0:s&4?0xc0:0xf8,a,b);if(!(i&31))run(1);}
  cc(108,0);cc(0,0);cc(101,127);cc(105,0);settle();pc(24);settle();run(150);settle();check("60,000 random messages: no fault, a preset still loads",!ge_faults() && ge_current_preset()==24 && ge_type(4)==FROST_NAM && mask()==0x1ffu);
  check("the four presets are as they were",store_preset(20) && store_preset(24) && store_preset(25) && store_preset(29));
 }
 check("no fault",!ge_faults());printf("%s\n",bad?"FAILED":"PASSED");return bad;
}
