#ifndef FROST_PRESET_STORE_H
#define FROST_PRESET_STORE_H
/* Stage 2 storage (docs/Build%20Firmware.md): one-sector GROUP files in controller
 * flash area A, each an array of fixed-size slots, rewritten copy-on-write
 * (new copy into a free sector, header last, read back, then the old sector
 * erased: a power cut leaves the old or the new file).
 *   presets: firmware FPST, six slots: files pst-0..pst-3, 15 x 264-byte records (60);
 *            nine slots: files psx-0..psx-6, 9 x (40+44N)-byte records (60)
 * Regular Frost's amp models (firmware FFCM, files amp-0..amp-6) are left alone.
 * Main-loop code only (an erase holds this processor up to a few hundred ms;
 * the DSP keeps playing). Never called from audio paths. */
#include "flash_files.h"
#include "engine/control_catalog.h"
#include "firmware/protocol/preset_wire.h"
#include "firmware/protocol/ir_wire.h"
#define FROST_PST_FIRM 0x54535046u            /* "FPST" */
#define FROST_PRESETS 60u
#define FROST_PST_NAME 16u
/* Record version 1 (six slots, 264 bytes): 'FP' 1 0 | name[16] | pre @20 | order[6] @21 |
 * CTL mask @27 | 0 @28..31 | six 36-byte slots @32 | IR refs u16[2] @248 | 0 | CRC32 @260.
 * Version 2 (N > 6 slots, 40+36N bytes): 'FP' 2 N | name[16] | pre @20 | order[N] @21 |
 * CTL mask u16 @30 | N 36-byte slots @32 | IR refs u16[2] @32+36N | CRC32 last.
 * Version 3 uses the same header, 44-byte slots (ten parameters), refs @32+44N.
 * Version 4 is version 3 with type 33 as the native NAM block: MODEL is its capture (0 = none), the first
 * reference is its own cab (0 none, 1 built in) and the second one is the IR block's. Test builds also had cabs next to
 * the captures (own cab 2.., IR references from FROST_IR_SLOTS on): the built-in one plays for them. A NAM's own cab becomes an IR block when it is loaded, if a block is free. Regular Frost takes such a record for an empty preset. */
#define FROST_PST_V1_BYTES 264u
#define FROST_PST_V1_SLOTS 15u
#define FROST_PST_V1_FILES 4u
#if FROST_SLOT_COUNT>6u
#define FROST_PST_VERSION 4u
#define FROST_PST_BYTES (40u+44u*FROST_SLOT_COUNT)
#define FROST_PST_SLOTS (FROST_GROUP_DATA/FROST_PST_BYTES)
#define FROST_PST_LETTER 'x'
#define FROST_IR_SLOTS 42u                    /* ir-00..ir-13 (user decision 2026-12-01) */
#else
#define FROST_PST_VERSION 1u
#define FROST_PST_BYTES FROST_PST_V1_BYTES
#define FROST_PST_SLOTS FROST_PST_V1_SLOTS
#define FROST_PST_LETTER 't'
#define FROST_IR_SLOTS 63u
#endif
#define FROST_PST_FILES ((FROST_PRESETS+FROST_PST_SLOTS-1u)/FROST_PST_SLOTS)
/* Record fields by version (rec may be RAM or flash bytes). */
static unsigned store_rec_stride(const volatile uint8_t *rec){return rec[2]>=3u?44u:36u;}
static unsigned store_rec_slots(const volatile uint8_t *rec){return rec[2]>=2u?rec[3]:6u;}
static unsigned store_rec_refs(const volatile uint8_t *rec){return rec[2]>=2u?32u+store_rec_stride(rec)*rec[3]:248u;}
static unsigned store_rec_ctl(const volatile uint8_t *rec){return rec[2]>=2u?(unsigned)(rec[30]|rec[31]<<8):rec[27];}
static void store_rec_set_ctl(uint8_t *rec,unsigned mask)
{if(FROST_PST_VERSION>=2u){rec[30]=(uint8_t)mask;rec[31]=(uint8_t)(mask>>8);}else rec[27]=(uint8_t)(mask&63u);}
#define FROST_GROUP_DATA (FROST_FILES_SECTOR-FROST_FILE_HEADER)   /* 4032 */
typedef char FrostPresetRecordFits[(FROST_PST_SLOTS*FROST_PST_BYTES<=FROST_GROUP_DATA && FROST_SLOT_COUNT<=9u)?1:-1];   /* order ends at 29, CTL at 30 */
#define FROST_STORE_GUARD_MS 2000u            /* no pedal write this soon after a USB flash write */
static uint8_t store_buf[FROST_GROUP_DATA] __attribute__((aligned(4)));

static void store_group_name(char out[8],char a,char b,char c,unsigned g)
{out[0]=a;out[1]=b;out[2]=c;out[3]='-';out[4]=(char)('0'+g);out[5]=0;out[6]=out[7]=0;}
/* Data address of the newest intact group file, 0 if none. */
static uint32_t store_group(uint32_t firm,const char *name,unsigned bytes)
{
    uint32_t a=files_find(firm,name);
    /* the NAM leaves little time for the data's CRC: once per file until any file changes */
    static uint32_t good;static unsigned good_epoch;
    if(a && a==good && good_epoch==files_epoch && files_word(a+12)==bytes)return a+FROST_FILE_HEADER;
    if(!a || files_word(a+12)!=bytes || files_crc(a+FROST_FILE_HEADER,bytes)!=files_word(a+16))return 0;
    good=a;good_epoch=files_epoch;
    return a+FROST_FILE_HEADER;
}
static uint32_t store_crc_ram(const uint8_t *b,unsigned n)
{uint32_t c=0xffffffffu;unsigned k;while(n--){c^=*b++;for(k=0;k<8u;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return ~c;}
static int store_sector_blank(unsigned s)
{uint32_t a=FROST_FILES_BASE+s*FROST_FILES_SECTOR,i;for(i=0;i<FROST_FILES_SECTOR;i+=4)if(files_word(a+i)!=0xffffffffu)return 0;return 1;}
/* The NAM leaves the flash only short gaps between audio blocks: 4 KB take some seconds. So a write runs in the background,
 * a piece per main-loop pass, in the same order as regular Frost's: a free sector, the data, read back, the header, and only
 * then the older copies go. Until the header is there the old copy counts. store_buf belongs to the job while it runs. */
#define FROST_STORE_SLICE_US 2000u
enum {STORE_IDLE,STORE_CLEAR,STORE_DATA,STORE_HEADER,STORE_CHECK,STORE_FORGET};
static struct {unsigned step,bytes,at,sector;uint32_t firm,seq;char name[8];} store_job;
static uint32_t store_job_failed;               /* the owner (firm) of a write that failed, until it is reported */
static uint32_t store_job_page[16];
/* 1 = started, 0 = refused: a write is running or no sector is free. */
static int store_write_group(uint32_t firm,const char *name,unsigned bytes)
{
    uint32_t h;unsigned s,t,i;uint8_t covered[FROST_FILES_SECTORS];
    if(store_job.step || bytes>FROST_GROUP_DATA)return 0;
    store_job.seq=0;store_job.sector=FROST_FILES_SECTORS;
    for(s=0;s<FROST_FILES_SECTORS;++s)covered[s]=0;
    for(s=0;s<FROST_FILES_SECTORS;++s)if((h=files_header(s))){
        unsigned n=files_word(h+20)&0xffffu;if(files_word(h+4)>store_job.seq)store_job.seq=files_word(h+4);
        for(t=s;t<s+n && t<FROST_FILES_SECTORS;++t)covered[t]=1;
    }
    for(s=FROST_FILES_SECTORS;s--;)if(!covered[s])store_job.sector=s;
    if(store_job.sector==FROST_FILES_SECTORS)return 0;
    store_job.firm=firm;store_job.bytes=bytes;store_job.at=0;
    for(i=0;i<8u;++i)store_job.name[i]=0;
    for(i=0;i<7u && name[i];++i)store_job.name[i]=name[i];
    store_job.step=STORE_CLEAR;files_writing=1;files_busy=store_job.sector;
    return 1;
}
static void store_job_end(int failed)
{
    if(failed)store_job_failed=store_job.firm;
    store_job.step=STORE_IDLE;files_writing=0;files_busy=FROST_FILES_SECTORS;
    gp5_uart0_rx_err_clear();
}
static void store_job_tick(void)
{
    uint32_t a=FROST_FILES_BASE+store_job.sector*FROST_FILES_SECTOR,h;unsigned i,n,s;
    if(!store_job.step || gp5_flash_service(FROST_STORE_SLICE_US))return;
    if(store_job.step==STORE_CLEAR){
        store_job.step=STORE_DATA;
        if(!store_sector_blank(store_job.sector) && gp5_flash_erase_begin(a,FROST_STORE_SLICE_US)<0)store_job_end(1);
    }else if(store_job.step==STORE_DATA){
        uint32_t to=a+FROST_FILE_HEADER+store_job.at;
        if(store_job.at<store_job.bytes){
            n=256u-(to&255u);if(n>((store_job.bytes-store_job.at+3u)&~3u))n=(store_job.bytes-store_job.at+3u)&~3u;
            if(gp5_flash_program_begin(to,(const uint32_t *)(const void *)(store_buf+store_job.at),n,FROST_STORE_SLICE_US)<0){store_job_end(1);return;}
            store_job.at+=n;return;
        }
        for(i=0;i<store_job.bytes;++i)if(FROST_FILE_AT(a+FROST_FILE_HEADER)[i]!=store_buf[i]){store_job_end(1);return;}
        store_job.step=STORE_HEADER;
    }else if(store_job.step==STORE_HEADER){
        uint8_t *hb=(uint8_t *)(void *)store_job_page;
        for(i=0;i<64u;++i)hb[i]=i<60u?0:0xff;
        frost_wire_put32(hb,FROST_FILE_MAGIC);frost_wire_put32(hb+4,store_job.seq+1u);frost_wire_put32(hb+8,store_job.firm);frost_wire_put32(hb+12,store_job.bytes);
        frost_wire_put32(hb+16,store_crc_ram(store_buf,store_job.bytes));hb[20]=1;hb[21]=0;
        for(i=0;i<8u;++i)hb[24+i]=(uint8_t)store_job.name[i];
        frost_wire_put32(hb+56,store_crc_ram(hb,56));
        store_job.step=STORE_CHECK;
        if(gp5_flash_program_begin(a,store_job_page,60,FROST_STORE_SLICE_US)<0)store_job_end(1);
    }else if(store_job.step==STORE_CHECK){
        files_busy=FROST_FILES_SECTORS;
        if(files_header(store_job.sector)!=a){store_job_end(1);return;}
        store_job.step=STORE_FORGET;++files_epoch;
    }else{      /* every older copy: a power cut can leave two */
        files_busy=FROST_FILES_SECTORS;
        for(s=0;s<FROST_FILES_SECTORS;++s)if(s!=store_job.sector && (h=files_header(s)) && files_word(h+8)==store_job.firm && files_name_is(h,store_job.name)){
            files_busy=s;if(gp5_flash_erase_begin(h,FROST_STORE_SLICE_US)<0)store_job_end(0);
            return;
        }
        store_job_end(0);
    }
}
/* ---- presets ---- */
/* Flash address of preset i's record (own magic/version/CRC checked), 0 if empty. */
static uint32_t store_preset(unsigned i)
{
    char name[8];uint32_t d,r;
    if(i>=FROST_PRESETS)return 0;
    store_group_name(name,'p','s',FROST_PST_LETTER,i/FROST_PST_SLOTS);
    if(!(d=store_group(FROST_PST_FIRM,name,FROST_PST_SLOTS*FROST_PST_BYTES)))return 0;
    r=d+(i%FROST_PST_SLOTS)*FROST_PST_BYTES;
    if((files_word(r)&0xffffu)!=0x5046u || (FROST_FILE_AT(r)[2]!=FROST_PST_VERSION && FROST_FILE_AT(r)[2]!=3u))return 0;
    if(FROST_PST_VERSION>=2u && FROST_FILE_AT(r)[3]!=FROST_SLOT_COUNT)return 0;
    if(files_crc(r,FROST_PST_BYTES-4u)!=files_word(r+FROST_PST_BYTES-4u))return 0;
    return r;
}
/* Preset i was saved by regular Frost with its FCM amp, which is gone here. */
static __attribute__((unused)) int store_preset_was_fcm(unsigned i)
{
    uint32_t r=store_preset(i);unsigned k;
    if(!r || FROST_FILE_AT(r)[2]!=3u)return 0;
    for(k=0;k<FROST_SLOT_COUNT;++k)if(FROST_FILE_AT(r)[32u+44u*k]==FROST_NAM)return 1;
    return 0;
}
static void store_preset_name(unsigned i,char out[17])
{
    uint32_t r=store_preset(i);unsigned k;
    if(!r){out[0]=0;return;}
    for(k=0;k<16u && FROST_FILE_AT(r+4)[k];++k)out[k]=(char)FROST_FILE_AT(r+4)[k];
    out[k]=0;
}
/* 20 log10(x) for x > 0; the controller links no libm. ln(m)=2 atanh((m-1)/(m+1)) with m in 0.75..1.5: under 0.001 dB off. */
static float store_db(float x)
{
    union {float f;uint32_t u;} v;int e;float t,q;
    v.f=x;e=(int)(v.u>>23)-127;v.u=(v.u&0x7fffffu)|0x3f800000u;
    if(v.f>1.5f){v.f*=0.5f;++e;}
    t=(v.f-1.0f)/(v.f+1.0f);q=t*t;
    return 6.0205999f*(float)e+17.371779f*t*(1.0f+q*(0.33333333f+q*0.2f));
}
/* Record (any version) -> current compact body. Unknown effect types
 * become EMPTY; missing parameters take the effect's defaults, values outside
 * the range its nearest limit (a range that shrank); extra stored
 * parameters are ignored; slots the record does not have are EMPTY (a six-slot
 * record in a nine-slot chain). Returns 1 if the record is usable. */
/* The controller runs one NAM and one cab: the record's first of each stays. */
static unsigned store_first(const uint8_t *rec,unsigned type)
{
    unsigned i,n=store_rec_slots(rec),stride=store_rec_stride(rec);
    for(i=0;i<n;++i)if(rec[32+stride*i]==type)return i;
    return FROST_SLOT_COUNT;
}
/* The cabs of the last converted record, numbered as in ir_cabs, and the IR block made from a NAM's own cab. */
static unsigned store_nam_cab,store_ir_cab,store_nam_slot,store_ir_made;
static float store_word_float(uint32_t u){union {float f;uint32_t u;} v;v.u=u;return v.f;}
static void store_read_cabs(const uint8_t *rec,uint32_t *w)
{
    const unsigned at=store_rec_refs(rec),nam=store_first(rec,FROST_NAM),ir=store_first(rec,FROST_IR),v4=rec[2]>=4u;
    unsigned ref[2],i;uint8_t types[FROST_SLOT_COUNT],order[FROST_SLOT_COUNT];
    for(i=0;i<2u;++i)ref[i]=rec[at+2u*i]|(unsigned)rec[at+1u+2u*i]<<8;
    store_nam_slot=nam;store_ir_made=FROST_SLOT_COUNT;store_nam_cab=store_ir_cab=0;
    if(ir<FROST_SLOT_COUNT){unsigned r=ref[v4 && nam<FROST_SLOT_COUNT?1:0];store_ir_cab=r<FROST_IR_SLOTS?r+1u:0u;}
    else if(v4 && nam<FROST_SLOT_COUNT)store_nam_cab=ref[0]?1u:0u;
    if(store_nam_cab)for(i=0;i<FROST_SLOT_COUNT;++i)if(w[FROST_PW_TYPES+i]==FROST_EMPTY){
        uint32_t *more=w+FROST_PW_IR+(FROST_PARAMETERS-3u)*nam+3u;union {float f;uint32_t u;} v;float knob=store_word_float(more[0])*0.02f;
        w[FROST_PW_TYPES+i]=FROST_IR;w[FROST_PW_ENABLED+i]=w[FROST_PW_ENABLED+nam];w[FROST_PW_BYPASS+i]=w[FROST_PW_BYPASS+nam];
        v.f=knob*knob;w[FROST_PW_PARAMS+3u*i]=v.u;w[FROST_PW_PARAMS+3u*i+1u]=more[1];w[FROST_PW_PARAMS+3u*i+2u]=more[2];
        v.f=50.0f;more[0]=v.u;v.f=0.0f;more[1]=v.u;v.f=20000.0f;more[2]=v.u;
        store_ir_cab=store_nam_cab=0;store_ir_made=i;break;
    }
    for(i=0;i<FROST_SLOT_COUNT;++i){types[i]=(uint8_t)w[FROST_PW_TYPES+i];order[i]=(uint8_t)w[FROST_PW_ORDER+i];}
    frost_pair_order(types,order,FROST_SLOT_COUNT);
    for(i=0;i<FROST_SLOT_COUNT;++i)w[FROST_PW_ORDER+i]=order[i];
}
/* The two references of a version 4 record. */
static void store_write_cabs(const uint32_t *w,unsigned nam_cab,unsigned ir_cab,uint16_t refs[2])
{
    unsigned i,nam=0,ir=0;
    for(i=0;i<FROST_SLOT_COUNT;++i){if(w[FROST_PW_TYPES+i]==FROST_NAM)nam=1;if(w[FROST_PW_TYPES+i]==FROST_IR)ir=1;}
    refs[0]=refs[1]=0xffffu;
    if(ir)refs[nam]=ir_cab?(uint16_t)(ir_cab-1u):0xffffu;
    if(nam)refs[0]=(uint16_t)nam_cab;
}
static int store_type_here(unsigned type)
{unsigned i;for(i=0;i<sizeof(frost_picker_types);++i)if(frost_picker_types[i]==type)return 1;return 0;}
/* What the last converted record of regular Frost lost: effects this build does not have, and an FCM turned into a NAM. */
static unsigned store_left_out,store_was_fcm;
static int store_record_to_words(const uint8_t *rec,uint32_t *w)
{
    const unsigned nam_slot=store_first(rec,FROST_NAM),ir_slot=store_first(rec,FROST_IR);
    store_left_out=store_was_fcm=0;
    unsigned i,j,slots=store_rec_slots(rec);union {float f;uint32_t u;} v;float mp[FROST_PARAMETERS];unsigned mn=0;
    for(i=0;i<FROST_PRESET_COMPACT_WORDS;++i)w[i]=0;
    w[0]=FROST_PRESET_VERSION_COMPACT;w[1]=44100;w[2]=rec[20]>FROST_SLOT_COUNT?FROST_SLOT_COUNT:rec[20];
    for(i=0;i<FROST_SLOT_COUNT;++i){
        static const uint8_t none[4]={FROST_EMPTY,0,0,0};
        const uint8_t *s=i<slots?rec+32+store_rec_stride(rec)*i:none;unsigned type=s[0];
        mn=0;
        if(i<slots && type!=FROST_EMPTY){
            /* Deprecated merged blocks map onto their replacements. The stored
             * parameter count distinguishes old GAIN/HLPF saves from new ones. */
            unsigned oc=s[3]<(store_rec_stride(rec)-4u)/4u?s[3]:(store_rec_stride(rec)-4u)/4u;
            float o0,o1,o2;   /* the stored words are float32 bits */
            v.u=oc>0?frost_wire_get32(s+4):0;o0=v.f;v.u=oc>1?frost_wire_get32(s+8):0;o1=v.f;v.u=oc>2?frost_wire_get32(s+12):0;o2=v.f;
            if(type==FROST_LOWPASS){type=FROST_HLPF;mn=6;mp[0]=20.0f;mp[1]=0.71f;mp[2]=oc>0?o0:8000.0f;mp[3]=oc>1?o1:0.71f;mp[4]=0.0f;mp[5]=oc>2?o2:0.0f;}
            else if(type==FROST_HLPF && oc<=3u){mn=6;mp[0]=oc>0?o0:80.0f;mp[1]=oc>1?o1:0.71f;mp[2]=18000.0f;mp[3]=0.71f;mp[4]=oc>2?o2:0.0f;mp[5]=mp[4];}
            else if(type==FROST_GAIN && oc<2u){float lin=oc>0?o0:1.0f,db=lin>0.0001f?store_db(lin):-24.0f;if(db<-24.0f)db=-24.0f;else if(db>24.0f)db=24.0f;mn=2;mp[0]=db;mp[1]=0.0f;}
            else if(type==FROST_BOOST){type=FROST_GAIN;mn=2;mp[0]=oc>0?o0:0.0f;mp[1]=oc>1?o1:0.0f;}
        }
        if(type==FROST_NAM || type==FROST_IR){
            if(i!=(type==FROST_NAM?nam_slot:ir_slot))type=FROST_EMPTY;
            else if(type==FROST_NAM && rec[2]<4u){mn=1;mp[0]=0.0f;store_was_fcm=1;}   /* its models are not captures: none, and off below */
        }else if(type!=FROST_EMPTY && !store_type_here(type)){type=FROST_EMPTY;++store_left_out;}
        const FrostControlEffect *d=type==FROST_EMPTY?0:frost_control_find(type);
        if(type!=FROST_EMPTY && !d)type=FROST_EMPTY;
        w[FROST_PW_TYPES+i]=type;w[FROST_PW_ORDER+i]=i<slots && rec[21+i]<FROST_SLOT_COUNT?rec[21+i]:i;
        w[FROST_PW_ENABLED+i]=type==FROST_EMPTY?0:s[1]&1u;w[FROST_PW_BYPASS+i]=s[2]>1u?0:s[2];
        if(type==FROST_NAM && rec[2]<4u)w[FROST_PW_ENABLED+i]=0;
        for(j=0;d && j<d->count && j<FROST_PARAMETERS;++j){
            if(mn){v.f=j<mn?mp[j]:d->dsp[j].initial;if(v.f!=v.f)v.f=d->dsp[j].initial;}
            else{v.u=j<s[3] && j<(store_rec_stride(rec)-4u)/4u?frost_wire_get32(s+4+4*j):0;
            if(j>=s[3] || j>=(store_rec_stride(rec)-4u)/4u || v.f!=v.f)v.f=d->dsp[j].initial;}
            if(v.f<d->dsp[j].minimum)v.f=d->dsp[j].minimum;else if(v.f>d->dsp[j].maximum)v.f=type==FROST_RV6 && j==3u?1.0f:d->dsp[j].maximum;
            if(j<3)w[FROST_PW_PARAMS+3*i+j]=v.u;else w[FROST_PW_IR+(FROST_PARAMETERS-3u)*i+(j-3)]=v.u;
        }
    }
    {   /* the order must be a permutation; otherwise fall back to slot order */
        unsigned m=0;for(i=0;i<FROST_SLOT_COUNT;++i)m|=1u<<w[FROST_PW_ORDER+i];
        if(m!=(1u<<FROST_SLOT_COUNT)-1u)for(i=0;i<FROST_SLOT_COUNT;++i)w[FROST_PW_ORDER+i]=i;
    }
    store_read_cabs(rec,w);
    return 1;
}
/* Compact body -> record in rec (name and IR references given). */
static void store_words_to_record(const uint32_t *w,const char *name,const uint16_t *ir_refs,uint8_t *rec)
{
    unsigned i,j;
    for(i=0;i<FROST_PST_BYTES;++i)rec[i]=0;
    rec[0]=0x46;rec[1]=0x50;rec[2]=FROST_PST_VERSION;rec[3]=FROST_PST_VERSION>=2u?FROST_SLOT_COUNT:0;
    for(i=0;i<16u && name[i];++i)rec[4+i]=(uint8_t)name[i];
    rec[20]=(uint8_t)w[2];for(i=0;i<FROST_SLOT_COUNT;++i)rec[21+i]=(uint8_t)w[FROST_PW_ORDER+i];
    for(i=0;i<FROST_SLOT_COUNT;++i){
        uint8_t *s=rec+32+store_rec_stride(rec)*i;unsigned type=w[FROST_PW_TYPES+i];const FrostControlEffect *d=type==FROST_EMPTY?0:frost_control_find(type);
        s[0]=(uint8_t)type;s[1]=(uint8_t)w[FROST_PW_ENABLED+i];s[2]=(uint8_t)w[FROST_PW_BYPASS+i];s[3]=(uint8_t)(d?(d->count<(store_rec_stride(rec)-4u)/4u?d->count:(store_rec_stride(rec)-4u)/4u):0);
        for(j=0;d && j<d->count && j<(store_rec_stride(rec)-4u)/4u;++j)frost_wire_put32(s+4+4*j,j<3?w[FROST_PW_PARAMS+3*i+j]:w[FROST_PW_IR+(FROST_PARAMETERS-3u)*i+(j-3)]);
    }
    for(i=0;i<2u;++i){rec[store_rec_refs(rec)+2*i]=(uint8_t)ir_refs[i];rec[store_rec_refs(rec)+1+2*i]=(uint8_t)(ir_refs[i]>>8);}
    frost_wire_put32(rec+FROST_PST_BYTES-4u,store_crc_ram(rec,FROST_PST_BYTES-4u));
}
#if FROST_SLOT_COUNT==9u
/* A compiled factory template keeps the FPST v3 header and each slot header
 * followed by its used floats. Expand it with built-in IR refs and a CRC. */
static inline void store_expand_factory_record(const uint8_t *src,uint8_t *rec)
{
    unsigned i,j,slot,size;
    for(i=0;i<32u;++i)rec[i]=*src++;
    for(slot=0;slot<9u;++slot){
        size=4u+4u*src[3];
        for(j=0;j<size;++j)rec[i++]=*src++;
        for(;j<44u;++j)rec[i++]=0;
    }
    for(j=0;j<4u;++j)rec[i++]=0xff;
    frost_wire_put32(rec+i,store_crc_ram(rec,i));
}
#endif
#if FROST_SLOT_COUNT>6u
/* Convert a stored record to this firmware's format, keeping name, IR refs and
 * CTL mask. src and dst may be the same buffer. */
static uint32_t store_convert_words[FROST_PRESET_COMPACT_WORDS];
static __attribute__((unused)) int store_convert_record(const uint8_t *src,uint8_t *dst)
{
    char name[17];uint16_t refs[2];unsigned k,slots=store_rec_slots(src),ctl;
    if((src[0]|src[1]<<8)!=0x5046u || (src[2]!=1u && src[2]!=2u && src[2]!=3u) || slots>FROST_SLOT_COUNT)return 0;
    if(!store_record_to_words(src,store_convert_words))return 0;
    ctl=store_rec_ctl(src);
    for(k=0;k<16u && src[4+k];++k)name[k]=(char)src[4+k];name[k]=0;
    store_write_cabs(store_convert_words,store_nam_cab,store_ir_cab,refs);
    store_words_to_record(store_convert_words,name,refs,dst);
    store_rec_set_ctl(dst,ctl);
    frost_wire_put32(dst+FROST_PST_BYTES-4u,store_crc_ram(dst,FROST_PST_BYTES-4u));
    return 1;
}
#endif
/* The automatic name of preset i: "PRESET NN" (NN = i+1). A save with no name and no stored name gets it; the
 * pedal's name editor offers it as AUTO. */
static void store_auto_name(unsigned i,char out[17])
{const char *p="PRESET ";unsigned k;for(k=0;p[k];++k)out[k]=p[k];out[k++]=(char)('0'+(i+1)/10%10);out[k++]=(char)('0'+(i+1)%10);out[k]=0;}
/* Rename stored preset i in place (the pedal's PRESETS -> NAME; the website renames the same 16 bytes): only the
 * name and the record's CRC change, written copy-on-write like a save. Main-loop code only. 1 = written; 0 = empty
 * slot, refused (just after a USB flash write) or failed (old copy intact). */
static int store_rename_preset(unsigned i,const char *label,uint32_t now)
{
    char name[8];uint32_t d;unsigned k;uint8_t *rec;
    if(i>=FROST_PRESETS || !store_preset(i))return 0;
    if(store_job.step)return 0;
    if(files_host_written && (uint32_t)(now-files_host_write_ms)<FROST_STORE_GUARD_MS)return 0;
    store_group_name(name,'p','s',FROST_PST_LETTER,i/FROST_PST_SLOTS);
    if(!(d=store_group(FROST_PST_FIRM,name,FROST_PST_SLOTS*FROST_PST_BYTES)))return 0;
    for(k=0;k<FROST_PST_SLOTS*FROST_PST_BYTES;++k)store_buf[k]=FROST_FILE_AT(d)[k];
    rec=store_buf+(i%FROST_PST_SLOTS)*FROST_PST_BYTES;
    for(k=0;k<FROST_PST_NAME;++k)rec[4+k]=0;
    for(k=0;k<FROST_PST_NAME && label[k];++k)rec[4+k]=(uint8_t)label[k];
    frost_wire_put32(rec+FROST_PST_BYTES-4u,store_crc_ram(rec,FROST_PST_BYTES-4u));
    return store_write_group(FROST_PST_FIRM,name,FROST_PST_SLOTS*FROST_PST_BYTES);
}
/* Save compact words as preset i. Keeps the stored name (or "PRESET NN") and
 * IR references. 1 = written; 0 = refused/failed (old copy intact). */
static uint16_t store_ir_refs[2]={0xffffu,0xffffu};
/* 32p: a name for the next save (website 7E 20); empty keeps the slot's name. */
static char store_save_label[17];
/* CTL participation by stable slot ID (record byte 27, or u16 at 30 in version 2); older records = 0. */
static unsigned store_ctl_mask;
static int store_save_preset(unsigned i,const uint32_t *w,uint32_t now)
{
    char name[8],label[17];uint16_t refs[2]={0xffffu,0xffffu};uint32_t d;unsigned k;
    if(i>=FROST_PRESETS || w[0]!=FROST_PRESET_VERSION_COMPACT)return 0;
    /* Presets of an older storage are regular Frost's to convert: it would take a group written here for the converted one. */
    if(FROST_PST_VERSION>=2u)for(k=0;k<6u;++k){store_group_name(name,'p','s','n',k);if(files_find(FROST_PST_FIRM,name))return 0;
        store_group_name(name,'p','s','t',k);if(files_find(FROST_PST_FIRM,name))return 0;}
    if(store_job.step)return 0;
    if(FROST_PST_VERSION<3u){unsigned slot;for(slot=0;slot<FROST_SLOT_COUNT;++slot){
        const FrostControlEffect *d=frost_control_find(w[FROST_PW_TYPES+slot]);if(d && d->count>8u)return 0;}}
    if(files_host_written && (uint32_t)(now-files_host_write_ms)<FROST_STORE_GUARD_MS)return 0;
    if(store_save_label[0]){for(k=0;k<17u;++k)label[k]=store_save_label[k];store_save_label[0]=0;}
    else store_preset_name(i,label);
    if(!label[0])store_auto_name(i,label);
    refs[0]=store_ir_refs[0];refs[1]=store_ir_refs[1];
    store_group_name(name,'p','s',FROST_PST_LETTER,i/FROST_PST_SLOTS);
    d=store_group(FROST_PST_FIRM,name,FROST_PST_SLOTS*FROST_PST_BYTES);
    for(k=0;k<FROST_PST_SLOTS*FROST_PST_BYTES;++k)store_buf[k]=d?FROST_FILE_AT(d)[k]:0;
    store_words_to_record(w,label,refs,store_buf+(i%FROST_PST_SLOTS)*FROST_PST_BYTES);
    {uint8_t *rec=store_buf+(i%FROST_PST_SLOTS)*FROST_PST_BYTES;
     store_rec_set_ctl(rec,store_ctl_mask);
     frost_wire_put32(rec+FROST_PST_BYTES-4u,store_crc_ram(rec,FROST_PST_BYTES-4u));}
    return store_write_group(FROST_PST_FIRM,name,FROST_PST_SLOTS*FROST_PST_BYTES);
}
/* IR records in ir-00..ir-20: the group and each record carry a CRC. */
static uint32_t store_ir_record(unsigned index,uint32_t *crc)
{
    char name[8]={'i','r','-',0,0,0,0,0};uint32_t d,a;unsigned g=index/3u;
    if(index>=FROST_IR_SLOTS)return 0;
    name[3]=(char)('0'+g/10);name[4]=(char)('0'+g%10);
    if(!(d=store_group(FROST_IR_FIRM,name,3u*FROST_IR_RECORD_BYTES)))return 0;
    a=d+(index%3u)*FROST_IR_RECORD_BYTES;
    if(files_crc(a,1044)!=files_word(a+1044))return 0;
    {union{uint32_t u;float f;} scale;scale.u=files_word(a+16u);if(!(scale.f>0.0f && scale.f<=8.0f/32767.0f))return 0;}   /* no converter writes another; also not a number */
    *crc=files_word(a+1044);return a;
}
#endif
