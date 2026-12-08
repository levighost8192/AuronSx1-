/* Teste de CHD com faixas de audio (metadados CHT2, FLAC/cdfl, cdzl, hunks sem compressao, mapa nao comprimido, pre-lacuna no arquivo e virtual).
   python3 tests/mkchd_test.py && gcc -O1 -w -D_FILE_OFFSET_BITS=64 -I emu tests/chd_audio_test.c emu/cd.c emu/xa.c emu/chd.c emu/lzma_raw.c -o chdtest -lz -lm && ./chdtest */
#include "emu.h"
uint64_t frames=0; uint16_t g_pad=0xffff; uint64_t g_run_until=~0ull;
void irq_raise(CPU*c,int n){(void)c;(void)n;}
static int fails=0,checks=0;
#define CHECK(c,...) do{ checks++; if(!(c)){ fails++; printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } }while(0)
static CPU C;
static void tick(uint64_t n){ C.cycles+=n; cd_tick(&C); }
static void cmd(int c,const uint8_t*par,int n){ cd_wr(&C,0x1f801800,0); for(int i=0;i<n;i++)cd_wr(&C,0x1f801802,par[i]); cd_wr(&C,0x1f801801,c); }
static int getint(uint8_t*r,int*n,uint64_t max){
  for(uint64_t t=0;t<max;t+=2000){ cd_wr(&C,0x1f801800,1); int f=cd_rd(&C,0x1f801803)&7;
    if(f){ *n=0; while(cd_rd(&C,0x1f801800)&0x20)r[(*n)++]=cd_rd(&C,0x1f801801); cd_wr(&C,0x1f801803,0x1f); return f; }
    tick(2000); }
  return 0; }
static void drain(void){ uint8_t r[16]; int n; while(getint(r,&n,3000000)); }
static int bcd(int v){return (v/10)*16+v%10;}
static void run(const char*name,int expect_ntrk){
  char p[256]; snprintf(p,sizeof p,"/tmp/chdtest/%s.chd",name);
  CHECK(cd_open_disc(p)==0,"%s: abrir CHD",name); if(!cd_has_disc())return; cd_reset();
  snprintf(p,sizeof p,"/tmp/chdtest/%s.toc",name); FILE*f=fopen(p,"r"); int nt=0,mm[100],ss[100],lo=0; fscanf(f,"%d",&nt);
  for(int i=0;i<nt;i++)fscanf(f,"%d %d",&mm[i],&ss[i]); fscanf(f,"%d %d %d",&mm[nt],&ss[nt],&lo); fclose(f);
  CHECK(nt==expect_ntrk,"%s: toc.txt",name);
  uint8_t r[16]; int n,t; cmd(0x13,NULL,0); t=getint(r,&n,1000000); CHECK(t==3&&r[1]==1&&r[2]==bcd(nt),"%s GetTN %02x..%02x (esperado 01..%02d)",name,r[1],r[2],nt); drain();
  for(int i=1;i<=nt+0;i++){ uint8_t pp=bcd(i); cmd(0x14,&pp,1); t=getint(r,&n,1000000); CHECK(t==3&&r[1]==bcd(mm[i-1])&&r[2]==bcd(ss[i-1]),"%s GetTD(%d) %02x:%02x (esperado %02d:%02d)",name,i,r[1],r[2],mm[i-1],ss[i-1]); drain(); }
  { uint8_t pp=0; cmd(0x14,&pp,1); t=getint(r,&n,1000000); CHECK(r[1]==bcd(mm[nt])&&r[2]==bcd(ss[nt]),"%s lead-out %02x:%02x (esperado %02d:%02d)",name,r[1],r[2],mm[nt],ss[nt]); drain(); }
  snprintf(p,sizeof p,"/tmp/chdtest/%s.expect",name); f=fopen(p,"rb"); uint8_t*exp=malloc((size_t)lo*2352); size_t got=fread(exp,1,(size_t)lo*2352,f); fclose(f); CHECK(got==(size_t)lo*2352,"%s: arquivo .expect",name);
  int bad=0,firstbad=-1; uint8_t b[2352];
  for(int l=0;l<lo;l++){ if(cd_read_sector_raw(l,b)||memcmp(b,exp+(size_t)l*2352,2352)){ if(!bad)firstbad=l; bad++; } }
  CHECK(bad==0,"%s: %d de %d setores diferentes (primeiro: LBA %d)",name,bad,lo,firstbad);
  CHECK(cd_read_sector_raw(lo,b)!=0,"%s: alem do fim do disco",name);
  free(exp); }
int main(void){
  run("a",4); run("a_none",4); run("d",2); run("e",2);
  /* Play da faixa 2 de a.chd: o PCM do FLAC chega ao buffer e o relatorio traz pico */
  { cd_open_disc("/tmp/chdtest/a.chd"); cd_reset(); uint8_t r[16]; int n,t; uint8_t m=7; cmd(0x0e,&m,1); getint(r,&n,1000000); drain();
    uint8_t p=bcd(2); cmd(0x03,&p,1); t=getint(r,&n,1000000); CHECK(t==3,"Play INT3"); int rep=0,pk=0;
    for(uint64_t c=0;c<300000000ull;c+=2000){ t=getint(r,&n,2000); if(t==1&&n==8){ rep++; if(r[6]|(r[7]<<8))pk=1; } if(t==4)break; }
    CHECK(rep>=47&&pk,"Play faixa 2 (CHD): %d relatorios, pico %d",rep,pk); CHECK(xa_available()>0,"audio no buffer"); }
  printf("%s: %d verificacoes, %d falhas\n",fails?"FALHOU":"chd_audio: tudo OK",checks,fails); return fails?1:0; }
