#include "emu.h"
#include <stdio.h>
#include <math.h>
static void xy(int x,int y){ gp0_write((uint32_t)(x&0x7ff)|((uint32_t)(y&0x7ff)<<16)); }
static void uv(int u,int v,uint32_t hi){ gp0_write((uint32_t)(u|(v<<8))|(hi<<16)); }
int main(int argc,char**argv){ int s2=atoi(argv[1]); const char*out=argv[2]; if(s2>2)gpu_set_scale(s2);
  gp1_write(0); gp1_write(0x03000000); gp1_write(0x08000001); gp1_write(0x05000000);
  gp0_write(0xa0000000); gp0_write(512); gp0_write((64<<16)|64);
  for(int y=0;y<64;y++)for(int x=0;x<64;x+=2){ uint32_t w=0; for(int k=0;k<2;k++){ int xx=x+k, chk=((xx>>3)+(y>>3))&1; int r=chk?30:6,g=(xx*31)/63,b=(y*31)/63; uint16_t p=r|(g<<5)|(b<<10); if(!p)p=1; w|=(uint32_t)p<<(16*k);} gp0_write(w);} 
  gp0_write(0xe1000000|8|(2<<7)); gp0_write(0xe3000000); gp0_write(0xe4000000|319|(239<<10)); gp0_write(0xe5000000);
  gp0_write(0x02102030); gp0_write(0); gp0_write((240<<16)|320);
  gp0_write(0x30ff0000); xy(20,20); gp0_write(0x00ff00); xy(140,40); gp0_write(0x0000ff); xy(60,120);   /* gouraud */
  gp0_write(0x20ffffff); xy(160,20); xy(300,60); xy(200,130);                                            /* chato */
  /* quad texturizado girado ~25 graus, centro (110,185) */
  { double a=0.43,cx=110,cy=190,h=42; int X[4],Y[4]; double px[4]={-1,1,-1,1},py[4]={-1,-1,1,1};
    for(int i=0;i<4;i++){ X[i]=(int)lround(cx+(px[i]*cos(a)-py[i]*sin(a))*h); Y[i]=(int)lround(cy+(px[i]*sin(a)+py[i]*cos(a))*h); }
    gp0_write(0x2c808080); xy(X[0],Y[0]); uv(0,0,0); xy(X[1],Y[1]); uv(63,0,0x108); xy(X[2],Y[2]); uv(0,63,0); xy(X[3],Y[3]); uv(63,63,0); }
  /* sprite 1:1 e linha */
  gp0_write(0x64808080); xy(210,150); uv(0,0,0); /* tamanho livre via palavra extra */ gp0_write(64|(64<<16));
  gp0_write(0x40ffff00); xy(160,225); xy(310,150);
  gp0_write(0x60ff8000); xy(15,150); gp0_write(30|(12<<16));                                             /* retangulo chato */
  int w=320,h=240; FILE*f=fopen(out,"wb"); const uint16_t*V=gpu_vram_ptr();
  if(s2>2){ int hw,hh; const uint16_t*H=gpu_hr_display(0,0,w+2,h+2,&hw,&hh); int W=(w*s2)>>1,Hh=(h*s2)>>1; fprintf(f,"P6\n%d %d\n255\n",W,Hh); for(int y=0;y<Hh;y++)for(int x=0;x<W;x++){ uint16_t p=H[(size_t)y*hw+x]; uint8_t c[3]={(p&31)<<3,((p>>5)&31)<<3,((p>>10)&31)<<3}; fwrite(c,1,3,f);} }
  else { fprintf(f,"P6\n%d %d\n255\n",w,h); for(int y=0;y<h;y++)for(int x=0;x<w;x++){ uint16_t p=V[y*1024+x]; uint8_t c[3]={(p&31)<<3,((p>>5)&31)<<3,((p>>10)&31)<<3}; fwrite(c,1,3,f);} }
  fclose(f); return 0; }
