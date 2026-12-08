/* regressao por recurso do espelho: so poligonos com UMA combinacao fixa de recursos (semente fixa); grava o espelho para comparar versoes.
   uso: HR=6 ./hrfeat tex gouraud raw semi dither depth(0-2) semimode(0-3) mask(0-3) saida.bin [nprim] */
#include "emu.h"
#include <stdio.h>
#include <time.h>
static uint64_t rs=88172645463325252ull; static uint32_t rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return (uint32_t)(rs>>11); }
static int ri(int a,int b){ return a+(int)(rnd()%(uint32_t)(b-a+1)); }
static void xy(int x,int y){ gp0_write((uint32_t)(x&0x7ff)|((uint32_t)(y&0x7ff)<<16)); }
int main(int argc,char**argv){
  int tex=atoi(argv[1]),g=atoi(argv[2]),raw=atoi(argv[3]),semi=atoi(argv[4]),dith=atoi(argv[5]),depth=atoi(argv[6]),smode=atoi(argv[7]),mask=atoi(argv[8]); const char*out=argv[9]; int N=argc>10?atoi(argv[10]):3000;
  int s2=atoi(getenv("HR")?getenv("HR"):"2"); if(s2>2)gpu_set_scale(s2);
  gp1_write(0);
  /* textura suave (gradientes + um pouco de ruido) com texels 0 transparentes ocasionais; CLUT idem */
  gp0_write(0xa0000000); gp0_write(0); gp0_write((512<<16)|1024);
  for(int y=0;y<512;y++)for(int x=0;x<1024;x+=2){ uint32_t w=0; for(int k=0;k<2;k++){ int xx=x+k; uint16_t p=(uint16_t)((((xx>>3)&31))|((((y>>3)+(xx>>5))&31)<<5)|(((xx+y)>>4&31)<<10)); if(rnd()%13==0)p=0; if(rnd()%9==0)p|=0x8000; w|=(uint32_t)p<<(16*k);} gp0_write(w); }
  gp0_write(0xe1000000); gp0_write(0xe3000000); gp0_write(0xe4000000|1023|(511<<10)); gp0_write(0xe5000000);
  /* fundo colorido para a semitransparencia/mascara terem o que ler */
  for(int i=0;i<40;i++){ gp0_write(0x60000000|(rnd()&0xffffff)); xy(ri(0,300),ri(0,200)); gp0_write(ri(20,120)|(ri(20,100)<<16)); }
  gp0_write(0xe6000000|mask);
  struct timespec t0,t1; clock_gettime(CLOCK_MONOTONIC,&t0);
  for(int n=0;n<N;n++){
    if(n%32==0){ gp0_write(0xe1000000|ri(0,15)|(ri(0,1)<<4)|(smode<<5)|(depth<<7)|(dith<<9)); }
    int px=ri(0,320),py=ri(0,230),quad=rnd()%2; uint32_t op=0x20|raw|(semi<<1)|(tex<<2)|(quad<<3)|(g<<4);
    gp0_write((op<<24)|(rnd()&0xffffff)); int nv=quad?4:3;
    for(int i=0;i<nv;i++){ if(i>0&&g)gp0_write(rnd()&0xffffff); xy(px+ri(-30,30),py+ri(-30,30));
      if(tex){ uint32_t uv=ri(0,255)|(ri(0,255)<<8); if(i==0)uv|=(uint32_t)((ri(0,15)|(ri(0,511)<<6)))<<16; if(i==1)uv|=(uint32_t)(ri(0,15)|(ri(0,1)<<4)|(smode<<5)|(depth<<7))<<16; gp0_write(uv);} } }
  { int hw,hh; if(s2>2)gpu_hr_display(0,0,1024,512,&hw,&hh); }
  clock_gettime(CLOCK_MONOTONIC,&t1); double ms=(t1.tv_sec-t0.tv_sec)*1e3+(t1.tv_nsec-t0.tv_nsec)/1e6;
  if(s2>2){ int hw,hh; const uint16_t*H=gpu_hr_display(0,0,1024,512,&hw,&hh); FILE*f=fopen(out,"wb"); for(int y=0;y<(512*s2/2);y++)fwrite(H+(size_t)y*hw,2,(size_t)hw,f); fclose(f); }
  printf("%.1f ms\n",ms); return 0; }
