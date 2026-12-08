/* v20: sequencias de comandos do CD como os jogos fazem (Pause -> ReadN sem SetLoc, SetLoc -> Seek -> ReadN, ReadN repetido, Seek durante leitura).
   Disco sintetico ISO 2048: o primeiro word de cada setor e o proprio LBA. Verifica QUAL setor chega a cada INT1. */
#include "emu.h"
#include <stdio.h>
uint64_t frames=0; uint16_t g_pad=0xffff;
void irq_raise(CPU*c,int bit){ c->istat|=1u<<bit; }
void spu_reset(void); void cd_reset(void); void cpu_inval_ram(uint32_t o,uint32_t n){(void)o;(void)n;}   /* v26: spu.c invalida o cache de blocos; aqui nao ha CPU */
static CPU C; static int fails=0;
#define CHECK(c,...) do{ if(!(c)){ printf("FALHOU: " __VA_ARGS__); printf("\n"); fails++; } }while(0)
static void st(int idx){ cd_wr(&C,0x1f801800,idx); }
static int getflag(void){ st(1); int f=cd_rd(&C,0x1f801803)&7; st(0); return f; }
static void ack(void){ st(1); cd_wr(&C,0x1f801803,0x1f); st(0); }
static void run(uint64_t cyc){ uint64_t e=C.cycles+cyc; while(C.cycles<e){ C.cycles+=1000; cd_tick(&C); } }
static int lastint; static uint8_t rsp[16]; static int nrsp;
static void drain(void){ nrsp=0; st(1); while(cd_rd(&C,0x1f801800)&0x20 && nrsp<16){ rsp[nrsp++]=cd_rd(&C,0x1f801801); } st(0); }
/* envia comando e espera a primeira interrupcao */
static int cmd(int c,int n,const int*p){ st(0); for(int i=0;i<n;i++)cd_wr(&C,0x1f801802,p[i]); cd_wr(&C,0x1f801801,c); run(120000); int f=getflag(); drain(); ack(); return f; }
static int bcdv(int v){ return ((v/10)<<4)|(v%10); }
static void setloc(int lba){ int l=lba+150; int p[3]={bcdv(l/4500),bcdv((l/75)%60),bcdv(l%75)}; cmd(0x02,3,p); }
/* espera INT1 e devolve o LBA lido (primeiros 4 bytes do setor) */
static int next_sector(void){ for(int k=0;k<400;k++){ run(20000); int f=getflag(); if(f==1){ drain(); ack(); st(0); cd_wr(&C,0x1f801803,0x80); uint32_t w=cd_dma_word(); cd_wr(&C,0x1f801803,0x00); return (int)w; } if(f)ack(); } return -1; }
int main(int argc,char**argv){
  C.ram=calloc(1,0x200000); cd_reset(); spu_reset();
  const char*path=argc>1?argv[1]:"/tmp/cdseq.iso"; FILE*f=fopen(path,"wb"); static uint8_t s[2048];
  for(int i=0;i<400;i++){ memset(s,0,2048); if(i==16){ s[0]=1; memcpy(s+1,"CD001",5);} else { s[0]=i&255; s[1]=i>>8; s[2]=0; s[3]=0; } fwrite(s,1,2048,f); } fclose(f);
  if(cd_open_disc(path)){ puts("disco sintetico nao abriu"); return 1; }
  int m=0x80; cmd(0x0e,1,&m);                       /* velocidade dupla, so dados */
  /* 1) ReadN em 100: setores 100,101,102 em sequencia */
  setloc(100); cmd(0x06,0,NULL);
  int a=next_sector(),b=next_sector(),c=next_sector();
  CHECK(a==100&&b==101&&c==102,"ReadN deveria entregar 100,101,102 e entregou %d,%d,%d",a,b,c);
  /* 2) Pause e ReadN SEM SetLoc: continua do setor seguinte ao ultimo entregue (nao volta ao 100) */
  cmd(0x09,0,NULL); run(1500000); ack();
  cmd(0x06,0,NULL);
  int d=next_sector(),e=next_sector();
  CHECK(d>=103&&e==d+1,"Pause->ReadN sem SetLoc deveria continuar apos o 102 (entregou %d,%d)",d,e);
  /* 3) SetLoc novo + ReadN durante a leitura: salta para o novo local */
  setloc(200); cmd(0x06,0,NULL);
  int g=next_sector(),h=next_sector();
  CHECK(g==200&&h==201,"SetLoc+ReadN em leitura deveria dar 200,201 e deu %d,%d",g,h);
  /* 4) ReadN de novo sem SetLoc enquanto le: nao reinicia no 200 */
  cmd(0x06,0,NULL);
  int i2=next_sector();
  CHECK(i2>=202,"ReadN repetido sem SetLoc nao pode voltar ao 200 (deu %d)",i2);
  /* 5) Pause, SetLoc, SeekL, ReadN sem SetLoc: le a partir do local do Seek */
  cmd(0x09,0,NULL); run(1500000); ack();
  setloc(300); cmd(0x15,0,NULL); run(1500000); ack();
  cmd(0x06,0,NULL);
  int j=next_sector(),k=next_sector();
  CHECK(j==300&&k==301,"SetLoc+SeekL+ReadN deveria dar 300,301 e deu %d,%d",j,k);
  /* 6) SeekL para a pausa: nao pode continuar entregando setores sem ReadN */
  cmd(0x09,0,NULL); run(1500000); ack();
  setloc(50); cmd(0x15,0,NULL); run(1500000); ack(); ack();
  int stray=0; for(int q=0;q<40;q++){ run(30000); int fl=getflag(); if(fl==1)stray++; if(fl)ack(); }
  CHECK(stray==0,"SeekL sem ReadN entregou %d setores avulsos",stray);
  printf(fails?"cdseq: %d falha(s)\n":"cdseq: tudo OK\n",fails); return fails?1:0; }
