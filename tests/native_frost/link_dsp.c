#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
__asm__(".macro dmb x:vararg\n.endm");
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define FROST_AUDIO_RAM
#define FROST_NOINLINE __attribute__((noinline))
#define FROST_XCODE_TAIL_APPEND
#define FROST_FAR(f) f
typedef struct FrostIR FrostIR;static unsigned frost_ir_remote=1;static uint32_t frost_ir_remote_cycles;
unsigned (*frost_nam_fn)(const float *,float *,unsigned);
typedef struct {float mix[64];const float *from;uint32_t spare[40];} FrostNamPair;static FrostNamPair frost_nam_pair;   /* effects/nam/nam.h */
#include "firmware/dsp/nam_link.h"
int ds_init(void){uintptr_t a[3]={0x1001E000,0x4000C000,0x40020000};for(int i=0;i<3;++i)if(mmap((void *)a[i],0x2000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)!=(void *)a[i])return 0;frost_irl_init();return 1;}
const void *ds_begin(void){FrostIrlState *s=FROST_IRL;unsigned tx=s->tx;REG(0x4000C004u)=0;frost_irl_block_begin();return s->tx!=tx?frost_nam_tx(tx):0;}
void *ds_rx(void){return (void *)(uintptr_t)FROST_NAM_RX;}
static unsigned ds_cab_on;unsigned ds_cab(void){return ds_cab_on;}
void ds_nam(const float *x,float *y){ds_cab_on=frost_nam_fn(x,y,1);frost_nam_pair.from=0;}
/* a NAM (on or off) with the IR block right after it, both level 50 */
void ds_pair(const float *x,float *y,unsigned on)
{float nam[64];ds_cab_on=frost_nam_fn(x,nam,on);memcpy(frost_nam_pair.mix,nam,256);frost_nam_pair.from=on?0:frost_nam_pair.mix;memcpy(y,frost_irl_stream(0,on?nam:x),256);}
void ds_ir(const float *x,float *y){memcpy(y,frost_irl_stream(0,x),256);}
void ds_end(void){frost_irl_block_end();}
void ds_record(unsigned b){for(unsigned i=0;i<64;++i)FROST_MEDIA_RECORD[i]=(b*64+i)&0x7fff;}
uint32_t ds_played(unsigned i){return FROST_MEDIA_PLAY[i];}
int ds_control(unsigned op){frost_irl_flash_control(op);return (int)FROST_IRL->quiet;}
void ds_loader(void){frost_irl_quiet();}
void ds_busy(int on){if(on)REG(FROST_IRL_DMA0+0x20u)|=2u;else REG(FROST_IRL_DMA0+0x20u)&=~2u;}
uint32_t ds_stat(unsigned i){FrostIrlState *s=FROST_IRL;uint32_t v[]={s->frames_ok,s->frames_bad,s->resyncs,0,0,0,0,s->frame_ok,s->sound};return v[i];}
