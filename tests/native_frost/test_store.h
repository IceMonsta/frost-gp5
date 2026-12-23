/* stands in for the flash: capture 1 from a file, capture 2 damaged */
#define HOST_WRITER_PASSES 0u   /* one step of the background writer at a time (slot_editor_host.c) */
#include <string.h>
#define FROST_HOST_STORE 1
static uint32_t ts_cap[1152]; static unsigned ts_capn;
void frost_store_scan(void){}
uint32_t frost_store_crc(unsigned k,unsigned s){(void)k;return s==1?ts_cap[2]:s==2?0x77777:0;}
const char *frost_store_name(unsigned k,unsigned s){(void)k;(void)s;return "TEST";}
unsigned frost_store_read(unsigned k,unsigned s,void *d){(void)k;memcpy(d,ts_cap,ts_capn);if(s==2)((uint8_t *)d)[500]^=1;return ts_capn;}
