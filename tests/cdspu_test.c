/* teste de integracao sem BIOS: CD (XA) -> xa.c -> SPU -> audio, dirigindo o controlador como um jogo faria */
#include "emu.h"
#include <stdio.h>
#include <math.h>
uint64_t frames=0; uint16_t g_pad=0xffff;
void irq_raise(CPU*c,int bit){ c->istat|=1u<<bit; }
void spu_reset(void); void cd_reset(void); void cpu_inval_ram(uint32_t o,uint32_t n){(void)o;(void)n;}
static CPU C; static int last_flag_read(void){ return cd_rd(&C,0x1f801803)&7; }
static void ack(void){ cd_wr(&C,0x1f801800,1); cd_wr(&C,0x1f801803,0x1f); cd_wr(&C,0x1f801800,0); }
static void tick_for(uint64_t cyc){ uint64_t end=C.cycles+cyc; while(C.cycles<end){ C.cycles+=2000; cd_tick(&C); cd_wr(&C,0x1f801800,1); int f=cd_rd(&C,0x1f801803)&7; cd_wr(&C,0x1f801800,0); if(f){ if(f==1){ /* dado: engole */ } ack(); } } }
static void cmd(int c,int n,int*p){ cd_wr(&C,0x1f801800,0); for(int i=0;i<n;i++)cd_wr(&C,0x1f801802,p[i]); cd_wr(&C,0x1f801801,c); tick_for(600000); }
int main(int argc,char**argv){
  C.ram=calloc(1,0x200000); cd_reset(); spu_reset();
  if(cd_open_disc(argv[1])){ puts("disco nao abriu"); return 1; }
  int start=atoi(argv[2]), chn=atoi(argv[3]), nframes=atoi(argv[4]); FILE*o=fopen(argv[5],"wb");
  /* SPU: ligado + CD audio, volumes */
  spu_write(0x1f801daa,0xc001,2); spu_write(0x1f801d80,0x3fff,2); spu_write(0x1f801d82,0x3fff,2); spu_write(0x1f801db0,0x7fff,2); spu_write(0x1f801db2,0x7fff,2);
  int m=0xC8; cmd(0x0e,1,&m); int fl[2]={1,chn}; cmd(0x0d,2,fl);
  int l=start+150; int ms[3]={((l/4500)/10)<<4|((l/4500)%10), (((l/75)%60)/10)<<4|(((l/75)%60)%10), ((l%75)/10)<<4|((l%75)%10)}; cmd(0x02,3,ms);
  cmd(0x06,0,NULL);
  static int16_t buf[735*2]; static int16_t all[3000*735*2]; long n=0; int gaps=0; double fr_rms[3000]; 
  for(int f=0;f<nframes;f++){
    tick_for(564480-0); spu_run_frame(); frames++;
    int got=0; /* drena como o audio thread faria: 735 por quadro */
    uint32_t dummy=0; (void)dummy; got=spu_audio_read(buf,735);
    double e=0; for(int i=0;i<735*2;i++)e+=(double)buf[i]*buf[i]; fr_rms[f]=sqrt(e/(735*2)); memcpy(all+n*2,buf,735*4); n+=735; }
  int silent=0; for(int f=60;f<nframes;f++) if(fr_rms[f]<1.0) silent++;
  printf("quadros=%d  quadros silenciosos (apos o 60o)=%d\n",nframes,silent);
  for(int f=0;f<nframes;f+=nframes/12) printf(" q%03d rms=%.0f\n",f,fr_rms[f]);
  uint32_t dl=n*4; uint8_t h[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,'d','a','t','a'};
  uint32_t rl=dl+36; memcpy(h+4,&rl,4); memcpy(h+40,&dl,4); fwrite(h,1,44,o); fwrite(all,4,n,o); fclose(o); return 0; }
