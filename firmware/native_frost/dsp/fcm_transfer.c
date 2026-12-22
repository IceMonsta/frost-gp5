/* Experimental 48 kHz native NAM build: captures come over the NAM link. The 420 bytes of the old receive buffer stay reserved so that the
 * overlay pool behind them keeps its address. */
#include "fcm_effect.h"
#include "../../firmware/protocol/fcm_wire.h"
#include "../../engine/hot_code.h"
#if defined(__arm__) && defined(GP5_FIRMWARE)
FROST_LARGE_WORKSPACE
#endif
__attribute__((used)) uint32_t frost_nam_spare[105];
void frost_fcm_rx_init(void){}
void frost_fcm_command(const uint8_t *request,unsigned bytes,uint8_t *reply)
{unsigned i;(void)request;(void)bytes;for(i=0;i<FROST_FCM_REPLY_BYTES;++i)reply[i]=0;}
