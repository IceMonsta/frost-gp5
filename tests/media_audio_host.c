/* The recording and playback half of the output, with the audio link's real state at its real addresses (Linux). */
#define _GNU_SOURCE 1
#include <stdint.h>
#include <sys/mman.h>
__asm__(".macro dmb x:vararg\n.endm");
#define FROST_USB_AUDIO 1
#define FROST_IR_LINK 1
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#include "line_host.c"
/* The shared RAM and the registers the link touches; 0 if the computer has something there. */
API int media_map(void)
{
    static const uintptr_t at[]={0x1001E000u,0x4000C000u,0x40020000u,0xE0001000u};static int done;unsigned i;
    for(i=0;!done && i<4u;++i)
        if(mmap((void *)at[i],0x2000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)!=(void *)at[i])return 0;
    done=1;return 1;
}
API void media_render(float l,float r,unsigned frame,unsigned off,unsigned valid,unsigned volume)
{
    int32_t left[64],right[64];unsigned i;FrostIrlState *s=FROST_IRL;
    s->frame_ok=valid;s->usb_direct_off=off;
    for(i=0;i<64;++i){left[i]=frost_output_pack(l);right[i]=frost_output_pack(r);
        FROST_MEDIA_PLAY[i]=frame;}
    fw_output_block(left,right,left_buffer+1,right_buffer+1,volume);
}
/* As the platform lays the blocks out (audio.h ABUF, in words): inL 0, inR 128, outL 256, outR 384, two halves of 64. */
API void media_render_dry(float l,float r,int in_a,int in_b,unsigned half)
{
    static uint32_t abuf[512];int32_t left[64],right[64];unsigned i;FROST_IRL->frame_ok=1;FROST_IRL->usb_direct_off=0;
    for(i=0;i<512;++i)abuf[i]=0x5a5a5a5au;
    for(i=0;i<64;++i){left[i]=frost_output_pack(l);right[i]=frost_output_pack(r);FROST_MEDIA_PLAY[i]=0x20002000u;
        abuf[64u*half+i]=(uint32_t)(in_a+(int)i*65536);abuf[128u+64u*half+i]=(uint32_t)in_b;}
    fw_output_block(left,right,abuf+256u+64u*half,abuf+384u+64u*half,65536);
}
API unsigned media_recorded(unsigned i){return FROST_MEDIA_RECORD[i];}
API int media_right(unsigned i){return (int32_t)right_buffer[i+1];}
/* Both frames of the exchange: one may be on the wire while a block is recorded. */
API void media_dma_sentinel(void){for(unsigned i=0;i<FROST_NAM_BUFFER/4u;++i)frost_nam_tx(0)[i]=frost_nam_tx(1)[i]=0xdeadbeefu;}
API unsigned media_dma_untouched(void)
{for(unsigned i=0;i<FROST_NAM_BUFFER/4u;++i)if(frost_nam_tx(0)[i]!=0xdeadbeefu || frost_nam_tx(1)[i]!=0xdeadbeefu)return 0;return 1;}
