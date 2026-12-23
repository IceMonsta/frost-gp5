/* Tuner and footswitch of the native NAM build, at 48 kHz: the pitch, the way in and out, and every footswitch mode. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#include "host.c"
#include "flash_pieces.h"
static unsigned bad;static const char *dir;
static void check(const char *w,int ok){printf("%-74s %s\n",w,ok?"ok":"FAIL");bad|=!ok;}
static void run(unsigned n){while(n--){ge_pump(1);(void)ge_paint();}}
static void settle(void){unsigned i,k=0;for(i=0;i<3000 && k<4;++i){run(1);k=ge_ready() && !save_running() && !store_job.step?k+1:0;}if(k<4){printf("not idle\n");bad=1;}}
static void snap(const char *name){char p[400];(void)ge_paint();snprintf(p,sizeof p,"%s/f-%s.ppm",dir,name);FILE *f=fopen(p,"wb");fprintf(f,"P6 160 80 255\n");
 for(unsigned i=0;i<12800;++i){unsigned v=pixels[i];uint8_t c[3]={(uint8_t)((v>>11)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(c,1,3,f);}fclose(f);if(bad_blit){printf("drew outside the screen\n");bad=1;}}
static void restart(void)
{static uint8_t keep[sizeof host_files];if(fp_left)fp_end(1);memcpy(keep,host_files,sizeof keep);fp_dead=fp_cut=fp_pieces=0;ge_init();host_load_budget=211000u;
 memcpy(host_files,keep,sizeof keep);++files_epoch;fw_init();fw_dsp_ready();boot_nam_on=0;settle();settle();}
static void type(unsigned s,unsigned t){if(!ge_type_change(s,t)){printf("type %u refused\n",t);bad=1;}settle();}
static unsigned mask(void){unsigned i,m=0;for(i=0;i<9;++i)m|=ge_actual_enabled(i)<<i;return m;}
static void save(unsigned n,const char *name){unsigned i;for(i=0;i<16 && name[i];++i)store_save_label[i]=name[i];store_save_label[i]=0;if(!fw_flash_save(n)){printf("save refused\n");bad=1;}settle();}
/* a decaying note with eight harmonics at 48 kHz through the tuner; cents off at worst, 999 without steady readings */
static float note(double f,double cents)
{
 static uint32_t mem[(FROST_TUNER_BYTES+3)/4];static FrostTuner t;double hz=f*pow(2,cents/1200),worst=0;unsigned i,j,k,seq=0,got=0,all=0;
 memset(&t,0,sizeof t);if(!frost_tuner_start(&t,mem,sizeof mem))return 999;
 for(k=0;k<1200;++k){float b[64];for(j=0;j<64;++j){double s=(k*64+j)/48000.0,y=0;for(i=1;i<=8;++i)y+=sin(2*M_PI*hz*i*s+i)/i*exp(-s*(.5+.3*i));b[j]=(float)(.2*y);}
  frost_tuner_block(&t,b,64);if(t.seq!=seq){seq=t.seq;if(k>250){++all;if(t.freq>0 && t.clarity>=.5f){double e=1200*log2(t.freq/hz);if(fabs(e)>fabs(worst))worst=e;++got;}}}}
 return got==all && all>8?(float)worst:999;
}
int main(int c,char **v)
{
 unsigned i;FILE *h=fopen(v[1],"rb");(void)c;ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);dir=v[3];
 {static const struct{const char *n;double f;}s[]={{"A0 (bass, drop A)",27.5},{"B0",30.868},{"E1",41.203},{"E2",82.407},{"A2",110},{"D3",146.832},{"G3",195.998},{"B3",246.942},{"E4",329.628},{"E5",659.255}};
  static const double off[]={-40,-3,0,7,30};char t[90];unsigned j;
  for(i=0;i<10;++i){float w=0;for(j=0;j<5;++j){float e=note(s[i].f,off[j]);if(fabsf(e)>fabsf(w))w=e;}snprintf(t,sizeof t,"%s, five tunings: at most %.1f cents off",s[i].n,w);check(t,fabsf(w)<1.5f);}}
 ge_init();host_load_budget=211000u;settle();settle();
 type(1,FROST_GATE);type(2,FROST_DELAY);type(3,FROST_TS);ge_enable(1,1);settle();ge_enable(2,1);settle();ge_select(0);
 {   /* the tuner, in and out */
  unsigned was=mask();float hz=48000.0f/256.0f;double want=12*log2(hz/440)+69;
  ge_foot_hold();check("a long press opens the tuner",ge_view()==TUNER);run(60);check("the DSP tunes and is silent",ge_tuner(3)==1 && ge_tuner(6)==1 && ge_muted());
  check("no block was switched by the long press",mask()==was);run(100);
  check("it reads the test tone: 187.5 Hz",ge_tuner(0)==1 && abs(ge_tuner(5)-18750)<20 && ge_tuner(1)==(int)lround(want) && abs(ge_tuner(2)-(int)(10000*(want-lround(want))))<100);snap("tuner");
  ge_press();ge_turn(-5);check("the reference pitch can be turned after a press",ge_tuner(4)==435);
  ge_foot();check("a tap closes it",ge_view()==CHAIN);run(30);settle();check("the chain is back as it was",ge_tuner(3)==0 && ge_tuner(6)==0 && mask()==was && ge_type(0)==FROST_NAM && ge_actual_type(2)==FROST_DELAY);
  {uint8_t q[16]={0x4b,0x7f,16,0,1,0,0,0,0x51,0x51,0,0,1};unsigned used;(void)ge_wire(FROST_TUNER_COMMAND,q,16);ge_audio(200);used=ge_ring_words();q[8]=0x52;q[12]=2;(void)ge_wire(FROST_TUNER_COMMAND,q,16);
   check("nothing of the tuner is left in the delay memory",used>1000 && !ge_ring_words());run(10);settle();}
  for(i=0;i<8;++i){ge_foot_hold();run(i);ge_foot();run(i);}settle();run(20);check("in and out quickly, eight times",ge_view()==CHAIN && !ge_tuner(6) && mask()==was && !ge_faults());
  restart();check("the reference pitch is kept without power",ge_tuner(4)==435);
 }
 type(1,FROST_GATE);type(2,FROST_DELAY);type(3,FROST_TS);ge_enable(0,1);settle();ge_enable(1,1);settle();
 {   /* one block, as chosen */
  unsigned was;ge_select(2);was=mask();ge_foot_edge(1,50);run(5);check("SELECTED: nothing happens while the switch is down",mask()==was);
  ge_foot_edge(0,40);settle();check("SELECTED: the release switches only the chosen block",mask()==(was^4u));ge_foot();settle();check("SELECTED: and back",mask()==was);
  ge_foot_edge(1,50);ge_foot_edge(0,8);ge_foot_edge(1,4);ge_foot_edge(0,4);run(10);settle();check("a bouncing contact counts once",mask()==(was^4u));ge_foot();settle();
  ge_select(0);ge_foot();settle();check("the NAM can be switched off with it",!(mask()&1u));ge_foot();settle();check("and on",mask()&1u);
 }
 {   /* a group */
  unsigned was=mask();globals.footswitch_ctl=FOOT_CTL;ge_set_ctl_mask(0x0eu);ge_select(0);ge_foot();settle();check("CTL: one tap switches the group, not the chosen block",mask()==(was^0x0eu));
  ge_foot();settle();check("CTL: and back",mask()==was);globals.footswitch_ctl=0;
 }
 {   /* tap tempo */
  unsigned ms;int v;globals.tap_tempo=1;ge_select(2);
  for(ms=300;ms<=1000;ms+=100){int most=frost_control_find(FROST_DELAY)->p[0].maximum,k;char t[90];for(i=0;i<5;++i){ge_foot_edge(1,ms-40);ge_foot_edge(0,40);(void)ge_paint();ge_tick();}
   now+=3000;run(20);settle();v=ge_value(2,0);for(k=1;(int)ms/k>most;k*=2){}snprintf(t,sizeof t,"TAP: a beat of %u ms gives %d ms (longest %d), on the beat",ms,v,most);check(t,abs(v-(int)ms/k)<=2);}
  {unsigned was=mask();ge_foot_hold();settle();check("TAP: a hold switches the block instead",mask()==(was^4u));ge_foot_hold();settle();}globals.tap_tempo=0;
 }
 {   /* presets from the footswitch */
  check("three presets are stored",(save(20,"ONE"),ge_enable(3,1),settle(),save(21,"TWO"),ge_enable(1,0),settle(),save(29,"THREE"),1) && store_preset(20) && store_preset(21) && store_preset(29));
  check("it plays the last saved one",ge_current_preset()==29);
  (void)midi_load(20);settle();check("ONE is loaded",ge_current_preset()==20 && !(mask()&8u));
  globals.footswitch_ctl=FOOT_AB;ge_foot();settle();check("A/B: a tap goes to the preset before",ge_current_preset()==29 && (mask()&8u));
  ge_foot();settle();check("A/B: the next tap comes back",ge_current_preset()==20 && !(mask()&8u));globals.footswitch_ctl=0;
  globals.foot_hold=1;ge_foot_hold();settle();check("HOLD BACK: to the place before, an empty one: an empty chain",ge_current_preset()==19 && ge_view()==CHAIN && ge_type(0)==FROST_EMPTY && ge_type(3)==FROST_EMPTY);
  (void)midi_load(21);settle();ge_foot_hold();settle();check("HOLD BACK: and to a stored one",ge_current_preset()==20 && ge_type(3)!=FROST_EMPTY);globals.foot_hold=0;
  globals.home=HOME_PRESET;view=PRESET_HOME;++generation;run(4);ge_foot();settle();check("PRESET screen: a tap goes to the next preset",ge_current_preset()==21);
  ge_foot();ge_foot();ge_foot();settle();check("PRESET screen: three quick taps, three places on",ge_current_preset()==24);
  {char n[17];current_name(n);check("  its card says EMPTY",!strcmp(n,"EMPTY") && ge_type(3)==FROST_EMPTY);type(0,FROST_TS);changed=1;current_name(n);check("  and UNSAVED with a sound to save",!strcmp(n,"UNSAVED"));}
  check("  a save goes there",fw_flash_save(24));settle();check("  under its automatic name",store_preset(24) && ge_current_preset()==24);
  {   /* every picture from a stored place onto empty ones and back: never UNSAVED or the edited star on the way */
   unsigned k,j,unsaved=0,star=0;char n[17];(void)midi_load(20);settle();
   for(j=0;j<4;++j){if(j<3)ge_foot();else (void)fw_flash_load(20);
    for(k=0;k<60;++k){ge_pump(1);current_name(n);unsaved+=!strcmp(n,"UNSAVED");star+=sound_edited()!=0;(void)ge_paint();}settle();}
   check("PRESET screen: no UNSAVED while a place loads",!unsaved);check("  and no edited star",!star);
  }
  (void)midi_load(20);settle();ge_foot();ge_foot();settle();check("PRESET screen: an empty place after a stored one",ge_current_preset()==22);
  {unsigned k;for(k=0;k<20;++k){now+=3000;settle();}}check("  is not the preset the pedal starts with",globals.last_preset!=22 && store_preset(globals.last_preset));
  globals.footswitch_ctl=FOOT_AB;globals.home=HOME_CHAIN;view=CHAIN;ge_foot();settle();check("A/B: from an empty place back to the last sound",ge_current_preset()==20);globals.footswitch_ctl=0;
  (void)midi_go(59);settle();globals.home=HOME_PRESET;view=PRESET_HOME;ge_foot();settle();check("PRESET screen: from 60 round to 01",ge_current_preset()==0);(void)midi_load(20);settle();
  globals.home=HOME_CHAIN;view=CHAIN;++generation;
 }
 {   /* while a preset is being written */
  unsigned was;ge_select(2);fp_slow=40;if(!fw_flash_save(22))bad=1;for(i=0;i<300 && !(store_job.step && !capture_client.state && ge_editable());++i)run(1);was=mask();
  check("a save is running",store_job.step!=0);ge_foot();run(8);check("the footswitch works during a save",store_job.step && mask()==(was^4u));
  ge_foot_hold();run(20);check("so does the tuner",store_job.step && ge_tuner(6)==1);ge_foot();run(10);check("and the way out",!ge_tuner(6));fp_slow=1;settle();
  {uint32_t r=store_preset(22);check("the preset is the sound before those presses",r && ((FROST_FILE_AT(r)[32+44*2+1]&1u)!=0)==((was&4u)!=0));}
 }
 check("no fault",!ge_faults());printf("%s\n",bad?"FAILED":"PASSED");return bad;
}
