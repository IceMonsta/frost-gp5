/* Experimental 48 kHz native NAM build: cabinets are loaded by the controller from its own files; the old upload command answers "bad operation". */
#include "firmware/protocol/ir_wire.h"
void frost_ir_file_init(void){}
FROST_XCODE FROST_COLD void frost_ir_file_command(const uint8_t *p,unsigned n,uint8_t *reply)
{
    unsigned i;for(i=0;i<32;++i)reply[i]=0;
    reply[0]=0x4c;reply[1]=0x7f;reply[2]=32;frost_wire_put32(reply+4,1);frost_wire_put32(reply+8,n>=12?frost_wire_get32(p+8):0);
    frost_wire_put32(reply+12,FROST_SLOT_BAD_OPERATION);frost_wire_put32(reply+16,FROST_IR_IDLE);
}
