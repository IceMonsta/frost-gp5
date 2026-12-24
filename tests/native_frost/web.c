/* The website's commands on the native NAM build: the NAM block's cab, one cab in a chain, and captures and cabs written
 * over USB into the real file store. With "serve" it answers requests on stdin (a length byte, then the request; replies
 * the same way), so tests/js/native_editor.mjs runs the website's own code against this firmware. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static uint8_t host_files[33u*4096u],web_store[0xdc000u],web_nothing[4096];
static uint8_t *web_flash(uint32_t a)
{return a>=0x13f000u && a<0x160000u?host_files+(a-0x13f000u):a>=0x060000u && a<0x13c000u?web_store+(a-0x060000u):web_nothing;}
/* the driver's own limits (tools/build_native_frost.py FILES, STORE) */
static int web_refused(uint32_t a,uint32_t n)
{return !((a>=0x13f000u && a<0x160000u && n<=0x160000u-a) || (a>=0x060000u && a<0x13c000u && n<=0x13c000u-a));}
#define FROST_FILE_AT(a) ((const volatile uint8_t *)web_flash(a))
#define HOST_FLASH_REFUSED(a,n) web_refused(a,n)
#define FROST_FLASH_AT(a) ((const volatile uint32_t *)(const volatile void *)web_flash(a))
#include "firmware/native_link/ctl/a2r_blob.c"
#define FROST_HOST_STORE 1
#include "../../firmware/native_link/ctl/nam_storage.c"   /* the real one, not the shim's stand-in */
#define FROST_EMPTY_BOOT_CHAIN 1
#include "host.c"
#include "flash_pieces.h"
static unsigned bad;static uint8_t out[100];
static void check(const char *w,int ok){printf("%-74s %s\n",w,ok?"ok":"FAIL");bad|=!ok;}
static void run(unsigned n){while(n--){ge_pump(1);(void)ge_paint();}}
static void settle(void){unsigned i,k=0;for(i=0;i<3000 && k<4;++i){run(1);k=ge_ready() && !save_running() && !store_job.step?k+1:0;}if(k<4){printf("not idle\n");bad=1;}}
static unsigned ask(const uint8_t *q,unsigned n){memset(out,0,sizeof out);return ge_host(q,n,out);}
static unsigned ask3(unsigned op,unsigned slot){uint8_t q[3]={0x7e,(uint8_t)op,(uint8_t)slot};return ask(q,3);}
static unsigned ask4(unsigned op,unsigned slot,unsigned v){uint8_t q[4]={0x7e,(uint8_t)op,(uint8_t)slot,(uint8_t)v};(void)ask(q,4);return out[2];}
static unsigned flash(unsigned op,uint32_t a,const void *d,unsigned n)
{uint8_t q[64]={0x7e,(uint8_t)op};unsigned i;for(i=0;i<4;++i)q[2+i]=(uint8_t)(a>>8*i);if(d)memcpy(q+6,d,n);(void)ask(q,6+n);return out[2];}
static unsigned readable(uint32_t a,unsigned n){uint8_t q[7]={0x7e,5,(uint8_t)a,(uint8_t)(a>>8),(uint8_t)(a>>16),(uint8_t)(a>>24),(uint8_t)n};(void)ask(q,7);return out[2];}
/* a stored file as the website writes it: the data, then its header */
static int put(unsigned kind,unsigned slot,const void *data,unsigned bytes,const char *name)
{
    frost_store_header_t h;uint32_t a=bank_address(kind,slot,0);unsigned i,ok=1;const uint8_t *b=(const uint8_t *)data;
    memset(&h,0,sizeof h);h.magic=FROST_STORE_MAGIC;h.sequence=1;h.what=kind|slot<<8|(uint32_t)FROST_STORE_VERSION<<16;h.length=bytes;h.crc=a2r_crc32(b,bytes);
    strncpy(h.name,name,FROST_NAME);h.check=a2r_crc32((const uint8_t *)&h,sizeof h-4);
    for(i=0;i<FROST_STORE_CAPTURE_BANK;i+=4096u)ok&=flash(7,a+i,0,0);
    for(i=0;i<bytes;i+=56u)ok&=flash(8,a+64u+i,b+i,bytes-i<56u?bytes-i:56u);
    ok&=flash(8,a+8u,(uint8_t *)&h+8,56)&flash(8,a,&h,8);return (int)ok;
}
static int serve(void)
{
    uint8_t q[256];int n;
    while((n=getchar())!=EOF){unsigned r;if(fread(q,1,(size_t)n,stdin)!=(size_t)n)break;r=ask(q,(unsigned)n);if(r>sizeof out)r=0;putchar((int)r);fwrite(out,1,r,stdout);fflush(stdout);run(3);}
    return 0;
}
int main(int c,char **v)
{
    static uint32_t capture[1152];unsigned i,captured,ok;FILE *h=fopen(v[1],"rb");uint8_t changed[6]={0x7e,0x0e,0x46,0x4e,0x46,0x31};
    captured=(unsigned)fread(capture,1,sizeof capture,h);fclose(h);if(!captured)return 2;
    memset(web_store,0xff,sizeof web_store);ge_init();host_load_budget=211000u;frost_store_scan();settle();settle();
    if(c>3 && !strcmp(v[c-1],"serve"))return serve();
    for(i=0;i<9;++i)if(ge_type(i)!=FROST_EMPTY){(void)ge_type_change(i,FROST_EMPTY);settle();}
    check("the NAM goes in over USB",ask4(0x17,0,FROST_NAM));settle();check("  and starts on",editor.desired_enabled[0] && editor.enabled[0]);
    check("it has no cab of its own and takes none",!ask4(0x1a,0,1) && ask3(0x19,0)==25 && out[4]==0);ir_cabs[0]=1;   /* one of a full old preset */
    check("such a cab is read: built in",ask3(0x19,0)==25 && out[2]==1 && out[3]==0 && out[4]==1 && !out[6] && out[7]==1 && !strcmp((char *)out+8,"BUILT-IN"));
    check("no cab",ask4(0x1a,0,0));settle();check("  comes back",ask3(0x19,0)==25 && out[4]==0 && out[7]==1 && !strcmp((char *)out+8,"NONE") && ir_cabs[0]==0);
    ir_cabs[0]=1;check("another cab there is refused",!ask4(0x1a,0,2) && ir_cabs[0]==1);
    check("another block has no cab",ask3(0x19,1)==3 && !out[2] && !ask4(0x1a,1,1));
    check("a second NAM is refused",!ask4(0x17,1,FROST_NAM));check("  an IR beside the NAM is not",ask4(0x17,3,FROST_IR));settle();check("  stands right after it, with its cab",ge_type(3)==FROST_IR && ge_order(3)==3 && !ir_cabs[3] && !ir_cabs[0] && editor.enabled[3]);check("  a second IR is",!ask4(0x17,1,FROST_IR));(void)ask4(0x17,3,FROST_EMPTY);settle();
    check("  another effect is not",ask4(0x17,1,FROST_TS));settle();check("the NAM's place takes an IR",ask4(0x17,0,FROST_IR));settle();
    check("  whose files go to 42",ask4(0x1a,0,42) && !ask4(0x1a,0,43) && ask3(0x19,0)==25 && out[4]==42 && !out[7] && !strcmp((char *)out+8,"EMPTY"));settle();
    check("captures are readable, nothing around them",readable(0x060000,64) && readable(0x13bfc0,64) && !readable(0x05fff0,16) && !readable(0x13bff0,32) && !readable(0x13c000,4) && !readable(0x13eff0,16) && readable(0x13f000,64) && !readable(0x160000,4));
    ok=!flash(7,0x05f000,0,0) && !flash(7,0x13c000,0,0) && !flash(7,0x13d000,0,0) && !flash(7,0x13e000,0,0) && !flash(7,0x160000,0,0) && !flash(7,0x170000,0,0) && !flash(7,0x060004,0,0) && !flash(7,0xfffff000u,0,0);
    check("erases outside are refused",ok);
    ok=!flash(8,0x05fffc,capture,8) && !flash(8,0x13bffc,capture,8) && !flash(8,0x13c000,capture,8) && !flash(8,0x170000,capture,8) && !flash(8,0x060002,capture,8);check("writes outside are refused",ok);
    check("a capture is written",put(FROST_STORE_CAPTURE,55,capture,captured,"Last capture"));check("  and unknown until the computer is done",!frost_store_crc(FROST_STORE_CAPTURE,55));
    check("  then listed",ask(changed,6)==3 && out[2]==1 && frost_store_crc(FROST_STORE_CAPTURE,55) && !strcmp(frost_store_name(FROST_STORE_CAPTURE,55),"Last capture"));
    {static uint32_t back[1152];check("  and read whole",frost_store_read(FROST_STORE_CAPTURE,55,back)==captured && !memcmp(back,capture,captured));}
    {   /* its place in a saved preset, as web/store.js reads and writes it */
        uint32_t p;unsigned k;for(i=0;i<11;++i)store_save_label[i]="WEB PRESET"[i];(void)ask4(0x17,1,FROST_NAM);settle();(void)fw_flash_save(20);settle();p=store_preset(20);
        k=p?files_word(p+32+44*9):0;check("a preset keeps the IR's cab as its number, the NAM's as none",p && FROST_FILE_AT(p)[2]==4 && FROST_FILE_AT(p)[32]==FROST_IR && FROST_FILE_AT(p)[76]==FROST_NAM && (k&0xffffu)==0u && k>>16==41u);
    }
    files_writing=1;check("no write while the pedal saves",!flash(7,0x060000,0,0));files_writing=0;
    printf("%s\n",bad?"FAILED":"PASSED");return bad;
}
