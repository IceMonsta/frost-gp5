/* stands in for the flash: capture 1 from a file, capture 2 damaged, cab 1 from a file, cab 2 damaged */
#include <string.h>
static uint32_t ts_cap[1152],ts_cab[516];static unsigned ts_capn,ts_cabn;
void frost_store_scan(void){}
uint32_t frost_store_crc(unsigned k,unsigned s){return s==1?(k==FROST_STORE_CAPTURE?ts_cap[2]:0x1234):s==2?0x77777:0;}
const char *frost_store_name(unsigned k,unsigned s){(void)k;(void)s;return "TEST";}
unsigned frost_store_read(unsigned k,unsigned s,void *d){
 if(k==FROST_STORE_CAPTURE){memcpy(d,ts_cap,ts_capn);if(s==2)((uint8_t *)d)[500]^=1;return ts_capn;}
 memcpy(d,ts_cab,ts_cabn);if(s==2)((uint32_t *)d)[2]=44100;return ts_cabn;}
