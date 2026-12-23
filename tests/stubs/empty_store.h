/* Host tests without stored captures or cabs (firmware/native_nam/nds32/storage.h); host_store_names lets a test name some. */
#include "firmware/native_link/ctl/nam_storage.h"
void frost_store_scan(void){}
static char host_store_names[2][64][17];
uint32_t frost_store_crc(unsigned kind,unsigned slot){return kind<2u && slot<64u && host_store_names[kind][slot][0]?slot+1u:0u;}
const char *frost_store_name(unsigned kind,unsigned slot){return kind<2u && slot<64u?host_store_names[kind][slot]:"";}
unsigned frost_store_read(unsigned kind,unsigned slot,void *out){(void)kind;(void)slot;(void)out;return 0;}
