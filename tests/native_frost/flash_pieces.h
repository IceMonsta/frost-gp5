/* The flash driver's background calls over host.c's simulated files: an operation takes several pieces, and until its last
 * one the sector it changes reads as garbage. A power cut after fp_cut pieces leaves the operation half done. */
#include <string.h>
static unsigned fp_slow=1,fp_left,fp_at,fp_n,fp_program,fp_pieces,fp_cut,fp_dead,fp_seed=1,fp_erases;
static uint8_t fp_new[256],fp_old[4096];
static unsigned fp_random(void){fp_seed=fp_seed*1103515245u+12345u;return fp_seed>>16;}
static void fp_end(int cut)
{unsigned i,s=fp_at&~4095u;memcpy(host_files+s,fp_old,4096);
 if(fp_program)for(i=0;i<fp_n;++i)host_files[fp_at+i]&=(uint8_t)(fp_new[i]|(cut?fp_random():0));
 else for(i=0;i<4096u;++i)host_files[s+i]=cut?(uint8_t)(host_files[s+i]|fp_random()):0xff;
 fp_left=0;++host_flash_ops;}
int gp5_flash_service(uint32_t budget)
{(void)budget;if(fp_dead || !fp_left)return 0;
 if(++fp_pieces==fp_cut){fp_end(1);fp_dead=1;return 0;}
 if(--fp_left)return 1;fp_end(0);return 0;}
static int fp_begin(uint32_t a,const uint32_t *w,unsigned n,unsigned pieces)
{unsigned i;while(gp5_flash_service(1)){}if(a<0x13f000u || a>=0x160000u || n>0x160000u-a)return -1;if(fp_dead)return 0;
 fp_at=a-0x13f000u;fp_n=n;fp_program=w!=0;fp_left=pieces*fp_slow;if(w)memcpy(fp_new,w,n);
 memcpy(fp_old,host_files+(fp_at&~4095u),4096);for(i=0;i<4096u;++i)host_files[(fp_at&~4095u)+i]=(uint8_t)fp_random();return gp5_flash_service(1);}
int gp5_flash_erase_begin(uint32_t a,uint32_t budget){(void)budget;++fp_erases;return a&4095u?-1:fp_begin(a,0,4096,5);}
int gp5_flash_program_begin(uint32_t a,const uint32_t *w,unsigned n,uint32_t budget)
{(void)budget;return !n || (n|a)&3u || (a&255u)+n>256u?-1:fp_begin(a,w,n,3);}
