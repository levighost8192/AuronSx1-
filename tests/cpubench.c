/* cpubench: mede so a CPU+barramento (instrucoes/s). uso: cpubench bios.bin quadros  (PS1_HR_THREADS ignorado: escala nativa) */
#include "psx.h"
#include "emu.h"
#include <time.h>
CPU* psx_cpu(void);
static double now_s(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(int argc,char**argv){ if(psx_init(argv[1]))return 2; int n=atoi(argv[2]); double t0=now_s(); for(int i=0;i<n;i++)psx_run_frame(); double t=now_s()-t0; CPU*c=psx_cpu();
  printf("%d quadros em %.3fs; insns=%llu = %.1f Minsn/s; %.2f ms/quadro\n",n,t,(unsigned long long)c->insns,c->insns/t/1e6,t*1e3/n); return 0; }
