/* Presets and settings of the native NAM build: saving, loading, regular Frost's presets, and power cuts at every piece of a write. */
#include <stdio.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#include "host.c"
#include "flash_pieces.h"
static unsigned bad;static const char *dir;
static void check(const char *w,int ok){printf("%-74s %s\n",w,ok?"ok":"FAIL");bad|=!ok;}
static void run(unsigned n){while(n--){ge_pump(1);(void)ge_paint();}}
static void settle(void){unsigned i,k=0;for(i=0;i<3000 && k<4;++i){run(1);k=ge_ready() && !save_running() && !store_job.step?k+1:0;}if(k<4){printf("not idle\n");bad=1;}}
static void snap(const char *name){char p[400];(void)ge_paint();snprintf(p,sizeof p,"%s/s-%s.ppm",dir,name);FILE *f=fopen(p,"wb");fprintf(f,"P6 160 80 255\n");
 for(unsigned i=0;i<12800;++i){unsigned v=pixels[i];uint8_t c[3]={(uint8_t)((v>>11)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(c,1,3,f);}fclose(f);if(bad_blit){printf("drew outside the screen at %s\n",name);bad=1;}}
/* power off and on: only the flash stays */
static void restart(void)
{static uint8_t keep[sizeof host_files];if(fp_left)fp_end(1);memcpy(keep,host_files,sizeof keep);fp_dead=fp_cut=fp_pieces=0;ge_init();host_load_budget=211000u;
 memcpy(host_files,keep,sizeof keep);++files_epoch;fw_init();fw_dsp_ready();boot_nam_on=0;}
static void type(unsigned s,unsigned t){if(!ge_type_change(s,t)){printf("type %u refused\n",t);bad=1;}settle();}
static void value(unsigned s,unsigned p,int v){if(!editor_queue_parameter(&editor,s,p,v)){printf("value refused\n");bad=1;}settle();}
static void floats(uint8_t *s,unsigned type,unsigned on,unsigned n,const float *v)
{unsigned i;s[0]=(uint8_t)type;s[1]=(uint8_t)on;s[3]=(uint8_t)n;for(i=0;i<n;++i){union{float f;uint32_t u;} b;b.f=v[i];frost_wire_put32(s+4+4*i,b.u);}}
/* a record as regular Frost writes it */
static void old_record(uint8_t *r,const char *name)
{unsigned i;memset(r,0,FROST_PST_BYTES);r[0]=0x46;r[1]=0x50;r[2]=3;r[3]=9;strncpy((char *)r+4,name,16);for(i=0;i<9;++i){r[21+i]=(uint8_t)(8-i);r[32+44*i]=FROST_EMPTY;}
 r[428]=r[429]=r[430]=r[431]=255;r[30]=3;}
static float raw_float(unsigned s,unsigned p){union{float f;uint32_t u;} b;b.u=ge_raw(s,p);return b.f;}
static void seal(uint8_t *r){frost_wire_put32(r+432,store_crc_ram(r,432));}
static void old_file(const char *name,unsigned sector,uint32_t firm,unsigned bytes)   /* store_buf as a file of regular Frost */
{uint8_t *h=host_files+sector*4096u;memset(h,0xff,4096);memset(h,0,60);frost_wire_put32(h,FROST_FILE_MAGIC);frost_wire_put32(h+4,sector+1);frost_wire_put32(h+8,firm);frost_wire_put32(h+12,bytes);
 frost_wire_put32(h+16,store_crc_ram(store_buf,bytes));h[20]=1;strcpy((char *)h+24,name);frost_wire_put32(h+56,store_crc_ram(h,56));memcpy(h+64,store_buf,bytes);++files_epoch;}
static void old_group(void)
{static const float fcm[]={7,80,60},ts[]={0.6f,0.4f,0.7f};unsigned i;uint8_t *r;memset(store_buf,0,sizeof store_buf);
 for(i=0;i<8;++i){char n[8];snprintf(n,8,"OLD %u",i);r=store_buf+436*i;old_record(r,n);
  floats(r+32,FROST_TS,1,3,ts);floats(r+32+44,i==1?FROST_DELUXE:FROST_NAM,1,3,fcm);floats(r+32+88,FROST_IR,1,0,0);floats(r+32+132,i==2?FROST_SHIMMER:FROST_EMPTY,1,0,0);seal(r);}
 old_file("psx-0",0,FROST_PST_FIRM,9*436);}
static uint32_t record(unsigned i){uint32_t r=store_preset(i);return r?files_word(r+432):0;}
static int same_order(void){unsigned i;for(i=0;i<9;++i)if(ge_order(i)!=8-i)return 0;return 1;}
int main(int c,char **v)
{
 static uint8_t image[sizeof host_files],before[sizeof host_files];unsigned i,k;FILE *h=fopen(v[1],"rb");
 ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);dir=v[3];
 ge_init();host_load_budget=211000u;settle();settle();
 /* a save with everything a NAM preset has */
 check("starts with NAM and IR, nothing stored",ge_type(0)==FROST_NAM && ge_type(1)==FROST_IR && !store_preset(3) && !fp_pieces);
 value(0,0,1);value(0,1,33);value(0,2,77);ir_cabs[1]=42;value(1,1,90);run(4);type(4,FROST_DELAY);value(4,0,300);ge_enable(4,1);settle();
 {static const uint8_t turned[9]={4,0,1,2,3,5,6,7,8};(void)ge_web_order(turned,9);settle();}
 ctl_mask=1u<<4;{unsigned a[3]={ge_raw(0,1),ge_raw(0,2),ge_raw(4,0)};
 {   /* a save reads the sound twice in small pieces: never a checksum of it all at once, which costs the DSP a block */
  static FrostCaptureClient cc;static FrostEditor ed;uint8_t q[64],r[48];unsigned n,all=0,reads=0,redo=0,m;
  for(m=0;m<3;++m){memcpy(&ed,&editor,sizeof ed);capture_client_init(&cc);check("the read starts",capture_client_start_compact(&cc,&ed,59));
   for(n=0;n<200 && cc.state!=CAPTURE_REFRESH && reads<400;++n){
    if(!capture_client_next(&cc,&ed,q,now+n*200u))continue;
    if(frost_wire_get32(q+12)!=FROST_PRESET_READ_COMPACT)++all;++reads;
    if(cc.state==CAPTURE_VERIFY && frost_wire_get32(q+20)==25 && !(m==2)){if(m==1 && cc.retries<1u){frost_preset_read_command(&slot_protocol,&frost_chain,q,24,r);r[28]^=1;(void)capture_client_reply(&cc,&ed,r,48,now);redo+=cc.retries==1u;continue;}
     if(m==0)break;}
    frost_preset_read_command(&slot_protocol,&frost_chain,q,24,r);
    if(m==2)r[28]^=(uint8_t)(cc.state==CAPTURE_VERIFY);
    if(cc.state==CAPTURE_VERIFY && cc.next+5u>=cc.total && m==1)break;      /* it would be stored now */
    (void)capture_client_reply(&cc,&ed,r,48,now+n*200u);}
   if(m==1)check("a word that differs between the reads starts over",redo==1 && cc.state==CAPTURE_VERIFY && cc.retries==1u);
   if(m==2)check("a sound that never reads the same twice is not saved",cc.error && cc.reason==CAPTURE_REASON_CHECKSUM);}
  check("no request reads more than five words",!all && reads>80);}
 fp_slow=20;for(k=0;k<17;++k)store_save_label[k]="MY NAM"[k<6?k:6];check("a save starts",fw_flash_save(3));check("a second one has to wait",!fw_flash_save(4));
 for(i=0;i<400 && save_writing==255u;++i)run(1);for(i=0;i<20 && !ge_editable();++i)run(1);check("it runs in the background",save_writing==3 && store_job.step && ge_editable());check("the screen says so",!strcmp(editor_message(),"SAVING / WAIT"));snap("saving");
 check("the preset being written does not load yet",!fw_flash_load(3));{uint8_t q[6]={0x7e,7,0,0xf0,0x15,0},r[8]={0x7e,7,1};check("the computer has to wait too",fw_files_host(q,6,r,8)==3 && !r[2]);}
 value(0,1,10);settle();fp_slow=1;check("saved",store_preset(3) && FROST_FILE_AT(store_preset(3))[2]==4 && !capture_client.error && current_preset==3);
 {char n[17];store_preset_name(3,n);check("with its name",!strcmp(n,"MY NAM"));}
 for(i=0;i<20;++i)run(20);check("and the boot preset too",globals_record() && FROST_FILE_AT(globals_record())[10]==3);
 {unsigned was=fp_pieces;globals_save(now);for(i=0;i<20;++i)run(10);check("unchanged settings are not written again",fp_pieces==was);}
 type(4,FROST_EMPTY);type(0,FROST_EMPTY);type(1,FROST_CHORUS);check("another chain",ge_type(0)==FROST_EMPTY);
 for(k=0;k<2;++k){
  if(k)restart();else check("loads",fw_flash_load(3));
  for(i=0;i<60;++i)run(1);settle();
  printf(" %s\n",k?"after a restart":"in the same session");
  check("  chain and order",ge_type(0)==FROST_NAM && ge_type(4)==FROST_DELAY && ge_type(1)==FROST_IR && ge_order(0)==4 && ge_actual_order(0)==4 && ge_order(1)==0);
  check("  capture, cab and knobs",ge_value(0,0)==1 && nam_model_wanted==1 && !ir_cabs[0] && ir_cabs[1]==42 && ge_value(1,1)==90 && ge_raw(0,1)==a[0] && ge_raw(0,2)==a[1] && ge_raw(4,0)==a[2]);
  check("  both blocks on, on the DSP too",ge_enabled(0) && ge_enabled(4) && ge_actual_enabled(0) && ge_actual_enabled(4));
  check("  CTL group, preset number, no notice",ctl_mask==1u<<4 && current_preset==3 && popup_kind!=5);
 }}
 /* a NAM alone and an IR block alone */
 type(1,FROST_EMPTY);run(4);fw_flash_save(5);settle();type(0,FROST_EMPTY);type(2,FROST_IR);ir_cabs[2]=9;run(4);fw_flash_save(6);settle();
 check("a NAM alone comes back",fw_flash_load(5) && (settle(),ge_type(0)==FROST_NAM && ge_type(1)==FROST_EMPTY && ge_type(2)==FROST_EMPTY && ir_cabs[0]==0));check("an IR block and its file come back",fw_flash_load(6) && (settle(),ge_type(2)==FROST_IR && ir_cabs[2]==9));
 /* a load the DSP refuses keeps what plays, its cab included */
 fw_flash_load(3);settle();host_load_budget=1000u;fw_flash_load(6);settle();host_load_budget=211000u;check("a refused load keeps the cab",ge_type(0)==FROST_NAM && ir_cabs[1]==42 && current_preset==3 && preset_client.error);now+=5000;settle();fw_flash_load(6);settle();
 /* regular Frost's presets */
 ge_init();host_load_budget=211000u;old_group();memset(store_buf,0,64);store_buf[0]=0x46;store_buf[1]=0x47;store_buf[2]=1;store_buf[5]=100;store_buf[8]=70;store_buf[10]=2;store_buf[13]=2;store_buf[28]=2;frost_wire_put32(store_buf+60,store_crc_ram(store_buf,60));old_file("glb-0",1,FROST_GLB_FIRM,64);
 restart();memcpy(before,host_files,sizeof before);for(i=0;i<60;++i)run(1);settle();for(i=0;i<20;++i)run(20);
 check("starting up writes nothing",!memcmp(before,host_files,sizeof before));
 check("starts with NAM and IR, not with an old preset",ge_type(0)==FROST_NAM && ge_type(1)==FROST_IR && current_preset!=2);check("its settings are read",globals.brightness==70);
 /* one without an FCM plays as it did: the pedal comes back to it */
 {static uint8_t keep[sizeof host_files];memcpy(keep,host_files,sizeof keep);globals.last_preset=1;globals_save(now);for(i=0;i<20;++i)run(10);memcpy(before,host_files,sizeof before);
  restart();for(i=0;i<60;++i)run(1);settle();for(i=0;i<20;++i)run(20);
  check("starts with an old preset without an FCM",current_preset==1 && ge_type(1)==FROST_DELUXE && ge_enabled(1) && ge_actual_enabled(1) && ge_type(2)==FROST_IR && ge_enabled(2) && FROST_FILE_AT(store_preset(1))[2]==3);
  check("  and writes nothing",!memcmp(before,host_files,sizeof before));
  memcpy(host_files,keep,sizeof keep);++files_epoch;restart();memcpy(before,host_files,sizeof before);for(i=0;i<60;++i)run(1);settle();check("  the one with an FCM is still left alone",ge_type(0)==FROST_NAM && ge_type(1)==FROST_IR && current_preset!=2);}
 check("all eight old presets are listed",store_preset(0) && store_preset(7) && !store_preset(8) && preset_step(255,1)==0);
 check("an old preset loads",fw_flash_load(0));settle();
 check("  its FCM is a NAM: off, no capture, no cab",ge_type(1)==FROST_NAM && !ge_enabled(1) && !ge_actual_enabled(1) && ge_value(1,0)==0 && ir_cabs[1]==0);
 check("  its drive, cabinet and CTL group stay, the IR now after the NAM",ge_type(0)==FROST_TS && ge_enabled(0) && ge_type(2)==FROST_IR && ge_enabled(2) && ge_order(5)==3 && ge_order(6)==1 && ge_order(7)==2 && ge_order(8)==0 && ctl_mask==3);
 
 check("  a notice says what to do",popup_kind==5 && old_was_fcm && !old_left_out);snap("old-nam");now+=9000;settle();
 check("one with an amp model loads whole",fw_flash_load(1));settle();check("  and needs no notice",ge_type(1)==FROST_DELUXE && ge_enabled(1) && ge_type(2)==FROST_IR && ge_enabled(2) && popup_kind!=5 && !old_left_out && !old_was_fcm);now+=9000;settle();
 fw_flash_load(2);settle();check("  SHIMMER stays beside an old FCM",ge_type(3)==FROST_SHIMMER && ge_type(1)==FROST_NAM && popup_kind==5 && !old_left_out && old_was_fcm);now+=9000;settle();
 settle();check("loading old presets changes no stored preset",!memcmp(before,host_files,4096));
 {uint32_t r[8];for(i=0;i<8;++i)r[i]=record(i);fw_flash_save(4);settle();for(k=i=0;i<8;++i)k+=record(i)==r[i];check("a save replaces its own place only",k==7 && record(4)!=r[4] && FROST_FILE_AT(store_preset(4))[2]==4 && FROST_FILE_AT(store_preset(0))[2]==3);
  check("rename",store_rename_preset(0,"NEW NAME",now));settle();{char n[17];store_preset_name(0,n);check("  keeps an old record old",!strcmp(n,"NEW NAME") && FROST_FILE_AT(store_preset(0))[2]==3);}}
 for(i=0;i<20;++i)run(20);globals.brightness=40;globals_save(now);for(i=0;i<20;++i)run(10);
 {uint32_t d=globals_record();check("settings are kept, regular Frost's own values untouched",FROST_FILE_AT(d)[8]==40 && FROST_FILE_AT(d)[13]==2 && FROST_FILE_AT(d)[28]==2);}
 restart();settle();check("  and read at the next start",globals.brightness==40);
 /* an older storage is not touched */
 memcpy(image,host_files,sizeof image);memset(store_buf,0,sizeof store_buf);old_file("psn-0",20,FROST_PST_FIRM,11*364);fw_flash_save(4);settle();check("no save next to presets regular Frost still has to convert",capture_client.error==1 && !strcmp(editor_message(),"SAVE FAILED"));
 memcpy(host_files,image,sizeof image);++files_epoch;capture_client.error=0;
 /* the computer's writes */
 {uint8_t q[6]={0x7e,7,0,0,0x17,0},r[8]={0x7e,7,1};fw_files_host(q,6,r,8);check("Valeton's presets are refused",!r[2]);q[4]=0x13;q[3]=0xe0;fw_files_host(q,6,r,8);check("the flash below its files is refused",!r[2]);}
 /* a write that does not read back */
 {uint32_t r=record(4);unsigned p=0;fw_flash_save(4);for(i=0;i<400 && !(store_job.step==STORE_DATA && store_job.at>=2000);++i)run(1);store_buf[100]^=0x55;p=store_job.step;settle();
  check("a damaged write fails and keeps the old preset",p==STORE_DATA && capture_client.error==1 && record(4)==r);capture_client.error=0;fw_flash_save(4);settle();check("  and the next save works",!capture_client.error && record(4));}
 /* power cuts at every piece */
 {static uint32_t was[60];static uint32_t w[FROST_PRESET_COMPACT_WORDS];uint8_t rec[436];uint32_t next;unsigned total,cut,old=0,fresh=0,wrong=0,stuck=0,b0;
  for(i=0;i<436;++i)rec[i]=FROST_FILE_AT(store_preset(4))[i];store_record_to_words(rec,w);w[FROST_PW_PARAMS+1]^=0x100;
  /* two older copies of the group too, as an earlier cut leaves them */
  {uint32_t d=files_find(FROST_PST_FIRM,"psx-0")-0x13f000u;memcpy(host_files+25*4096,host_files+d,4096);frost_wire_put32(host_files+25*4096+4,1);frost_wire_put32(host_files+25*4096+56,store_crc_ram(host_files+25*4096,56));memset(host_files+4096*12,0x5a,4096);++files_epoch;}
  memcpy(image,host_files,sizeof image);for(i=0;i<60;++i)was[i]=record(i);
  fp_pieces=0;store_ctl_mask=0;if(!store_save_preset(4,w,now))check("save for the count",0);while(store_job.step)store_job_tick();total=fp_pieces;next=record(4);
  for(cut=1;cut<=total+1;++cut)for(k=0;k<8;++k){
   fp_seed=cut*977+k*31+1;fp_left=0;memcpy(host_files,image,sizeof image);++files_epoch;store_job.step=0;files_writing=0;files_busy=FROST_FILES_SECTORS;fp_dead=0;fp_pieces=0;fp_cut=cut;
   (void)store_save_preset(4,w,now);for(i=0;i<9000 && store_job.step && !fp_dead;++i)store_job_tick();
   store_job.step=0;files_writing=0;files_busy=FROST_FILES_SECTORS;fp_dead=fp_cut=0;store_job_failed=0;++files_epoch;     /* power is back */
   for(i=0;i<60;++i)if(record(i)!=was[i]){if(i==4 && record(i)==next)++fresh;else ++wrong;}else if(i==4)++old;
   if(!globals_record())++wrong;
   if(!store_save_preset(4,w,now)){++stuck;continue;}while(store_job.step)store_job_tick();
   for(i=0,b0=0;i<33;++i){uint32_t x=files_header(i);b0+=x && files_word(x+8)==FROST_PST_FIRM && files_name_is(x,"psx-0");}
   if(store_job_failed || record(4)!=next || b0!=1)++stuck;store_job_failed=0;
  }
  printf("   %u pieces, %u cuts: %u old, %u new, %u damaged, %u next saves failed\n",total,(total+1)*8,old,fresh,wrong,stuck);
  check("a power cut anywhere leaves the old or the new preset, all others intact",!wrong && old && fresh);check("  and the next save works and clears the leftovers",!stuck);}
 /* settings cut the same way */
 {uint32_t d;unsigned total,cut,wrong=0;memcpy(host_files,image,sizeof image);++files_epoch;fp_pieces=0;globals.brightness=20;globals_next=now;globals_save(now);do{globals_service(now);store_job_tick();}while(store_job.step);total=fp_pieces;
  for(cut=1;cut<=total;++cut)for(k=0;k<8;++k){memcpy(host_files,image,sizeof image);++files_epoch;fp_left=0;fp_seed=cut*131+k;fp_dead=0;fp_pieces=0;fp_cut=cut;globals.brightness=20;globals_save(now);globals_service(now);
   for(i=0;i<9000 && store_job.step && !fp_dead;++i)store_job_tick();store_job.step=0;files_writing=0;files_busy=FROST_FILES_SECTORS;fp_dead=fp_cut=0;++files_epoch;
   d=globals_record();if(!d || (FROST_FILE_AT(d)[8]!=40 && FROST_FILE_AT(d)[8]!=20) || !store_preset(4))++wrong;}
  check("a power cut leaves the old or the new settings",total && !wrong);memcpy(host_files,image,sizeof image);++files_epoch;store_job_failed=0;}
 /* presets of the builds whose NAM had its cab inside: a free block makes it an IR block, a full chain keeps it */
 {static const float nam[9]={1,3,60,1,2,3,25,100,5000};static const uint8_t fill[7]={FROST_TS,FROST_EQ,FROST_GAIN,FROST_GATE,FROST_CHORUS,FROST_DELAY,FROST_DYNACOMP};uint8_t *r;
  ge_init();host_load_budget=400000u;memset(store_buf,0,sizeof store_buf);
  for(i=0;i<3;++i){r=store_buf+436*i;old_record(r,i?"FULL":"ROOM");r[2]=4;for(k=0;k<9;++k)r[21+k]=(uint8_t)k;floats(r+32+44*3,FROST_NAM,i!=2,9,nam);
   for(k=0;k<(i==1?8u:4u);++k){unsigned s=k<3?k:k+1;floats(r+32+44*s,k<7?fill[k]:FROST_HLPF,1,0,0);}
   r[30]=8;r[31]=0;r[428]=5;r[429]=0;seal(r);}
  old_file("psx-0",0,FROST_PST_FIRM,9*436);restart();for(i=0;i<60;++i)run(1);settle();
  check("a NAM's own cab becomes an IR block",fw_flash_load(0));settle();check("  right after it, on; the built-in cab for one no longer stored",ge_type(5)==FROST_IR && ge_order(3)==3 && ge_order(4)==5 && ge_order(5)==4 && ge_enabled(5) && !ir_cabs[5] && !ir_cabs[3]);
  check("  with its volume and cuts",raw_float(5,0)==0.25f && ge_value(5,1)==100 && ge_value(5,2)==5000 && ge_value(3,6)==50 && ge_value(3,7)==0 && ge_value(3,8)==20000);
  check("  the NAM's own controls stay",ge_value(3,0)==1 && ge_value(3,3)==10 && ge_value(3,5)==30);check("  the CTL switch still has both",ctl_mask==(8u|32u));
  check("one with the NAM off",fw_flash_load(2));settle();check("  has the IR off too",ge_type(5)==FROST_IR && !ge_enabled(5) && !ge_enabled(3));
  check("a full chain",fw_flash_load(1));settle();for(k=i=0;i<9;++i)k+=ge_type(i)==FROST_IR || ge_type(i)==FROST_EMPTY;check("  keeps the cab in the NAM",!preset_client.error && !k && ir_cabs[3]==1 && ge_value(3,6)==25 && ge_value(3,8)==5000 && ctl_mask==8u);
  fw_flash_save(8);settle();check("  and saves and loads that way",fw_flash_load(0) && (settle(),1) && fw_flash_load(8) && (settle(),ir_cabs[3]==1 && ge_type(3)==FROST_NAM));host_load_budget=211000u;}
 /* old presets from a real pedal, when a file with its storage is given */
 if(c>4){static uint8_t real[sizeof host_files];FILE *f=fopen(v[4],"rb");if(!f || fread(real,1,sizeof real,f)!=sizeof real)return 2;fclose(f);memcpy(host_files,real,sizeof real);restart();for(i=0;i<60;++i)run(1);settle();
  unsigned n=0,refused=0,kept=0,files=0;for(i=0;i<60;++i)if(store_preset(i)){char name[17];unsigned s,on=0;store_preset_name(i,name);++n;now+=9000;settle();if(!fw_flash_load(i)){++refused;continue;}settle();for(s=0;s<9;++s)on+=ge_type(s)!=FROST_EMPTY;refused+=preset_client.error!=0;
   printf("   %02u %-16s %u blocks, %u left out%s\n",i+1,name,on,old_left_out,preset_client.error?" REFUSED":"");}
  for(i=0;i<33;++i)if(real[i*4096]==0x47 && !strncmp((char *)real+i*4096+24,"psx",3)){++files;kept+=!memcmp(real+i*4096,host_files+i*4096,4096);}
  printf("   %u presets, %u refused, %u files as before\n",n,refused,kept);check("the pedal's own presets load and stay as they are",n && !refused && files && kept==files);}
 /* factory reset */
 globals_factory_erase();check("a factory reset empties the storage",!store_preset(0) && !globals_record() && !globals.factory_state);
 printf("%s\n",bad?"FAILED":"PASSED");return bad;}
