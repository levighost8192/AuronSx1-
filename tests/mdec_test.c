#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
uint64_t frames;
void mdec_reset(void); void mdec_write_word(uint32_t); uint32_t mdec_read_word(void);
static void push_hw(uint16_t*buf,int*n,uint16_t v){buf[(*n)++]=v;}
int main(){
  mdec_reset();
  /* tabela de escala ortonormal*65536: k=0 -> 0x5A82, k>0 -> 32768*cos */
  int16_t sc[64]; for(int k=0;k<8;k++)for(int n=0;n<8;n++){ double v=k==0?23170.0:32768.0*cos((2*n+1)*k*M_PI/16.0); sc[k*8+n]=(int16_t)lround(v); }
  mdec_write_word(0x60000000);
  for(int i=0;i<32;i++)mdec_write_word((uint16_t)sc[2*i]|((uint32_t)(uint16_t)sc[2*i+1]<<16));
  /* quant tudo 1 (luma+chroma) */
  mdec_write_word(0x40000001); for(int i=0;i<32;i++)mdec_write_word(0x01010101);
  /* macrobloco 24-bit unsigned: 6 blocos; Cr=Cb=0, Y=50 (DC=8*50=400) */
  uint16_t hw[64]; int n=0;
  for(int b=0;b<6;b++){ int dc=(b<2)?0:400; push_hw(hw,&n,(uint16_t)((1<<10)|(dc&0x3ff))); push_hw(hw,&n,0xFE00); }
  mdec_write_word(0x30000000|((n/2)&0xffff));
  for(int i=0;i<n;i+=2)mdec_write_word(hw[i]|((uint32_t)hw[i+1]<<16));
  uint32_t w0=mdec_read_word(),w1=mdec_read_word();
  printf("primeiros bytes: %02x %02x %02x %02x %02x %02x (esperado 50+128=178=0xb2 em R,G,B)\n",w0&255,(w0>>8)&255,(w0>>16)&255,w0>>24,w1&255,(w1>>8)&255);
  /* round-trip com AC: bloco Y aleatorio, DCT ortonormal direta, qt=1, qs=8 */
  srand(7); int maxerr=0;
  for(int trial=0;trial<20;trial++){
    mdec_reset();
    mdec_write_word(0x60000000); for(int i=0;i<32;i++)mdec_write_word((uint16_t)sc[2*i]|((uint32_t)(uint16_t)sc[2*i+1]<<16));
    mdec_write_word(0x40000001); for(int i=0;i<32;i++)mdec_write_word(0x01010101);
    int pix[64]; for(int i=0;i<64;i++)pix[i]=(rand()%101)-50;
    static const uint8_t zz[64]={0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
    double co[64]; for(int u=0;u<8;u++)for(int v=0;v<8;v++){ double s2=0; for(int x=0;x<8;x++)for(int y=0;y<8;y++)s2+=pix[x+y*8]*cos((2*x+1)*u*M_PI/16)*cos((2*y+1)*v*M_PI/16); double cu=u?0.5:sqrt(0.125),cv=v?0.5:sqrt(0.125); /* nota: cu*cv*... */ co[u+v*8]=s2*(u?0.5:sqrt(0.125))*(v?0.5:sqrt(0.125))*2.0/ (1.0) /2.0; }
    uint16_t hh[200]; int m2=0; for(int b=0;b<6;b++){
      if(b<2){ hh[m2++]=(1<<10)|0; hh[m2++]=0xFE00; continue; }
      int last=0; /* DC */ hh[m2++]=(uint16_t)((8<<10)|((int)lround(co[0])&0x3ff));
      int run=0; for(int k=1;k<64;k++){ int c=(int)lround(co[zz[k]]); if(c==0){run++;continue;} hh[m2++]=(uint16_t)((run<<10)|(c&0x3ff)); run=0; }
      hh[m2++]=0xFE00; (void)last; }
    mdec_write_word(0x30000000|((m2/2+1)&0xffff)); if(m2&1)hh[m2++]=0xFE00;
    for(int i=0;i<m2;i+=2)mdec_write_word(hh[i]|((uint32_t)hh[i+1]<<16));
    /* Y1 ocupa pixels (0..7,0..7) do macrobloco 16x16, 3 bytes/pixel */
    uint8_t out[768]; for(int i=0;i<192;i++){uint32_t w=mdec_read_word(); memcpy(out+i*4,&w,4);}
    for(int y=0;y<8;y++)for(int x=0;x<8;x++){ int got=out[(y*16+x)*3+1]-128; int e=abs(got-pix[x+y*8]); if(e>maxerr)maxerr=e; }
  }
  printf("erro maximo (Y1, round-trip DCT, 20 blocos): %d\n",maxerr);
  return 0; }
