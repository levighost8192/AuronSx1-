/* Teste do .cue multi-faixa, da TOC e do CD-DA em emu/cd.c, sem BIOS nem jogo (disco sintetico em /tmp/cddatest).
   gcc -O1 -w -D_FILE_OFFSET_BITS=64 -I emu tests/cdda_toc_test.c emu/cd.c emu/xa.c emu/chd.c emu/lzma_raw.c -o cddatest -lz -lm && ./cddatest */
#include "emu.h"
#include <math.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
uint64_t frames=0; uint16_t g_pad=0xffff; uint64_t g_run_until=~0ull; int g_irq=0;
void irq_raise(CPU*c,int n){(void)c;(void)n;g_irq++;}

void cd_reset(void);
static int fails=0, checks=0;
#define CHECK(c,...) do{ checks++; if(!(c)){ fails++; printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } }while(0)
static CPU C;
static void tick(uint64_t n){ C.cycles+=n; cd_tick(&C); }
static void cmd(int c,const uint8_t*par,int n){ cd_wr(&C,0x1f801800,0); for(int i=0;i<n;i++)cd_wr(&C,0x1f801802,par[i]); cd_wr(&C,0x1f801801,c); }
/* espera a proxima interrupcao (ate max ciclos); devolve o tipo (0 = nenhuma) e a resposta; reconhece */
static int getint(uint8_t*r,int*n,uint64_t max){
  for(uint64_t t=0;t<max;t+=2000){ cd_wr(&C,0x1f801800,1); int f=cd_rd(&C,0x1f801803)&7;
    if(f){ *n=0; while(cd_rd(&C,0x1f801800)&0x20)r[(*n)++]=cd_rd(&C,0x1f801801); cd_wr(&C,0x1f801803,0x1f); return f; }
    tick(2000); }
  return 0; }
static void drain(void){ uint8_t r[16]; int n; while(getint(r,&n,3000000)); }
static int bcd(int v){return (v/10)*16+v%10;}
static void mkdisc(void){
  mkdir("/tmp/cddatest",0777);
  FILE*f=fopen("/tmp/cddatest/d.bin","wb"); for(int s=0;s<300;s++){ uint8_t b[2352]; memset(b,0,sizeof b); b[15]=2; b[16+8]=s&255; fwrite(b,1,2352,f);} fclose(f);
  for(int t=0;t<3;t++){ char nm[64]; snprintf(nm,sizeof nm,"/tmp/cddatest/a%d.bin",t+2); f=fopen(nm,"wb"); int ns=(t==0)?600:(t==1?450:300);
    for(int s=0;s<ns;s++){ int16_t b[1176]; for(int i=0;i<588;i++){ short v=(s<150&&t<2)?0:(short)(8000*sin((s*588+i)*0.05)); b[2*i]=v; b[2*i+1]=v; } fwrite(b,1,2352,f); } fclose(f); }
  f=fopen("/tmp/cddatest/a.cue","w");
  fprintf(f,"FILE \"d.bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\nFILE \"a2.bin\" BINARY\r\n  TRACK 02 AUDIO\r\n    INDEX 00 00:00:00\r\n    INDEX 01 00:02:00\r\nFILE \"a3.bin\" BINARY\r\n  TRACK 03 AUDIO\r\n    INDEX 00 00:00:00\r\n    INDEX 01 00:02:00\r\n"); fclose(f);
  /* sem INDEX 00 numa faixa de audio logo apos a de dados: 2 s de lacuna padrao */
  f=fopen("/tmp/cddatest/b.cue","w");
  fprintf(f,"FILE \"d.bin\" BINARY\n TRACK 01 MODE2/2352\n  INDEX 01 00:00:00\nFILE \"a4.bin\" BINARY\n TRACK 02 AUDIO\n  INDEX 01 00:00:00\n"); fclose(f); }
static void toc_checks(const char*tag){
  uint8_t r[16]; int n,t;
  cmd(0x13,NULL,0); t=getint(r,&n,1000000); CHECK(t==3&&n==3&&r[1]==0x01&&r[2]==0x03,"%s GetTN: INT%d n=%d %02x %02x",tag,t,n,r[1],r[2]); drain();
  struct{int tr,mm,ss;}td[]={{1,0,2},{2,0,8},{3,0,16},{0,0,20}};
  for(int i=0;i<4;i++){ uint8_t p=bcd(td[i].tr); cmd(0x14,&p,1); t=getint(r,&n,1000000);
    CHECK(t==3&&n==3&&r[1]==bcd(td[i].mm)&&r[2]==bcd(td[i].ss),"%s GetTD(%d): INT%d %02x:%02x (esperado %02d:%02d)",tag,td[i].tr,t,r[1],r[2],td[i].mm,td[i].ss); drain(); }
  { uint8_t p=bcd(4); cmd(0x14,&p,1); t=getint(r,&n,1000000); CHECK(t==5&&n==2&&r[0]==0x03&&r[1]==0x10,"%s GetTD(4) deve dar INT5(03,10): INT%d %02x %02x",tag,t,r[0],r[1]); drain(); } }
static void locp(int l,int*tr,int*ix,int*rel,int*abs_){ uint8_t r[16],p[3]; int n;
  /* abs MSF do LBA l */ int a=l+150; p[0]=bcd(a/4500); p[1]=bcd((a/75)%60); p[2]=bcd(a%75);
  cmd(0x02,p,3); getint(r,&n,1000000); cmd(0x16,NULL,0); getint(r,&n,1000000); drain();
  cmd(0x11,NULL,0); int t=getint(r,&n,1000000); drain(); CHECK(t==3&&n==8,"GetlocP: INT%d n=%d",t,n);
  *tr=r[0]; *ix=r[1]; *rel=((r[2]>>4)*10+(r[2]&15))*4500+((r[3]>>4)*10+(r[3]&15))*75+((r[4]>>4)*10+(r[4]&15)); *abs_=((r[5]>>4)*10+(r[5]&15))*4500+((r[6]>>4)*10+(r[6]&15))*75+((r[7]>>4)*10+(r[7]&15)); }
static void play_collect(int mode,int track,int maxrep,int*nrep,int*first_ok,int*saw3,int*saw_idx0,int*peak_ok,int*int4,uint8_t*last4,int*rel_ok){
  uint8_t r[16]; int n,t; uint8_t m=mode; cmd(0x0e,&m,1); t=getint(r,&n,1000000); CHECK(t==3,"SetMode INT3"); drain();
  uint8_t p=bcd(track); cmd(0x03,&p,1); t=getint(r,&n,1000000); CHECK(t==3&&n==1,"Play INT3: INT%d n=%d",t,n);
  *nrep=*first_ok=*saw3=*saw_idx0=*peak_ok=*int4=*rel_ok=0; int idx=0;
  for(uint64_t cyc=0;cyc<900000000ull&&!*int4;cyc+=2000){
    t=getint(r,&n,2000); if(!t){ continue; }
    if(t==1&&n==8){ (*nrep)++; if(idx==0){ *first_ok=(r[1]==bcd(track)&&r[2]==1); } idx++;
      if(r[1]==3)*saw3=1; if(r[2]==0)*saw_idx0=1; if(r[6]|(r[7]<<8))*peak_ok=1; if(r[4]&0x80){ if((r[3]|(r[4]&0x7f)|r[5])>=0)*rel_ok=1; } }
    else if(t==4){ *int4=1; *last4=r[0]; } } }
int main(void){
  mkdisc(); memset(&C,0,sizeof C); uint8_t r[16]; int n,t;
  /* ---------- a.cue pelo caminho ---------- */
  CHECK(cd_open_disc("/tmp/cddatest/a.cue")==0,"abrir a.cue");
  CHECK(cd_has_disc(),"cd_has_disc com .cue multi-arquivo");
  cd_reset(); C.cycles=1000;
  toc_checks("a.cue");
  { uint8_t b[2352]; CHECK(cd_read_sector_raw(5,b)==0&&b[24]==5,"setor 5 do arquivo de dados"); CHECK(cd_read_sector_raw(400,b)==0,"lacuna/pre-lacuna le como silencio ou dados do arquivo"); CHECK(cd_read_sector_raw(1349,b)==0,"ultimo setor"); CHECK(cd_read_sector_raw(1350,b)!=0,"alem do fim do disco"); }
  /* GetlocP: faixa, indice, relativo, absoluto */
  { struct{int lba,tr,ix,rel,abs_;}L[]={{100,1,1,100,250},{450,2,1,0,600},{400,2,0,50,550},{1100,3,1,50,1250},{1000,3,0,50,1150}};
    for(int i=0;i<5;i++){ int tr,ix,rel,ab; locp(L[i].lba,&tr,&ix,&rel,&ab);
      CHECK(tr==bcd(L[i].tr)&&ix==L[i].ix&&rel==L[i].rel&&ab==L[i].abs_,"GetlocP(lba %d): faixa %02x idx %d rel %d abs %d (esperado %d/%d/%d/%d)",L[i].lba,tr,ix,rel,ab,L[i].tr,L[i].ix,L[i].rel,L[i].abs_); } }
  /* Play faixa 2 com CDDA|AutoPause|Report (modo 7): 48 relatorios, INT4 no fim da faixa */
  { int nrep,f1,s3,i0,pk,i4,rl; uint8_t l4=0xff;
    play_collect(7,2,0,&nrep,&f1,&s3,&i0,&pk,&i4,&l4,&rl);
    CHECK(f1,"primeiro relatorio: faixa 2, indice 1"); CHECK(nrep>=47&&nrep<=49,"relatorios na faixa 2: %d (esperado 48 = 6 s x 8 por segundo)",nrep);
    CHECK(i4,"AutoPause: INT4 no fim da faixa"); CHECK(!(l4&0x80),"INT4 vem com o bit Play limpo (stat=%02x)",l4);
    CHECK(!s3,"AutoPause nao entra na faixa 3"); CHECK(pk,"pico do relatorio nao nulo (tom)"); CHECK(rl,"relatorios relativos (ss|80h) presentes");
    CHECK(xa_available()>0,"PCM do CD-DA chegou ao buffer de audio"); drain();
    cmd(0x11,NULL,0); t=getint(r,&n,1000000); drain(); CHECK(t==3&&r[0]==2,"GetlocP apos AutoPause ainda na faixa 2 (faixa %02x)",r[0]); }
  /* Play faixa 2 sem AutoPause (modo 5): atravessa a pre-lacuna da faixa 3 e termina com INT4 no fim do disco */
  { int nrep,f1,s3,i0,pk,i4,rl; uint8_t l4=0xff; xa_clear_stream();
    play_collect(5,2,0,&nrep,&f1,&s3,&i0,&pk,&i4,&l4,&rl);
    CHECK(s3,"sem AutoPause chega a faixa 3"); CHECK(i0,"relatorio na pre-lacuna (indice 0) da faixa 3"); CHECK(i4&&!(l4&0x80),"INT4 no fim do disco com Play limpo"); CHECK(nrep>=95&&nrep<=97,"relatorios 450->1350: %d (esperado 96 = 12 s x 8)",nrep); drain(); }
  /* Pause durante o Play: 1a resposta com bit 7, 2a sem */
  { uint8_t m=0; cmd(0x0e,&m,1); getint(r,&n,1000000); drain(); uint8_t p=bcd(3); cmd(0x03,&p,1); getint(r,&n,1000000); drain();
    for(int i=0;i<600;i++)tick(2000);   /* busca termina e comeca a tocar */
    cmd(0x09,NULL,0); t=getint(r,&n,1000000); CHECK(t==3&&(r[0]&0x80),"Pause durante o Play: 1a resposta com bit 7 (stat=%02x)",r[0]);
    t=getint(r,&n,3000000); CHECK(t==2&&!(r[0]&0x80),"2a resposta (INT2) sem bit 7 (stat=%02x)",r[0]); drain();
    int a0=xa_available(); for(int i=0;i<2000;i++)tick(2000); CHECK((int)xa_available()==a0,"parou de empurrar audio apos o Pause"); }
  /* ---------- b.cue: sem INDEX 00 -> lacuna padrao de 2 s antes da faixa de audio ---------- */
  CHECK(cd_open_disc("/tmp/cddatest/b.cue")==0,"abrir b.cue"); cd_reset();
  { cmd(0x13,NULL,0); t=getint(r,&n,1000000); CHECK(r[1]==1&&r[2]==2,"b.cue GetTN 01..02 (%02x %02x)",r[1],r[2]); drain();
    uint8_t p=bcd(2); cmd(0x14,&p,1); t=getint(r,&n,1000000); CHECK(r[1]==0&&r[2]==bcd(8),"b.cue GetTD(2)=00:08 (%02x:%02x)",r[1],r[2]); drain();
    p=0; cmd(0x14,&p,1); t=getint(r,&n,1000000); CHECK(r[1]==0&&r[2]==bcd(12),"b.cue lead-out 00:12 (%02x:%02x)",r[1],r[2]); drain(); }
  /* ---------- por descritores (Android) ---------- */
  { FILE*fc=fopen("/tmp/cddatest/a.cue","rb"); char txt[4096]; size_t k=fread(txt,1,sizeof txt-1,fc); txt[k]=0; fclose(fc);
    int fds[3]={open("/tmp/cddatest/d.bin",O_RDONLY),open("/tmp/cddatest/a2.bin",O_RDONLY),open("/tmp/cddatest/a3.bin",O_RDONLY)};
    CHECK(cd_open_cue_fds(txt,fds,3)==0,"cd_open_cue_fds"); for(int i=0;i<3;i++)close(fds[i]); cd_reset(); toc_checks("fds");
    int f2[3]={open("/tmp/cddatest/d.bin",O_RDONLY),open("/tmp/cddatest/a2.bin",O_RDONLY),-1};
    CHECK(cd_open_cue_fds(txt,f2,3)==0,"faixa ausente (-1) nao impede de abrir o jogo"); close(f2[0]); close(f2[1]);
    CHECK(cd_open_cue_fds(txt,(int[]){-1,-1,-1},3)!=0,"sem o arquivo de dados falha"); }
  printf("%s: %d verificacoes, %d falhas\n",fails?"FALHOU":"cdda_toc: tudo OK",checks,fails); return fails?1:0; }
