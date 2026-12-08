#include "psx.h"
#include <stdio.h>
#include <stdlib.h>
void gp0_write(uint32_t); void gp1_write(uint32_t);
static uint32_t rs=12345; static uint32_t rnd(void){ rs=rs*1664525u+1013904223u; return rs>>8; }
int main(int argc,char**argv){ if(psx_init(argv[1]))return 1; psx_set_max_dim(4096);
  gp1_write(0); gp0_write(0xa0000000); gp0_write(0); gp0_write((512<<16)|1024); for(int i=0;i<1024*512/2;i++)gp0_write(rnd()|(rnd()<<16));   /* so upload: tudo stale */
  gp1_write(0x03000000); gp1_write(0x08000001); gp1_write(0x05000000);   /* 320x240 em (0,0), 15 bpp */
  int w,h; static uint32_t o1[1024*512]; psx_frame_rgba(o1,1024,512,&w,&h); printf("nativo: %dx%d\n",w,h);
  int ok=1; int lst[]={4,6,9,12,18};
  for(int k=0;k<5;k++){ int s2=lst[k]; psx_set_scale(s2); uint32_t cap=psx_frame_cap(); uint32_t*o=malloc((size_t)cap*4); int ow,oh; psx_frame_rgba_ex(o,cap,&ow,&oh);
    /* conteudo so de upload: a saida hr deve ser a replicacao exata (bloco por pixel nativo) */
    long bad=0; for(int Y=0;Y<oh;Y++)for(int X=0;X<ow;X++){ int x=0,y=0; while((((x+1)*s2)>>1)<=X)x++; while((((y+1)*s2)>>1)<=Y)y++;   /* bloco exato do pixel nativo */
        if(o[(size_t)Y*ow+X]!=o1[y*w+x])bad++; }
    printf("s2=%2d (%.1fx): saida %dx%d (cap %u px) pixels fora da replicacao=%ld\n",s2,s2/2.0,ow,oh,cap,bad); if(bad)ok=0; free(o); }
  /* video 24 bpp e tela desligada saem nativos */
  psx_set_scale(9); gp1_write(0x08000011); { uint32_t*o=malloc((size_t)psx_frame_cap()*4); int ow,oh; psx_frame_rgba_ex(o,psx_frame_cap(),&ow,&oh); printf("24bpp com escala 4,5x: %dx%d (nativo)\n",ow,oh); free(o); }
  /* 640x480 entrelacado em 4K: tem que reduzir passo para caber */
  psx_set_scale(18); gp1_write(0x08000027); gp1_write(0x07000000|(0x10)|((0x10+240)<<10)); { uint32_t cap=psx_frame_cap(); uint32_t*o=malloc((size_t)cap*4); int ow,oh; psx_frame_rgba_ex(o,cap,&ow,&oh); printf("640x480 entrelacado em 9x: %dx%d (<= %u px)\n",ow,oh,cap); free(o);} 
  puts(ok?"OK":"FALHOU"); return !ok; }
