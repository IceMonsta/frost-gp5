#include "slot_editor_host.c"
API void irf_cab(unsigned slot,unsigned cab){ir_cabs[slot]=(uint16_t)cab;ir_file_client.next_check=0;}
API unsigned irf_cab_get(unsigned slot){return ir_cabs[slot];}
/* The CRC of the stored cabinet file the controller holds for this IR block, 0 for the built-in one. */
API unsigned irf_held(unsigned slot){return ir_file_client.held_crc[slot];}
API float irf_scale(unsigned index){uint32_t crc,r=store_ir_record(index,&crc);return r?ir_record_normal_scale(r):0.0f;}
API unsigned irf_busy(void){return ir_file_client.state;}
/* The record's IR references: @248 in six-slot records, @32+36N in nine-slot ones (store_rec_refs). */
API unsigned irf_ref(unsigned preset,unsigned bank){uint32_t r=store_preset(preset);unsigned o;if(!r)return 0xffff;o=store_rec_refs(FROST_FILE_AT(r));return FROST_FILE_AT(r)[o+2*bank]|FROST_FILE_AT(r)[o+1+2*bank]<<8;}
API unsigned irf_record(unsigned index){uint32_t crc;return store_ir_record(index,&crc)!=0;}
API void irf_value_view(void){selected=3;view=PARAMETERS;parameter=0;}  /* CAB: the cabinet's first row, its press opens the IR list (2026-12-04) */

API unsigned irf_store_write(unsigned index,const uint8_t *r){
    char name[8]={'i','r','-',0,0,0,0,0};unsigned k,g=index/3;uint32_t d;
    name[3]=(char)('0'+g/10);name[4]=(char)('0'+g%10);
    d=store_group(FROST_IR_FIRM,name,3144);
    for(k=0;k<3144;++k)store_buf[k]=d?FROST_FILE_AT(d)[k]:0;
    for(k=0;k<1048;++k)store_buf[(index%3)*1048+k]=r[k];
    k=(unsigned)store_write_group(FROST_IR_FIRM,name,3144);host_write_now();return k;
}
API void irf_lost_reply(unsigned count){drop_count=count;drop_mode=1;}
API void irf_client_restart(void){ir_file_client_init(&editor);}
