/* The 20 factory presets of the native NAM build: a new pedal gets them once, a pedal with presets never. */
#include <stdio.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#define FROST_FACTORY_PRESETS 1
#include "host.c"
#include "flash_pieces.h"
static unsigned bad;
static void check(const char *w,int ok){printf("%-74s %s\n",w,ok?"ok":"FAIL");bad|=!ok;}
static void run(unsigned n){while(n--){ge_pump(1);(void)ge_paint();}}
static unsigned settle(void){unsigned i,k=0;for(i=0;i<3000 && k<4;++i){run(1);k=ge_ready() && factory_checked && !save_running() && !store_job.step && !globals_due?k+1:0;}if(k<4){printf("not idle\n");bad=1;}return i;}
/* power off and on: only the flash stays */
static void restart(void)
{static uint8_t keep[sizeof host_files];if(fp_left)fp_end(1);memcpy(keep,host_files,sizeof keep);fp_dead=fp_cut=fp_pieces=0;globals_next=0;ge_init();host_load_budget=211000u;
 memcpy(host_files,keep,sizeof keep);++files_epoch;fw_init();fw_dsp_ready();boot_nam_on=0;}
static unsigned stored(void){unsigned i,n=0;for(i=0;i<FROST_PRESETS;++i)n+=store_preset(i)!=0;return n;}
static unsigned saved_state(void){uint32_t d=globals_record();return d?FROST_FILE_AT(d)[13]:9u;}
static uint8_t want[FROST_FACTORY_COUNT][FROST_PST_BYTES];
static unsigned originals(void)
{unsigned i,k,n=0;for(i=0;i<FROST_FACTORY_COUNT;++i){uint32_t r=store_preset(i);for(k=0;r && k<FROST_PST_BYTES && FROST_FILE_AT(r)[k]==want[i][k];++k){}n+=k==FROST_PST_BYTES;}return n;}
static void old_file(const char *name)      /* an empty file of a regular Frost, by name */
{uint8_t *h=host_files;memset(h,0xff,4096);memset(h,0,60);frost_wire_put32(h,FROST_FILE_MAGIC);frost_wire_put32(h+4,1);frost_wire_put32(h+8,FROST_PST_FIRM);frost_wire_put32(h+12,400);
 memset(store_buf,0,400);frost_wire_put32(h+16,store_crc_ram(store_buf,400));h[20]=1;strcpy((char *)h+24,name);frost_wire_put32(h+56,store_crc_ram(h,56));memcpy(h+64,store_buf,400);++files_epoch;}
int main(int c,char **v)
{
 static uint8_t image[sizeof host_files],full[sizeof host_files];unsigned i,k,n;FILE *h=fopen(v[1],"rb");ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);
 for(i=0;i<FROST_FACTORY_COUNT;++i){store_expand_factory_record(frost_factory_data+frost_factory_offsets[i],want[i]);if(!store_convert_record(want[i],want[i]))bad=1;}
 /* a new pedal */
 ge_init();host_load_budget=211000u;n=settle();n=fp_pieces;
 check("a new pedal gets the 20 factory presets",!factory_error && stored()==20u && originals()==20u);
 check("  and remembers it",globals.factory_state==1 && saved_state()==1);
 check("  it starts with the first one",current_preset==0 && ge_type(0)==30 && ge_type(1)==FROST_ACOUSTIC && ge_enabled(1));
 memcpy(image,host_files,sizeof image);
 /* every one loads, whole and within the processor limit */
 for(i=0;i<20u;++i){char name[17];unsigned s,wrong=0;now+=9000;settle();store_preset_name(i,name);k=(unsigned)fw_flash_load(i);settle();
  for(s=0;s<FROST_SLOT_COUNT;++s){const uint8_t *q=want[i]+32+44*s;wrong+=ge_actual_type(s)!=q[0] || (q[0]!=FROST_EMPTY && ge_actual_enabled(s)!=q[1]);
   for(unsigned p=0;p<q[3];++p)wrong+=ge_raw(s,p)!=frost_wire_get32(q+4+4*p);wrong+=ir_cabs[s]!=0;}
  printf("   %02u %-16s %u cycles\n",i+1u,name,ge_load_chain());
  if(!k || preset_client.error || wrong || old_left_out || old_was_fcm || ge_load_chain()>211000u){printf("   REFUSED or changed: %u %u %u\n",k,preset_client.error,wrong);bad=1;}}
 check("all 20 load as they are, within the limit",!bad);
 settle();memcpy(image,host_files,sizeof image);restart();settle();check("nothing is written again at the next start",!memcmp(image,host_files,sizeof image));
 /* deleting and changing them */
 (void)store_rename_preset(4,"MINE",now);settle();check("a renamed preset",originals()==19u);
 restart();settle();check("  stays renamed",originals()==19u && stored()==20u);
 /* a power cut at every piece of the setup: the next start finishes it */
 for(i=1,k=0;i<=n;++i){ge_init();host_load_budget=211000u;fp_left=0;fp_dead=0;fp_pieces=0;fp_seed=i*977u;fp_cut=i;
  for(unsigned j=0;j<3000u && !fp_dead;++j)run(1);restart();settle();
  if(factory_error || stored()!=20u || originals()!=20u || saved_state()!=1){++k;printf("   cut %u of %u: %u stored, %u right\n",i,n,stored(),originals());}}
 printf("   %u cuts\n",n);check("a power cut during the setup: the next start finishes it",n>40u && !k);
 /* pedals that have presets */
 ge_init();host_load_budget=211000u;globals.factory_state=1;settle();(void)fw_flash_save(30);settle();check("a pedal with one preset of its own",stored()==1);
 {uint32_t d=globals_record();if(d){uint8_t *g=host_files+(d-FROST_FILES_BASE)/4096u*4096u;memset(g,0xff,4096);++files_epoch;}}
 restart();settle();check("  gets none, even without its settings",stored()==1 && globals.factory_state==1 && saved_state()==1);
 {static const char *names[3]={"psx-3","psn-0","pst-1"};for(i=0;i<3u;++i){ge_init();host_load_budget=211000u;old_file(names[i]);memcpy(image,host_files,4096);restart();settle();
  printf("   %s\n",names[i]);check("  nor one with an unread file of an earlier Frost, which stays",!stored() && globals.factory_state==1 && !memcmp(image,host_files,4096));}}
 /* reset, and a flash that cannot be written */
 ge_init();host_load_budget=211000u;settle();globals_factory_erase();factory_store_init();boot_load_done=0;(void)globals_save(now);settle();check("a factory reset brings them back",originals()==20u && globals.factory_state==1);
 ge_init();host_load_budget=211000u;memset(host_files,0,sizeof host_files);++files_epoch;fp_slow=1;ge_host_wrote_flash();
 for(i=0;i<3000u && !factory_checked;++i){run(1);files_host_write_ms=now;}check("a start that cannot write goes on, with a message",factory_checked && factory_error && !strcmp(editor_message(),"FACTORY SETUP FAILED"));
 /* the storage of a real pedal, when a file with it is given */
 if(c>4){FILE *f=fopen(v[4],"rb");if(!f || fread(full,1,sizeof full,f)!=sizeof full)return 2;fclose(f);memcpy(host_files,full,sizeof full);restart();files_host_written=0;n=stored();settle();
  for(k=i=0;i<sizeof full/4096u;++i)k+=full[i*4096]==0x47 && !strncmp((char *)full+i*4096+24,"ps",2) && memcmp(full+i*4096,host_files+i*4096,4096);
  printf("   %u presets\n",n);check("a real pedal's presets stay as they are",n && stored()==n && !k);}
 printf("%s\n",bad?"FAILED":"PASSED");return bad;}
