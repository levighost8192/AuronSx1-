/* v20/v21: o pulo de conversao (psx_frame_rgba_ex devolve 1 = "imagem igual") nunca pode mostrar um quadro velho.
   Gera comandos GP0/GP1 aleatorios (preenchimento, retangulos, triangulos, copias VRAM->VRAM, envio de imagem em pedacos que atravessam
   quadros, troca de area/modo de exibicao, 24 bpp, ligar/desligar) e, a cada "quadro", compara o que o app mostraria
   (ultimo quadro convertido) com uma conversao forcada. uso: framedirty_test escala_s2 passos semente */
#include "psx.h"
#include "emu.h"
#include <stdio.h>
static uint64_t rs=88172645463325252ull; static uint32_t rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return (uint32_t)(rs>>11); }
static int ri(int a,int b){ return a+(int)(rnd()%(uint32_t)(b-a+1)); }
static uint32_t XY(int x,int y){ return (uint32_t)(x&0x7ff)|((uint32_t)(y&0x7ff)<<16); }
int main(int argc,char**argv){
  int s2=atoi(argv[1]), steps=atoi(argv[2]); if(argc>3)rs^=(uint64_t)atoi(argv[3])*0x9e3779b97f4a7c15ull;
  psx_set_max_dim(getenv("MAXDIM")?atoi(getenv("MAXDIM")):4096); uint64_t hh=1469598103934665603ull; if(s2>2&&psx_set_scale(s2)){ puts("sem memoria"); return 1; }
  uint32_t cap=psx_frame_cap(); uint32_t*shown=malloc((size_t)cap*4),*ref=malloc((size_t)cap*4); int sw=0,sh=0,skipped=0,bad=0,conv=0;
  gp1_write(0); gp0_write(0xe3000000); gp0_write(0xe4000000|1023|(511<<10)); gp0_write(0xe5000000);
  int pend=0, px=0,py=0,pw=0,ph=0, sent=0;     /* envio de imagem em andamento */
  for(int i=0;i<steps;i++){
    for(int k=ri(0,6);k>0;k--){
      int c=ri(0,99);
      if(pend){ int n=ri(1,12); while(n-->0&&sent<pend){ gp0_write(rnd()); sent++; } if(sent>=pend)pend=0; continue; }
      if(c<18){ gp0_write(0x02000000|(rnd()&0xffffff)); gp0_write(XY(ri(0,12)*64,ri(0,7)*64)); gp0_write(XY(ri(1,16)*16,ri(1,200))); }
      else if(c<36){ gp0_write(0x60000000|(rnd()&0xffffff)|((rnd()%4)<<27)&0x18000000); gp0_write(XY(ri(0,1000),ri(0,500))); if(((rnd()>>3)&3)==0) gp0_write(XY(ri(1,64),ri(1,64))); }
      else if(c<60){ int x=ri(0,900),y=ri(0,440); int tex=rnd()%2; gp0_write(0x20000000|(tex?4:0)|(rnd()&0xffffff)); for(int v=0;v<3;v++){ gp0_write(XY(x+ri(0,100),y+ri(0,60))); if(tex)gp0_write(rnd()&0xffffff); } }
      else if(c<72){ gp0_write(0x80000000); gp0_write(XY(ri(0,900),ri(0,400))); gp0_write(XY(ri(0,900),ri(0,400))); gp0_write(XY(ri(1,100),ri(1,100))); }
      else if(c<82){ px=ri(0,500);py=ri(0,300);pw=ri(8,40);ph=ri(8,40); gp0_write(0xa0000000); gp0_write(XY(px,py)); gp0_write(XY(pw,ph)); pend=(pw*ph+1)/2; sent=0; }
      else if(c<86){ gp0_write(0xe3000000|ri(0,50)|(ri(0,50)<<10)); gp0_write(0xe4000000|ri(300,1023)|(ri(200,511)<<10)); }
      else if(c<88){ gp0_write(0xe5000000|(ri(-20,20)&0x7ff)|((ri(-20,20)&0x7ff)<<11)); }
      else if(c<92){ gp1_write(0x05000000|ri(0,3)*320|(ri(0,1)*240<<10)); }
      else if(c<94){ int m=rnd()%4; int hr=ri(0,3); gp1_write(0x08000000|hr|(rnd()%2?4:0)|((rnd()%2)<<2)*0|(m==3?0x10:0)); }
      else if(c<95){ gp1_write(0x03000000|(rnd()%2)); }
      else if(c<97){ gp1_write(0x07000000|(ri(0,40))|((0x100+ri(0,20)*8)<<10)); }
    }
    int w,h; int same=psx_frame_rgba_ex(shown,cap,&w,&h); if(!same){ sw=w; sh=h; conv++; } else skipped++;
    int rw,rh; psx_frame_invalidate(); psx_frame_rgba_ex(ref,cap,&rw,&rh);
    { const uint8_t*b=(const uint8_t*)ref; size_t n=(size_t)rw*rh*4; for(size_t q=0;q<n;q+=61){ hh^=b[q]; hh*=1099511628211ull; } hh^=rw*65537+rh; hh*=1099511628211ull; }
    if(i==0){ memcpy(shown,ref,(size_t)rw*rh*4); sw=rw; sh=rh; }
    if(sw!=rw||sh!=rh||memcmp(shown,ref,(size_t)rw*rh*4)){ bad++; if(bad<5)printf("DIVERGE no passo %d: mostrado %dx%d, correto %dx%d same=%d\n",i,sw,sh,rw,rh,same); memcpy(shown,ref,(size_t)rw*rh*4); sw=rw; sh=rh; }
  }
  printf("escala s2=%d: %d passos, %d conversoes, %d puladas, %d divergencias, hash %016llx\n",s2,steps,conv,skipped,bad,(unsigned long long)hh); return bad?1:0; }
