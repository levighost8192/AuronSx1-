/* cpueq_test: roda a BIOS (e opcionalmente um disco) com o interpretador simples (REF=1) ou com o de blocos (REF=0) e imprime um hash do estado
   (RAM, registradores, COP0, ciclos, instrucoes, VRAM) a cada N quadros. As duas saidas devem ser IDENTICAS.
   uso: REF=0|1 cpueq_test bios.bin quadros [a_cada] [disco] */
#include "psx.h"
#include "emu.h"
CPU* psx_cpu(void); const uint16_t* gpu_vram_ptr(void);
static uint64_t h64(uint64_t h,const void*p,size_t n){ const uint8_t*b=p; for(size_t i=0;i<n;i++){ h^=b[i]; h*=1099511628211ull; } return h; }
int main(int argc,char**argv){
  if(psx_init(argv[1]))return 2; int n=atoi(argv[2]), ev=argc>3?atoi(argv[3]):100;
  if(argc>4&&psx_load_disc(argv[4])){ fprintf(stderr,"disco invalido\n"); return 3; }
  if(getenv("FASTBOOT")){ psx_set_fastboot(1); psx_reset(); }
  cpu_set_ref(getenv("REF")&&atoi(getenv("REF")));
  for(int i=0;i<n;i++){ psx_set_pad(0xffff); psx_run_frame();
    if(i%ev==ev-1||i==n-1){ CPU*c=psx_cpu(); uint64_t h=1469598103934665603ull;
      h=h64(h,c->ram,0x200000); h=h64(h,c->scratch,0x400); h=h64(h,c->r,32*4); h=h64(h,&c->hi,4); h=h64(h,&c->lo,4); h=h64(h,&c->pc,4); h=h64(h,&c->npc,4); h=h64(h,c->cop0,32*4);
      h=h64(h,&c->ld_reg,4); if(c->ld_reg)h=h64(h,&c->ld_val,4); h=h64(h,&c->istat,4); h=h64(h,&c->imask,4); h=h64(h,gpu_vram_ptr(),1024*512*2);
      printf("f%05d pc=%08x cyc=%llu insns=%llu h=%016llx\n",i+1,c->pc,(unsigned long long)c->cycles,(unsigned long long)c->insns,(unsigned long long)h); } }
  return 0; }
