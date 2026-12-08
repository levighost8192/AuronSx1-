#include "emu.h"
#include <stdio.h>
int main(int argc,char**argv){ FILE*f=fopen(argv[1],"rb"); int start=atoi(argv[2]),cnt=atoi(argv[3]),ch=atoi(argv[4]); FILE*o=fopen(argv[5],"wb");
  uint8_t s[2352]; int16_t pc[2]; static int16_t out[6000000*2]; long n=0; xa_reset();
  fseeko(f,(off_t)start*2352,SEEK_SET);
  for(int i=0;i<cnt;i++){ fread(s,1,2352,f); if(s[15]!=2||!(s[18]&4)||s[16]!=1||s[17]!=ch)continue; xa_decode_sector(s);
    while(xa_pop(&pc[0],&pc[1])){ out[n*2]=pc[0]; out[n*2+1]=pc[1]; n++; } }
  uint32_t dl=n*4; uint8_t h[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,'d','a','t','a'};
  uint32_t rl=dl+36; memcpy(h+4,&rl,4); memcpy(h+40,&dl,4); fwrite(h,1,44,o); fwrite(out,4,n,o); fclose(o);
  /* estatistica: amplitude de pico, RMS, e razao de energia da 1a diferenca (ruido/"chiado" => alta) */
  double e=0,d=0; int pk=0; for(long i=0;i<n;i++){ int a=out[i*2]; e+=(double)a*a; if(i){int dd=a-out[(i-1)*2]; d+=(double)dd*dd;} if(abs(a)>pk)pk=abs(a);} 
  printf("amostras=%ld pico=%d rms=%.0f diff_ratio=%.3f\n",n,pk,n?__builtin_sqrt(e/n):0,e?d/e:0); return 0; }
