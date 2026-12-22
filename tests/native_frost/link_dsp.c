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
void (*frost_nam_fn)(const float *,float *);
#include "firmware/dsp/nam_link.h"
int ds_init(void){uintptr_t a[3]={0x1001E000,0x4000C000,0x40020000};for(int i=0;i<3;++i)if(mmap((void *)a[i],0x2000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)!=(void *)a[i])return 0;frost_irl_init();return 1;}
const void *ds_begin(void){FrostIrlState *s=FROST_IRL;unsigned tx=s->tx;REG(0x4000C004u)=0;frost_irl_block_begin();return s->tx!=tx?frost_nam_tx(tx):0;}
void *ds_rx(void){return (void *)(uintptr_t)FROST_NAM_RX;}
void ds_nam(const float *x,float *y){frost_nam_fn(x,y);}void ds_ir(const float *x,float *y){memcpy(y,frost_irl_stream(0,x),256);}
void ds_end(void){frost_irl_block_end();}
void ds_record(unsigned b){for(unsigned i=0;i<64;++i)FROST_MEDIA_RECORD[i]=(b*64+i)&0x7fff;}
uint32_t ds_played(unsigned i){return FROST_MEDIA_PLAY[i];}
uint32_t ds_stat(unsigned i){FrostIrlState *s=FROST_IRL;uint32_t v[]={s->frames_ok,s->frames_bad,s->resyncs,s->loads,s->refused,s->crc,s->ready,s->frame_ok,s->sound};return v[i];}
