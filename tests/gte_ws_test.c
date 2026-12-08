/* Widescreen Rendering no GTE (emu/gte.c): RTPS/RTPT.
   Uso: gcc -O1 -w -I emu tests/gte_ws_test.c emu/gte.c -o gtews && ./gtews          (verifica + imprime o hash do resultado SEM widescreen)
   O hash "off" tem de ser igual ao do gte.c da versao anterior (compile o mesmo teste com o gte.c antigo: gte_set_widescreen nao existe la, use -DOLD_GTE). */
#include "emu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef OLD_GTE
void gte_set_widescreen(int s){(void)s;} int gte_get_widescreen(void){ return 65536; }
#endif
static uint64_t rs=0x123456789abcdefull; static uint32_t rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return (uint32_t)(rs>>16); }
static int fails=0,checks=0;
#define CHECK(c,...) do{ checks++; if(!(c)){ fails++; if(fails<12){ printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } }while(0)
static CPU C;
static void setup(int mode){
  for(int i=0;i<32;i++){ C.gted[i]=0; C.gtec[i]=0; }
  /* RT: perto da identidade com ruido; TR; OFX/OFY no centro; H; vetores */
  int16_t m[9]; for(int i=0;i<9;i++)m[i]=(i%4==0?0x1000:0)+(int)(rnd()%513)-256; if(mode==1){ for(int i=0;i<9;i++)m[i]=(int16_t)(rnd()); }
  C.gtec[0]=(uint16_t)m[0]|((uint32_t)(uint16_t)m[1]<<16); C.gtec[1]=(uint16_t)m[2]|((uint32_t)(uint16_t)m[3]<<16); C.gtec[2]=(uint16_t)m[4]|((uint32_t)(uint16_t)m[5]<<16); C.gtec[3]=(uint16_t)m[6]|((uint32_t)(uint16_t)m[7]<<16); C.gtec[4]=(uint16_t)m[8];
  C.gtec[5]=(int32_t)(rnd()%2001)-1000; C.gtec[6]=(int32_t)(rnd()%2001)-1000; C.gtec[7]=(int32_t)(rnd()%4001)+500;
  C.gtec[24]=(160<<16)+(int32_t)(rnd()%65536); C.gtec[25]=(120<<16); C.gtec[26]=(uint16_t)(200+rnd()%700); C.gtec[27]=(int16_t)(rnd()); C.gtec[28]=(int32_t)rnd();
  for(int v=0;v<3;v++){ int x=(int)(rnd()%4001)-2000,y=(int)(rnd()%3001)-1500,z=(int)(rnd()%8000)-500; if(mode==1){x=(int16_t)rnd();y=(int16_t)rnd();z=(int16_t)rnd();} C.gted[v*2]=(uint16_t)x|((uint32_t)(uint16_t)y<<16); C.gted[v*2+1]=(uint16_t)z; }
}
static uint64_t hsh(uint64_t h,uint32_t v){ h^=v; h*=0x100000001b3ull; return h; }
int main(void){
  uint64_t hoff=0xcbf29ce484222325ull; int nsat=0,nscaled=0;
  for(int it=0;it<40000;it++){
    int mode=it%5==0; setup(mode); CPU base=C; uint32_t cmd=(it&1)?0x4A180030u:0x4A180001u;   /* RTPT / RTPS, sf=1 */
    gte_set_widescreen(65536); gte_cmd(&C,cmd); CPU off=C; uint32_t foff=C.gtec[31];
    for(int i=0;i<32;i++){ hoff=hsh(hoff,off.gted[i]); hoff=hsh(hoff,off.gtec[i]); }
    C=base; gte_set_widescreen(49152); gte_cmd(&C,cmd); CPU on=C; gte_set_widescreen(65536);
    #ifndef OLD_GTE
    CHECK(on.gtec[31]==foff,"FLAG mudou com widescreen (%08x -> %08x)",foff,on.gtec[31]);
    for(int i=0;i<32;i++){ if(i>=12&&i<=14) continue; CHECK(on.gted[i]==off.gted[i],"reg de dados %d mudou: %08x -> %08x",i,off.gted[i],on.gted[i]); }
    for(int i=0;i<32;i++) if(i!=31) CHECK(on.gtec[i]==off.gtec[i],"reg de controle %d mudou",i);
    /* Y e as posicoes mais antigas da fila SXY nao mudam; o X do ultimo vertice (e dos demais da RTPT) muda so como o esperado */
    int nv=(cmd&0x3f)==0x30?3:1; int ofx=(int32_t)base.gtec[24];
    for(int k=0;k<nv;k++){ int idx=14-(nv-1-k);   /* SXY2 = ultimo; RTPT empurra 3 */
      int16_t xo=(int16_t)(off.gted[idx]&0xffff), xw=(int16_t)(on.gted[idx]&0xffff), yo=(int16_t)(off.gted[idx]>>16), yw=(int16_t)(on.gted[idx]>>16);
      CHECK(yo==yw,"Y mudou (%d -> %d)",yo,yw);
      int satp=(xo==0x3ff||xo==-0x400); if(satp)nsat++; else { nscaled++; double exp=ofx/65536.0+0.75*((xo)-ofx/65536.0); int e=(int)(exp<0?exp-0.5:exp+0.5); if(e>0x3ff)e=0x3ff; if(e<-0x400)e=-0x400;
        CHECK(xw>=e-2&&xw<=e+2,"X escalado fora do esperado: off=%d on=%d esperado~%d (OFX=%.2f)",xo,xw,e,ofx/65536.0); }
      CHECK(xw>=-0x400&&xw<=0x3ff,"X fora de -0x400..0x3ff: %d",xw); }
    #endif
  }
  /* o fator e limitado a 0.5..1.0 */
  #ifndef OLD_GTE
  gte_set_widescreen(1); CHECK(gte_get_widescreen()==32768,"piso do fator"); gte_set_widescreen(99999); CHECK(gte_get_widescreen()==65536,"teto do fator"); gte_set_widescreen(65536);
  #endif
  printf("hash(sem widescreen)=%016llx  (nao-saturados escalados: %d, saturados: %d)\n",(unsigned long long)hoff,nscaled,nsat);
  printf("%s: %d verificacoes, %d falhas\n",fails?"FALHOU":"gte_ws: tudo OK",checks,fails); return fails?1:0; }
