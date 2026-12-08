/* Controlador de CD-ROM do PS1 + leitura de imagens (CHD, BIN 2352, ISO 2048, CUE). */
#include "emu.h"
#include "chd.h"
#include <strings.h>
#include <unistd.h>
static uint8_t lochdr[8];   /* cabecalho+subheader (bytes 12..19) do ULTIMO setor lido, inclusive os de audio XA: e o que GetlocL devolve (jogos usam para acompanhar a posicao da musica) */
static uint8_t stage[2352]; static int staged=0;   /* setor ja lido do disco para o LBA atual (evita reler enquanto espera) */
static CHD*chd; static FILE*binf; static int iso2048=0; static uint32_t nsect=0;
/* ---- imagem multi-arquivo (.cue com varias faixas) e tabela de faixas (TOC) ----
   Enderecos do disco: LBA 0 = 00:02:00 (inicio da faixa 1). Cada arquivo do .cue ocupa [lba0, lba0+nsec) do disco;
   "lacunas" (PREGAP virtual) leem como silencio. trk[t].idx0/idx1 = LBA do INDEX 00 (inicio da pre-lacuna) e do INDEX 01. */
#define MAXTRK 99
typedef struct{ FILE*f; int32_t lba0,nsec; int ss; } DFile;      /* ss = bytes por setor no arquivo (2352 ou 2048) */
typedef struct{ int audio; int32_t idx0,idx1; } Trk;
static DFile dfile[MAXTRK+1]; static int ndfile=0;
static Trk trk[MAXTRK+2]; static int ntrk=0; static int32_t leadout=0;
/* CHD com faixas: cada segmento liga setores do disco [lba0, lba0+nsec) aos frames do arquivo a partir de f0 */
typedef struct{ int32_t lba0,nsec; uint32_t f0; int audio; } CSeg;
static CSeg cseg[MAXTRK+1]; static int ncseg=0;
static void single_track_table(void){ ntrk=1; trk[1].audio=0; trk[1].idx0=-150; trk[1].idx1=0; leadout=(int32_t)nsect; }
/* faixa que contem o setor (a pre-lacuna INDEX 00 pertence a faixa seguinte, como no subcanal Q do disco real) */
static int track_of(int32_t lba){ for(int t=ntrk;t>=1;t--) if(lba>=trk[t].idx0) return t; return 1; }
int cd_has_disc(void){ return chd||binf||ndfile>0; }
void cd_eject(void);   /* v30: tira o disco (a BIOS entra no menu com Memory Card / CD Player) */
static void msf(uint32_t lba,uint8_t*h){ lba+=150; uint32_t m=lba/4500,s=(lba/75)%60,f=lba%75; h[0]=((m/10)<<4)|(m%10);h[1]=((s/10)<<4)|(s%10);h[2]=((f/10)<<4)|(f%10); }
int cd_read_sector_raw(uint32_t ulba,uint8_t*out){
  int32_t lba=(int32_t)ulba;
  if(ndfile){
    for(int i=0;i<ndfile;i++) if(dfile[i].f&&lba>=dfile[i].lba0&&lba<dfile[i].lba0+dfile[i].nsec){ int32_t rel=lba-dfile[i].lba0;
      if(dfile[i].ss==2352){ if(fseeko(dfile[i].f,(off_t)rel*2352,SEEK_SET)||fread(out,1,2352,dfile[i].f)!=2352)return -1; return 0; }
      { static const uint8_t sync[12]={0,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0}; if(fseeko(dfile[i].f,(off_t)rel*2048,SEEK_SET)||fread(out+16,1,2048,dfile[i].f)!=2048)return -1;
        memcpy(out,sync,12); msf(lba,out+12); out[15]=1; memset(out+2064,0,288); return 0; } }
    if(lba>=-150&&lba<leadout){ memset(out,0,2352); return 0; }   /* lacuna virtual / arquivo ausente: silencio */
    return -1; }
  lba=(int32_t)ulba;
  if(chd&&ncseg){
    for(int i=0;i<ncseg;i++) if(lba>=cseg[i].lba0&&lba<cseg[i].lba0+cseg[i].nsec){ uint32_t fr=cseg[i].f0+(uint32_t)(lba-cseg[i].lba0);
      if(!cseg[i].audio)return chd_read_frame(chd,fr,out,0);
      if(chd_read_frame(chd,fr,out,1))return -1;
      for(int k=0;k<2352;k+=2){ uint8_t t=out[k]; out[k]=out[k+1]; out[k+1]=t; }   /* o CHD guarda o audio em big-endian: volta ao little-endian do disco */
      return 0; }
    if(lba>=-150&&lba<leadout){ memset(out,0,2352); return 0; }   /* lacuna virtual */
    return -1; }
  if(lba<0)return -1;
  if(chd)return chd_read_sector(chd,lba,out);
  if(!binf)return -1;
  if(iso2048){ if(fseeko(binf,(off_t)lba*2048,SEEK_SET)||fread(out+16,1,2048,binf)!=2048)return -1;
    static const uint8_t sync[12]={0,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0}; memcpy(out,sync,12); msf(lba,out+12); out[15]=1; memset(out+2064,0,288); return 0; }
  if(fseeko(binf,(off_t)lba*2352,SEEK_SET)||fread(out,1,2352,binf)!=2352)return -1; return 0; }
static int setup_file(FILE*f){
  binf=f; fseeko(f,0,SEEK_END); off_t sz=ftello(f); uint8_t b[16];
  /* assinatura CD001 do setor 16: ISO (2048) ou bruto (2352; modo 1 -> +16, modo 2 -> +24) */
  if(sz%2352==0){ fseeko(f,(off_t)16*2352+16,SEEK_SET); fread(b,1,6,f); if(!memcmp(b+1,"CD001",5)){iso2048=0;nsect=sz/2352;return 0;}
                  fseeko(f,(off_t)16*2352+24,SEEK_SET); fread(b,1,6,f); if(!memcmp(b+1,"CD001",5)){iso2048=0;nsect=sz/2352;return 0;} }
  if(sz%2048==0){ fseeko(f,(off_t)16*2048,SEEK_SET); fread(b,1,6,f); if(!memcmp(b+1,"CD001",5)){iso2048=1;nsect=sz/2048;return 0;} }
  fclose(f); binf=NULL; return -1; }
static void close_disc(void){ staged=0; if(chd){chd_close(chd);chd=NULL;} if(binf){fclose(binf);binf=NULL;} for(int i=0;i<ndfile;i++)if(dfile[i].f)fclose(dfile[i].f); ndfile=0; ncseg=0; ntrk=0; leadout=0; iso2048=0; nsect=0; }
/* ---- .cue: parser e montagem do layout do disco ----
   txt = conteudo do .cue; dir = pasta do .cue (com '/' final) ou NULL; fds/nfds = descritores ja abertos, na ordem dos FILE do .cue (Android) ou NULL.
   Retorna 0 ok. Arquivos de audio ausentes viram silencio (o jogo roda sem musica); o arquivo de dados (1o FILE) e obrigatorio. */
static int cue_msf(const char*s){ int m,sec,f; if(sscanf(s,"%d:%d:%d",&m,&sec,&f)!=3)return -1; return (m*60+sec)*75+f; }
typedef struct{ int file,audio,sec2048; int32_t i0,i1,pregap; } CTrk;
static int cue_load(const char*txt,const char*dir,const int*fds,int nfds){
  close_disc();
  static char names[MAXTRK+1][512]; static CTrk ct[MAXTRK+2]; int nf=0,nt=0,cur=-1;
  const char*p=txt;
  while(*p){ char ln[1024]; int k=0; while(*p&&*p!='\n'&&k<1023)ln[k++]=*p++; if(*p=='\n')p++; while(k&&(ln[k-1]=='\r'||ln[k-1]==' '||ln[k-1]=='\t'))k--; ln[k]=0;
    char*q=ln; while(*q==' '||*q=='\t')q++;
    if(!strncasecmp(q,"FILE",4)&&(q[4]==' '||q[4]=='\t')){ if(nf>MAXTRK)break; char*a=strchr(q,'"'); char*b=a?strchr(a+1,'"'):NULL;
      if(a&&b){ *b=0; snprintf(names[nf],sizeof names[nf],"%s",a+1); } else { char*w=q+5; while(*w==' ')w++; char*e=w; while(*e&&*e!=' '&&*e!='\t')e++; *e=0; snprintf(names[nf],sizeof names[nf],"%s",w); }
      nf++; cur=-1; }
    else if(!strncasecmp(q,"TRACK",5)&&(q[5]==' '||q[5]=='\t')){ if(nf==0||nt>=MAXTRK)continue; int n=0; char ty[32]=""; if(sscanf(q+5,"%d %31s",&n,ty)<2)continue;
      cur=nt++; ct[cur].file=nf-1; ct[cur].audio=!strncasecmp(ty,"AUDIO",5); ct[cur].sec2048=(strstr(ty,"/2048")!=NULL); ct[cur].i0=-1; ct[cur].i1=-1; ct[cur].pregap=0; }
    else if(!strncasecmp(q,"INDEX",5)&&cur>=0){ int n=0; char t[32]=""; if(sscanf(q+5,"%d %31s",&n,t)==2){ int f=cue_msf(t); if(f>=0){ if(n==0)ct[cur].i0=f; else if(n==1)ct[cur].i1=f; } } }
    else if(!strncasecmp(q,"PREGAP",6)&&cur>=0){ int f=cue_msf(q+6); if(f>0)ct[cur].pregap=f; } }
  if(nf==0||nt==0)return -1;
  for(int i=0;i<nt;i++) if(ct[i].i1<0) return -1;
  /* abre os arquivos e mede os tamanhos */
  for(int i=0;i<nf;i++){ FILE*f=NULL;
    if(fds&&i<nfds&&fds[i]>=0){ int d=dup(fds[i]); if(d>=0)f=fdopen(d,"rb"); }
    else if(dir){ char full[2048]; if(names[i][0]=='/')snprintf(full,sizeof full,"%s",names[i]); else { const char*bn=names[i]; for(const char*c=names[i];*c;c++)if(*c=='/'||*c=='\\')bn=c+1; snprintf(full,sizeof full,"%s%s",dir,bn); } f=fopen(full,"rb"); }
    if(!f&&i==0){ close_disc(); return -1; }
    dfile[i].f=f; dfile[i].ss=2352; dfile[i].lba0=0; dfile[i].nsec=0;
    for(int t=0;t<nt;t++)if(ct[t].file==i&&ct[t].sec2048)dfile[i].ss=2048;
    if(f){ fseeko(f,0,SEEK_END); off_t sz=ftello(f); int ss=dfile[i].ss; if(sz%ss!=0&&ss==2048&&sz%2352==0)ss=dfile[i].ss=2352; dfile[i].nsec=(int32_t)(sz/ss); }
    else fprintf(stderr,"[CD] aviso: arquivo de faixa ausente: %s (a musica fica muda)\n",names[i]); }
  ndfile=nf;
  /* layout: arquivos em sequencia; PREGAP virtual (ou 2 s padrao de uma faixa de audio logo apos dados, sem INDEX 00) antes do arquivo da faixa */
  int32_t pos=0;
  for(int i=0;i<nf;i++){ int first=-1; for(int t=0;t<nt;t++)if(ct[t].file==i){first=t;break;}
    int32_t gap=0; if(first>0){ gap=ct[first].pregap; if(!gap&&ct[first].i0<0&&ct[first].audio&&!ct[first-1].audio)gap=150; }
    pos+=gap; dfile[i].lba0=pos; pos+=dfile[i].nsec;
    for(int t=0;t<nt;t++)if(ct[t].file==i){ trk[t+1].audio=ct[t].audio; trk[t+1].idx1=dfile[i].lba0+ct[t].i1;
      trk[t+1].idx0=ct[t].i0>=0?dfile[i].lba0+ct[t].i0:(t==first&&gap?dfile[i].lba0-gap:trk[t+1].idx1); } }
  trk[1].idx0=-150; ntrk=nt; leadout=pos; nsect=(uint32_t)pos; iso2048=0;
  for(int t=2;t<=ntrk;t++) if(trk[t].idx0>trk[t].idx1)trk[t].idx0=trk[t].idx1;
  return 0; }
/* Tabela de faixas de um CHD (metadados CHT2): pre-lacuna gravada no arquivo (PGTYPE com V) ou virtual (silencio), faixas completadas ate multiplo de 4 frames.
   Mesma regra do .cue: faixa de audio logo apos dados, sem pre-lacuna, ganha 2 s de lacuna padrao. Sem metadados de faixa: tabela simples de 1 faixa (comportamento antigo). */
static void chd_layout(void){
  int nt=chd_track_count(chd); ncseg=0; if(nt<=0){ single_track_table(); return; }
  ChdTrk t0; chd_track_info(chd,0,&t0);
  int32_t disc=(t0.pregap&&t0.pregap_in_file)?-(int32_t)t0.pregap:0; int n=0;
  for(int i=0;i<nt&&i<MAXTRK;i++){ ChdTrk t; chd_track_info(chd,i,&t); int in_file=t.pregap&&t.pregap_in_file; int32_t gap=0;
    if(!in_file){ gap=i>0?(int32_t)t.pregap:0; if(i>0&&!gap&&t.audio){ ChdTrk pv; chd_track_info(chd,i-1,&pv); if(!pv.audio)gap=150; } }
    int32_t start=disc+gap;
    trk[i+1].audio=t.audio; trk[i+1].idx0=in_file?disc:(gap?disc:start); trk[i+1].idx1=in_file?disc+(int32_t)t.pregap:start;
    cseg[ncseg].lba0=start; cseg[ncseg].nsec=(int32_t)t.frames; cseg[ncseg].f0=t.fstart; cseg[ncseg].audio=t.audio; ncseg++;
    disc=start+(int32_t)t.frames+(int32_t)t.postgap; n++; }
  trk[1].idx0=-150; ntrk=n; leadout=disc; nsect=(uint32_t)disc;
  for(int t=2;t<=ntrk;t++) if(trk[t].idx0>trk[t].idx1)trk[t].idx0=trk[t].idx1; }
int cd_open_cue_fds(const char*txt,const int*fds,int n){ return cue_load(txt,NULL,fds,n); }
int cd_open_disc(const char*path){
  close_disc(); chd=chd_open(path); if(chd){ nsect=chd_frames(chd); chd_layout(); return 0; }
  size_t n=strlen(path);
  if(n>4&&!strcasecmp(path+n-4,".cue")){ FILE*c=fopen(path,"r"); if(!c)return -1; fseeko(c,0,SEEK_END); long sz=ftell(c); fseeko(c,0,SEEK_SET); if(sz<=0||sz>1000000){fclose(c);return -1;}
    char*txt=(char*)malloc(sz+1); if(!txt){fclose(c);return -1;} size_t rd=fread(txt,1,sz,c); txt[rd]=0; fclose(c);
    char dir[2048]=""; const char*sl=strrchr(path,'/'); if(sl)snprintf(dir,sizeof dir,"%.*s",(int)(sl-path+1),path);
    int r=cue_load(txt,dir,NULL,0); free(txt); return r; }
  FILE*f=fopen(path,"rb"); if(!f)return -1; if(setup_file(f))return -1; single_track_table(); return 0; }
int cd_open_disc_fd(int fd){ close_disc(); chd=chd_open_fd(fd); if(chd){nsect=chd_frames(chd);chd_layout();return 0;} int d=dup(fd); if(d<0)return -1; FILE*f=fdopen(d,"rb"); if(!f)return -1; if(setup_file(f))return -1; single_track_table(); return 0; }
/* dados do usuario de um setor (2048 B) */
static int user_data(uint32_t lba,uint8_t*u){ uint8_t s[2352]; if(cd_read_sector_raw(lba,s))return -1; memcpy(u,s+(s[15]==1?16:24),2048); return 0; }
int cd_user_sector(uint32_t lba,uint8_t*u){ return user_data(lba,u); }
static const char* region_id(void){ uint8_t u[2048];
  for(uint32_t l=4;l<8;l++){ if(user_data(l,u))break; for(int i=0;i<2040;i++){ if(!memcmp(u+i,"Entertainment ",14)){ const uint8_t*p=u+i+14; while(*p==' ')p++;
        if(!memcmp(p,"America",7))return "SCEA"; if(!memcmp(p,"Europe",6))return "SCEE"; if(!memcmp(p,"Inc.",4))return "SCEI"; return "SCEA"; } } }
  return "SCEA"; }
/* Serial do jogo (ex.: SCUS-94426) lido do SYSTEM.CNF ("BOOT = cdrom:\\SCUS_944.26;1"). Retorna 0 se achou. */
static int find_serial(char*out,int n){
  uint8_t u[2048]; if(user_data(16,u)||memcmp(u+1,"CD001",5))return -1;
  uint32_t dl=u[158]|u[159]<<8|u[160]<<16|(uint32_t)u[161]<<24, ds=u[166]|u[167]<<8|u[168]<<16|(uint32_t)u[169]<<24; if(ds>65536)ds=65536;
  for(uint32_t off=0;off<ds;off+=2048){ if(user_data(dl+off/2048,u))break; int p=0;
    while(p<2048&&u[p]){ int l=u[p],nl=u[p+32];
      if(nl>=10&&!strncasecmp((const char*)u+p+33,"SYSTEM.CNF",10)){ uint32_t fl=u[p+2]|u[p+3]<<8|u[p+4]<<16|(uint32_t)u[p+5]<<24; uint8_t t[2048]; if(user_data(fl,t))return -1; t[2047]=0;
        char*b=strstr((char*)t,"BOOT"); if(!b)return -1; char*c=strstr(b,"cdrom:"); c=c?c+6:strchr(b,'=')+1; while(*c=='\\'||*c=='/'||*c==' ')c++;
        char id[32]; int k=0; while(*c&&*c!=';'&&*c!='\r'&&*c!='\n'&&*c!=' '&&k<31){ if(*c!='.')id[k++]=(*c=='_'?'-':*c); c++; } id[k]=0;
        if(k<6)return -1; for(int i=0;i<k;i++)if(id[i]>='a'&&id[i]<='z')id[i]-=32; snprintf(out,n,"%s",id); return 0; }
      p+=l; } }
  return -1; }
/* serial do disco que esta carregado agora (a thread de emulacao deve estar parada ou ser a chamadora) */
int cd_current_serial(char*out,int n){ if(!cd_has_disc())return -1; return find_serial(out,n); }
/* abre a imagem so para ler o serial e RESTAURA o disco que estava carregado (pode ser chamado com o jogo parado) */
int cd_probe_serial_fd(int fd,char*out,int n){
  CHD*oc=chd; FILE*ob=binf; int oi=iso2048; uint32_t on=nsect; int os=staged; int ond=ndfile, onc=ncseg; ndfile=0; ncseg=0; chd=NULL;binf=NULL;iso2048=0;nsect=0;
  int ok=-1; chd=chd_open_fd(fd);
  if(chd){ nsect=chd_frames(chd); ok=0; } else { int d=dup(fd); FILE*f=d<0?NULL:fdopen(d,"rb"); if(f&&setup_file(f)==0)ok=0; }
  if(ok==0)ok=find_serial(out,n);
  if(chd){chd_close(chd);} if(binf){fclose(binf);}
  chd=oc;binf=ob;iso2048=oi;nsect=on;staged=os;ndfile=ond;ncseg=onc; return ok; }
/* ---------------- controlador ---------------- */
static uint8_t idx,ie=0x1f,flag,stat=0x02,mode,busy,par[16];static int npar;
static uint8_t resp[16];static int rn,rp;
static uint8_t xa_file,xa_chan; static unsigned xa_audio_skipped,xa_audio_passed;
static int lba=0,loc=0,loc_pending=0,reading=0; static uint64_t next_sec=0;
static int pstate=0;            /* CD-DA: 0 parado, 1 buscando para tocar (stat bit 6), 2 tocando (stat bit 7) */
static int pos=0;               /* LBA do ultimo setor entregue/buscado: o que GetlocP informa */
static int play_trk=1;          /* faixa em que o Play comecou (para AutoPause no fim da faixa) */
static uint64_t play_at=0;      /* quando a busca do Play termina */
#define CD_PERIOD1X 451584ull   /* 33868800/75: um setor por 1/75 s (audio sempre em 1x) */
/* sem disco o leitor esta com a TAMPA ABERTA (bit 4 = 0x10, motor parado): a BIOS entao mostra o menu principal (Memory Card / CD Player) em vez de "Please insert PlayStation CD-ROM" */
static uint8_t stat_b(void){ return cd_has_disc()?stat:0x10; }
static uint8_t stat_now(void){ if(!cd_has_disc())return 0x10; return stat|(reading?0x20:0)|(pstate==1?0x40:0)|(pstate==2?0x80:0); }
static uint8_t sector[2352],data[2352];static int dlen=0,dpos=0,have=0,bfrd=0;
typedef struct{uint64_t when;int type,n;uint8_t r[16];}Ev; static Ev q[64];static int qn=0;
static uint64_t g_now=0;
static void push(uint64_t delay,int type,const uint8_t*r,int n){ if(qn>=64)return; uint64_t base=qn?q[qn-1].when:g_now; if(base<g_now)base=g_now; q[qn].when=base+delay;q[qn].type=type;q[qn].n=n;memcpy(q[qn].r,r,n);qn++; }
static int bcd(int v){return (v>>4)*10+(v&15);}
static uint8_t tobcd(int v){return ((v/10)<<4)|(v%10);}
extern uint64_t frames;
static void cmd(uint8_t c){
  static int trace=-1; if(trace<0)trace=getenv("CDTRACE")?1:0;
  if(trace){ static int n=0; if(n++<100000)fprintf(stderr,"[CD] f%llu cmd %02x par %02x %02x %02x mode %02x lba %d reading %d\n",(unsigned long long)frames,c,par[0],par[1],par[2],mode,lba,reading); }
  uint8_t r[16];int n=0; busy=1; uint8_t st=stat_now();
  #define R1(x) r[n++]=(x)
  switch(c){
   case 0x01:R1(st);push(50000,3,r,n);break;
   case 0x02:loc=((bcd(par[0])*60+bcd(par[1]))*75+bcd(par[2]))-150;loc_pending=1;R1(st);push(50000,3,r,n);break;
   case 0x03:{ /* Play [,faixa]: sem parametro toca do Setloc pendente (ou da posicao atual); faixa N toca do INDEX 01 da faixa; N alem da ultima reinicia a faixa atual */
     int tn=(npar>0&&par[0])?bcd(par[0]):0; int32_t s0;
     if(tn>0){ if(tn>ntrk)tn=track_of(pstate?lba:pos); s0=trk[tn].idx1; } else if(loc_pending)s0=loc; else s0=lba;
     int32_t dist=s0>lba?s0-lba:lba-s0; loc_pending=0; reading=0; staged=0; xa_clear_stream();
     lba=s0; pos=s0; play_trk=track_of(s0); pstate=1; play_at=g_now+1500000+(uint64_t)dist*40+50000; next_sec=play_at;
     R1(st);push(50000,3,r,n);}break;
   case 0x06:case 0x1b:{ /* SetLoc so vale uma vez: sem SetLoc pendente a leitura continua da posicao atual (apos Pause/leitura anterior), como no hardware */
     int tgt=loc_pending?loc:lba; loc_pending=0; if(tgt!=lba||!reading||pstate)xa_clear_stream(); pstate=0; lba=tgt;pos=tgt;staged=0;reading=1;}next_sec=g_now+(mode&0x80?225792:451584)+200000;R1(stat_b()|0x20);push(50000,3,r,n);break;
   case 0x07:R1(st);push(50000,3,r,n);n=0;R1(stat_b());push(300000,2,r,n);break;
   case 0x08:reading=0;pstate=0;R1(st);push(50000,3,r,n);n=0;R1(stat_b());push(300000,2,r,n);break;
   case 0x09:reading=0;pstate=0;R1(st);push(50000,3,r,n);n=0;R1(stat_b());push(900000,2,r,n);break;
   case 0x0a:mode=0;reading=0;pstate=0;R1(st);push(50000,3,r,n);n=0;R1(stat_b());push(400000,2,r,n);break;
   case 0x0d:xa_file=par[0];xa_chan=par[1];R1(st);push(50000,3,r,n);break;
   case 0x0b:xa_set_mute(1);R1(st);push(50000,3,r,n);break;
   case 0x0c:xa_set_mute(0);R1(st);push(50000,3,r,n);break;
   case 0x0e:mode=par[0];R1(st);push(50000,3,r,n);break;
   case 0x0f:R1(st);R1(mode);R1(0);R1(0);R1(0);push(50000,3,r,n);break;
   case 0x10:for(int k=0;k<8;k++)R1(lochdr[k]);push(50000,3,r,n);break;
   case 0x11:{ /* GetlocP: faixa, indice, tempo relativo a faixa (na pre-lacuna conta regressivo), tempo absoluto (BCD) */
     int32_t p=pos; int t=track_of(p); int i1=p>=trk[t].idx1; int32_t rel=i1?p-trk[t].idx1:trk[t].idx1-p; uint8_t a[3]; msf((uint32_t)p,a);
     R1(tobcd(t));R1(i1?1:0);R1(tobcd(rel/4500));R1(tobcd((rel/75)%60));R1(tobcd(rel%75));R1(a[0]);R1(a[1]);R1(a[2]);push(50000,3,r,n);}break;
   case 0x12:R1(st);push(50000,3,r,n);n=0;R1(stat_b());push(300000,2,r,n);break;
   case 0x13:R1(st);R1(1);R1(tobcd(ntrk>0?ntrk:1));push(50000,3,r,n);break;   /* GetTN: primeira e ultima faixa */
   case 0x14:{ /* GetTD: inicio (minuto,segundo; BCD) do INDEX 01 da faixa; 0 = fim do disco */
     int t=(npar>0)?bcd(par[0]):0; if(t>ntrk){ R1(stat_b()|1);R1(0x10);push(50000,5,r,n); }
     else { uint8_t a[3]; msf((uint32_t)(t==0?leadout:trk[t].idx1),a); R1(st);R1(a[0]);R1(a[1]);push(50000,3,r,n); } }break;
   case 0x15:case 0x16:if(loc_pending){lba=loc;loc_pending=0;} pos=lba; if(pstate)xa_clear_stream(); pstate=0; reading=0;staged=0;R1(st);push(50000,3,r,n);n=0;R1(stat_b());push(700000,2,r,n);break;
   case 0x19:if(par[0]==0x20){R1(0x94);R1(0x09);R1(0x19);R1(0xc0);}else R1(st);push(50000,3,r,n);break;
   case 0x1a:{R1(st);push(50000,3,r,n);n=0;uint8_t fl=cd_has_disc()?0x00:0x80;R1(cd_has_disc()?stat:0x11);R1(fl);R1(0x20);R1(0);const char*rg=region_id();memcpy(r+4,rg,4);n=8;push(300000,2,r,n);}break;
   case 0x1e:R1(st);push(50000,3,r,n);n=0;R1(stat_b());push(500000,2,r,n);break;
   default:R1(stat_b()|1);R1(0x40);push(50000,5,r,n); }
  npar=0; }
static void cdda_sector(CPU*c){ (void)c;
  int32_t l=lba;
  if(l>=leadout){ pstate=0; uint8_t s=stat_now(); push(0,4,&s,1); return; }       /* fim do disco: INT4 e para */
  int t=track_of(l);
  if((mode&2)&&t!=play_trk){ pstate=0; uint8_t s=stat_now(); push(0,4,&s,1); return; }   /* AutoPause: INT4 e pausa no fim da faixa */
  uint8_t raw[2352]; if(trk[t].audio){ if(cd_read_sector_raw((uint32_t)l,raw))memset(raw,0,2352); } else memset(raw,0,2352);   /* setores de dados tocam como silencio */
  int peak=xa_push_cdda(raw); if(peak>0x7fff)peak=0x7fff;
  pos=l; lba++;
  if((mode&4)&&qn==0&&flag==0){ int fa=(l+150)%75;   /* Report: INT1 a cada 10 setores; absoluto em 00/20/40/60, relativo (ss|80h) em 10/30/50/70 */
    if(fa%10==0){ uint8_t r[8]; int i1=l>=trk[t].idx1; r[0]=stat_now(); r[1]=tobcd(t); r[2]=i1?1:0;
      if(((fa/10)&1)==0){ uint8_t a[3]; msf((uint32_t)l,a); r[3]=a[0];r[4]=a[1];r[5]=a[2]; }
      else { int32_t rel=i1?l-trk[t].idx1:trk[t].idx1-l; r[3]=tobcd(rel/4500); r[4]=tobcd((rel/75)%60)|0x80; r[5]=tobcd(rel%75); }
      r[6]=peak&0xff; r[7]=(peak>>8)&0x7f; push(0,1,r,8); } } }
void cd_tick(CPU*c){ g_now=c->cycles;
  if(pstate==1&&c->cycles>=play_at){ pstate=2; next_sec=c->cycles; }
  if(pstate==2&&c->cycles>=next_sec){ cdda_sector(c); next_sec+=CD_PERIOD1X; if(c->cycles>next_sec+CD_PERIOD1X*8)next_sec=c->cycles; }
  if(qn&&q[0].when<=c->cycles&&flag==0){ Ev e=q[0]; memmove(q,q+1,sizeof(Ev)*(--qn)); memcpy(resp,e.r,e.n);rn=e.n;rp=0;flag=e.type;busy=0; if(ie&e.type)irq_raise(c,2); }
  if(reading&&c->cycles>=next_sec){
    if(!staged){ if(cd_read_sector_raw(lba,stage))memset(stage,0,2352); staged=1; }
    uint32_t period=(mode&0x80?225792:451584);
    /* CD-XA: com o bit 6 do modo ligado, setores de AUDIO (submode bit2) vao para o decodificador XA e NAO geram INT1/dados
       (por isso nao esperam a CPU reconhecer interrupcoes: o audio nao pode travar). Com o filtro (bit 3) so passam o
       arquivo/canal escolhidos em SetFilter; os demais sao descartados. */
    int xa_audio=(stage[15]==2)&&(stage[18]&0x04);
    if((mode&0x40)&&xa_audio){
      int pass=!(mode&0x08)||(stage[16]==xa_file&&stage[17]==xa_chan);
      memcpy(lochdr,stage+12,8);
      if(pass){ xa_audio_passed++; xa_decode_sector(stage); } else xa_audio_skipped++;
      staged=0; pos=lba; lba++; next_sec=c->cycles+period; }
    else if(qn==0&&flag==0){
      memcpy(sector,stage,2352); memcpy(lochdr,stage+12,8); next_sec=c->cycles+period; have=1; uint8_t s=stat|0x20; push(0,1,&s,1); staged=0; pos=lba; lba++; } } }
uint32_t cd_rd(CPU*c,uint32_t a){ (void)c;
  switch(a){
   case 0x1f801800:return idx|(npar==0?8:0)|(npar<16?0x10:0)|((rp<rn)?0x20:0)|((bfrd&&dpos<dlen)?0x40:0)|(busy?0x80:0);
   case 0x1f801801:return rp<rn?resp[rp++]:0;
   case 0x1f801802:return dpos<dlen?data[dpos++]:0;
   default:return (idx==0||idx==2)?(0xe0|ie):(0xe0|flag); } }
void cd_wr(CPU*c,uint32_t a,uint32_t v){
  switch(a){
   case 0x1f801800:idx=v&3;break;
   case 0x1f801801:if(idx==0)cmd(v); else if(idx==3)xa_vol_write(2,v);break;   /* idx3: CD direito -> SPU direito */
   case 0x1f801802:if(idx==0){if(npar<16)par[npar++]=v;}else if(idx==1){ie=v&0x1f; if(flag&ie)irq_raise(c,2);} else if(idx==2)xa_vol_write(0,v); else xa_vol_write(3,v);break;   /* idx2: CD esq->SPU esq; idx3: CD dir->SPU esq */
   case 0x1f801803:
     if(idx==0){ if(v&0x80){ if(!bfrd&&have){ bfrd=1; if(mode&0x20){memcpy(data,sector+12,0x924);dlen=0x924;}else{memcpy(data,sector+(sector[15]==1?16:24),2048);dlen=2048;} dpos=0; } }
                 else { bfrd=0; dpos=dlen; } }
     else if(idx==1){ flag&=~(v&0x1f); if(v&0x40)npar=0; }
     else if(idx==2)xa_vol_write(1,v);                       /* CD esq -> SPU dir */
     else { xa_set_adpcm_mute(v&1); if(v&0x20)xa_vol_apply(); }  /* idx3: bit0 mudo ADPCM, bit5 aplica volumes */
     break; } }
uint32_t cd_dma_word(void){ uint32_t w=0; for(int k=0;k<4;k++){ uint8_t b=dpos<dlen?data[dpos++]:0; w|=(uint32_t)b<<(8*k); } return w; }
void cd_reset(void){ pstate=0;pos=0;play_trk=1;idx=0;ie=0x1f;flag=0;stat=0x02;mode=0;busy=0;npar=0;rn=rp=0;lba=loc=0;loc_pending=0;reading=0;next_sec=0;have=0;bfrd=0;dlen=dpos=0;qn=0;staged=0;memset(lochdr,0,sizeof lochdr);xa_reset(); }

void cd_dbg(void){ fprintf(stderr,"[CDSTATE] pstate=%d pos=%d ntrk=%d qn=%d q0type=%d flag=%02x ie=%02x reading=%d lba=%d have=%d bfrd=%d dlen=%d dpos=%d idx=%d mode=%02x busy=%d\n",pstate,pos,ntrk,qn,qn?q[0].type:-1,flag,ie,reading,lba,have,bfrd,dlen,dpos,idx,mode,busy); }

int cd_dbg_state(char*o,int n){ return snprintf(o,n,"cd: qn=%d flag=%02x ie=%02x reading=%d lba=%d have=%d dlen=%d dpos=%d mode=%02x\n",qn,flag,ie,reading,lba,have,dlen,dpos,mode); }
void cd_eject(void){ close_disc(); }
/* save state: controlador do CD-ROM (fila de eventos, resposta, setor em transferencia, posicao). A imagem do disco NAO entra: o jogo carregado precisa ser o mesmo. */
void cd_ss(SS*s){ ss_tag(s,"CD__");
  SSA(s,lochdr); SSA(s,stage); SSV(s,staged);
  SSV(s,idx); SSV(s,ie); SSV(s,flag); SSV(s,stat); SSV(s,mode); SSV(s,busy); SSA(s,par); SSV(s,npar); SSA(s,resp); SSV(s,rn); SSV(s,rp);
  SSV(s,xa_file); SSV(s,xa_chan); SSV(s,xa_audio_skipped); SSV(s,xa_audio_passed);
  SSV(s,lba); SSV(s,loc); SSV(s,loc_pending); SSV(s,reading); SSV(s,next_sec); SSV(s,pstate); SSV(s,pos); SSV(s,play_trk); SSV(s,play_at);
  SSA(s,sector); SSA(s,data); SSV(s,dlen); SSV(s,dpos); SSV(s,have); SSV(s,bfrd);
  SSV(s,qn); for(int i=0;i<64;i++){ SSV(s,q[i].when); SSV(s,q[i].type); SSV(s,q[i].n); SSA(s,q[i].r); }
  SSV(s,g_now);
  if(s->rd){ if(qn<0||qn>64)qn=0; if(rn<0||rn>16)rn=rp=0; if(rp<0||rp>16)rp=0; if(npar<0||npar>16)npar=0; if(dlen<0||dlen>2352)dlen=dpos=0; if(dpos<0||dpos>2352)dpos=0; } }
