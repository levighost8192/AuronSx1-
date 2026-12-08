/* conversao RGB555 (PS1) -> RGBA8888, compartilhada por psx.c (quadro nativo) e gpu.c (conversao paralela do espelho em alta resolucao) */
#ifndef PS1_CONV_H
#define PS1_CONV_H
#include <stdint.h>
#include <string.h>
static uint32_t lut15[32768]; static int lut_ok=0;
typedef uint32_t cv8u __attribute__((vector_size(32))); typedef uint16_t cv8h __attribute__((vector_size(16)));
/* RGB555 -> RGBA8888 (o bit de mascara e ignorado): canal de 5 bits c vira (c<<3)|(c>>2), igual a lut15. 8 pixels por iteracao, sem tabela. */
static void conv15(uint32_t*o,const uint16_t*p,int n){
  int i=0;
  for(;i+8<=n;i+=8){ cv8h h; memcpy(&h,p+i,16); cv8u v=__builtin_convertvector(h,cv8u);
    cv8u r=v&31u, g=(v>>5)&31u, b=(v>>10)&31u;
    r=(r<<3)|(r>>2); g=(g<<3)|(g>>2); b=(b<<3)|(b>>2);
    cv8u px=(b<<16)|(g<<8)|r|0xff000000u; memcpy(o+i,&px,32); }
  for(;i<n;i++){ uint32_t v=p[i]&0x7fff, r=v&31, g=(v>>5)&31, b=(v>>10)&31; r=(r<<3)|(r>>2); g=(g<<3)|(g>>2); b=(b<<3)|(b>>2); o[i]=0xff000000u|(b<<16)|(g<<8)|r; } }
static void lut_init(void){ if(lut_ok)return; for(int p=0;p<32768;p++){ uint32_t r=(p&31)<<3,g=((p>>5)&31)<<3,b=((p>>10)&31)<<3; r|=r>>5;g|=g>>5;b|=b>>5; lut15[p]=0xff000000u|(b<<16)|(g<<8)|r; } lut_ok=1; }
#endif
