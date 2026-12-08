/* benchmark + regressao da GPU: gera primitivas aleatorias (semente fixa) e grava VRAM; compara versoes do gpu.c */
#include "emu.h"
#include <stdio.h>
#include <time.h>
static uint64_t rs=88172645463325252ull; static uint32_t rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return (uint32_t)(rs>>11); }
static int ri(int a,int b){ return a+(int)(rnd()%(uint32_t)(b-a+1)); }
extern const uint16_t* gpu_vram_ptr(void);
static void xy(int x,int y){ gp0_write((uint32_t)(x&0x7ff)|((uint32_t)(y&0x7ff)<<16)); }
static void env(int mode){ /* texpage, janela de textura, area de desenho, offset, mascara */
  int tpx=ri(0,15),tpy=ri(0,1),semi=ri(0,3),depth=ri(0,2),dith=mode?ri(0,1):0;
  gp0_write(0xe1000000|tpx|(tpy<<4)|(semi<<5)|(depth<<7)|(dith<<9)|(mode==2?(ri(0,3)<<12):0));
  if(mode==2&&ri(0,3)==0)gp0_write(0xe2000000|ri(0,31)|(ri(0,31)<<5)|(ri(0,31)<<10)|(ri(0,31)<<15)); else gp0_write(0xe2000000);
  int x1=ri(0,60),y1=ri(0,40),x2=ri(300,1023>400?400:400),y2=ri(200,300);
  gp0_write(0xe3000000|x1|(y1<<10)); gp0_write(0xe4000000|x2|(y2<<10)); gp0_write(0xe5000000|(ri(-30,30)&0x7ff)|((ri(-30,30)&0x7ff)<<11));
  gp0_write(0xe6000000|(mode==2?ri(0,3):0)); }
int main(int argc,char**argv){
  int cls=atoi(argv[1]); int nprim=atoi(argv[2]); const char*out=argc>3?argv[3]:NULL; int maxsz=argc>4?atoi(argv[4]):40;
  { const char*e=getenv("HR"); if(e&&gpu_set_scale(atoi(e))){puts("sem memoria");return 1;} }
  gp1_write(0); /* textura aleatoria na VRAM (com texels 0 = transparentes) */
  gp0_write(0xa0000000); gp0_write(0); gp0_write((512<<16)|1024); for(int i=0;i<1024*512/2;i++){ uint32_t w=rnd(); if(rnd()%4==0)w&=0xffff0000; if(rnd()%4==0)w&=0x0000ffff; gp0_write(w); }
  gp0_write(0xe1000000); gp0_write(0xe3000000); gp0_write(0xe4000000|1023|(511<<10));
  struct timespec t0,t1; clock_gettime(CLOCK_MONOTONIC,&t0);
  env(cls==0?0:cls==1?1:2);
  for(int n=0;n<nprim;n++){
    if(n%64==0)env(cls==0?0:cls==1?1:2);
    int k=rnd()%100; int px=ri(-20,330),py=ri(-20,230);
    uint32_t col=(cls==0)?0xffffff:(rnd()&0xffffff);
    if(k<70){ /* poligono */
      int quad=rnd()%2, tex=(cls==0)?0:(rnd()%100<60), g=(cls==0)?0:rnd()%2, semi=(cls==0)?0:rnd()%2, raw=tex?rnd()%2:0;
      uint32_t op=0x20|raw|(semi<<1)|(tex<<2)|(quad<<3)|(g<<4); int nv=quad?4:3;
      gp0_write((op<<24)|col);
      for(int i=0;i<nv;i++){ if(i>0&&g)gp0_write(rnd()&0xffffff); xy(px+ri(-maxsz,maxsz),py+ri(-maxsz,maxsz));
        if(tex){ uint32_t uv=ri(0,255)|(ri(0,255)<<8); if(i==0)uv|=(uint32_t)((ri(0,63))|(ri(0,511)<<6))<<16; if(i==1)uv|=(uint32_t)(ri(0,15)|(ri(0,1)<<4)|(ri(0,3)<<5)|(ri(0,2)<<7))<<16; gp0_write(uv);} } }
    else if(k<88){ /* retangulo */
      int tex=(cls==0)?0:(rnd()%100<60), semi=(cls==0)?0:rnd()%2, raw=tex?rnd()%2:0, sz=rnd()%4; uint32_t op=0x60|raw|(semi<<1)|(tex<<2)|(sz<<3);
      gp0_write((op<<24)|col); xy(px,py); if(tex)gp0_write(ri(0,255)|(ri(0,255)<<8)|((uint32_t)(ri(0,63)|(ri(0,511)<<6))<<16));
      if(sz==0)gp0_write(ri(1,maxsz*2)|(ri(1,maxsz*2)<<16)); }
    else if(k<94){ int g=(cls==0)?0:rnd()%2; uint32_t op=0x40|((cls==0)?0:(rnd()%2)<<1)|(g<<4); gp0_write((op<<24)|col); xy(px,py); if(g)gp0_write(rnd()&0xffffff); xy(px+ri(-60,60),py+ri(-60,60)); }
    else if(k<97){ gp0_write(0x02000000|(rnd()&0xffffff)); gp0_write((uint32_t)(ri(0,300)&0x3f0)|((uint32_t)ri(0,200)<<16)); gp0_write(ri(1,100)|(ri(1,60)<<16)); }
    else { gp0_write(0x80000000); gp0_write(ri(0,300)|(ri(0,200)<<16)); gp0_write(ri(0,300)|(ri(0,200)<<16)); gp0_write(ri(1,120)|(ri(1,80)<<16)); }
  }
  if(getenv("HR")&&atoi(getenv("HR"))>2){ int hw_,hh_; gpu_hr_display(0,0,1024,512,&hw_,&hh_); }   /* inclui esvaziar a fila de threads */
  clock_gettime(CLOCK_MONOTONIC,&t1); double ms=(t1.tv_sec-t0.tv_sec)*1e3+(t1.tv_nsec-t0.tv_nsec)/1e6;
  printf("classe %d: %d primitivas em %.1f ms (%.2f us/prim)\n",cls,nprim,ms,ms*1000/nprim);
  if(getenv("HR")&&atoi(getenv("HR"))>2){ int s2=atoi(getenv("HR")),hw,hh; const uint16_t*H=gpu_hr_display(0,0,1024,512,&hw,&hh); const uint16_t*V=gpu_vram_ptr(); long diff=0,tot=0;
    for(int y=0;y<512;y+=1)for(int x=0;x<1024;x++){ int X0=(x*s2)>>1,X1=((x+1)*s2)>>1,Y0=(y*s2)>>1,Y1=((y+1)*s2)>>1; for(int Y=Y0;Y<Y1;Y++)for(int X=X0;X<X1;X++){ tot++; if(H[(size_t)Y*hw+X]!=V[y*1024+x])diff++; } }
    printf("  hr s2=%d: %ld de %ld pixels hr diferem da replicacao do nativo (%.2f%%)\n",s2,diff,tot,100.0*diff/tot); }
  { const char*hd=getenv("HRDUMP"); if(hd&&getenv("HR")&&atoi(getenv("HR"))>2){ int hw,hh; const uint16_t*H=gpu_hr_display(0,0,1024,512,&hw,&hh); FILE*f=fopen(hd,"wb"); if(f){ for(int y=0;y<(512*atoi(getenv("HR"))/2);y++)fwrite(H+(size_t)y*hw,2,(size_t)hw,f); fclose(f);} } }
  if(out){ FILE*f=fopen(out,"wb"); fwrite(gpu_vram_ptr(),2,1024*512,f); fclose(f); }
  return 0; }
