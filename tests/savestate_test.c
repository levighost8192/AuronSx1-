/* Teste do save state (v32).  Compilar:  sh tests/savestate_test.sh BIOS.BIN [disco.iso|-]
 *
 * Roda o emulador de verdade (BIOS, com ou sem disco), salva o estado em varios momentos, continua rodando, carrega o estado e
 * confere que os quadros seguintes sao IDENTICOS (CRC do estado serializado inteiro, imagem exibida e audio, quadro a quadro).
 * Tambem testa: ida e volta exata (salvar -> carregar -> salvar = mesmo CRC), outro processo carregando o arquivo, arquivo corrompido/truncado,
 * jogo ou BIOS diferente, estado incompativel (a restauracao automatica deve deixar o console como estava).
 *
 *   modos:  savestate_test bios disco quadros_total passo duracao [sementes]    (teste de determinismo, uma instancia)
 *           savestate_test bios disco rec K M arquivo hashes                     (grava: roda K, salva, roda M quadros e grava os hashes)
 *           savestate_test bios disco rep K M arquivo hashes                     (outro processo: carrega e confere contra os hashes)
 *           savestate_test bios disco err                                        (testes de erro) */
#include "psx.h"
#include "emu.h"
#include <zlib.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

CPU* psx_cpu(void);
uint32_t spu_test_take_hash(void);

static uint32_t crc_buf(const void*p,size_t n){ return (uint32_t)crc32(0L,(const Bytef*)p,(uInt)n); }
/* entrada do controle: funcao PURA do numero do quadro (depois de um load o numero de quadros volta junto, entao o roteiro e o mesmo) */
static uint16_t pad_for(uint64_t f){
  static const uint16_t btn[]={0xffff,0xffff,~PSX_CROSS,~PSX_RIGHT,~PSX_DOWN,~PSX_UP,~PSX_LEFT,~PSX_CIRCLE,~PSX_START,~PSX_DOWN,~PSX_CROSS};
  if(f<250)return 0xffff; uint64_t g=(f-250)/25; uint32_t h=(uint32_t)(g*2654435761u); h^=h>>13; int k=(int)(h%(sizeof btn/sizeof btn[0]));
  return ((f-250)%25)<8?btn[k]:0xffff; }
typedef struct{ uint32_t st,img,aud; } FH;
static uint32_t img_hash(void){ static uint32_t fb[1024*512]; int w,h; psx_frame_rgba(fb,1024,512,&w,&h); return crc_buf(fb,(size_t)w*h*4)^(uint32_t)(w*131+h); }
static void step(FH*o){ psx_set_pad(pad_for(psx_frame_count())); psx_run_frame(); if(o){ o->st=psx_state_crc(); o->img=img_hash(); o->aud=spu_test_take_hash(); } else spu_test_take_hash(); }
/* MID=1: o ponto de salvamento cai NO MEIO de um quadro (como acontece no app: Native.stop() aborta o quadro atual entre fatias de CPU) */
static void *abort_thr(void*a){ usleep((useconds_t)(long)a); psx_request_abort(1); return NULL; }
static void step_partial(int k){ pthread_t t; pthread_create(&t,NULL,abort_thr,(void*)(long)(150+(k*7919)%1800)); psx_set_pad(pad_for(psx_frame_count())); psx_run_frame(); pthread_join(t,NULL); psx_request_abort(0); }
static int cmp(const FH*a,const FH*b,int n,const char*what,int K){
  for(int i=0;i<n;i++) if(a[i].st!=b[i].st||a[i].img!=b[i].img||a[i].aud!=b[i].aud){
    printf("FALHA %s (salvo no quadro %d): diverge %d quadros depois: estado %08x/%08x imagem %08x/%08x audio %08x/%08x\n",what,K,i+1,a[i].st,b[i].st,a[i].img,b[i].img,a[i].aud,b[i].aud); return 1; }
  return 0; }
static int setup(const char*bios,const char*disc){
  if(psx_init(bios)){ printf("BIOS: %s\n",psx_last_error()); return 1; }
  if(strcmp(disc,"-")&&psx_load_disc(disc)){ printf("disco: %s\n",psx_last_error()); return 1; }
  if(getenv("MEMCARD"))psx_set_memcard(getenv("MEMCARD"));
  psx_set_pad_type(getenv("PADTYPE")?atoi(getenv("PADTYPE")):1);
  if(getenv("CPUREF"))cpu_set_ref(atoi(getenv("CPUREF")));
  if(getenv("PS1_SCALE"))psx_set_scale(atoi(getenv("PS1_SCALE")));
  if(getenv("FASTBOOT")){ psx_set_fastboot(1); psx_reset(); }
  return 0; }
static int gid(char*g,int n){ if(psx_current_serial(g,n)!=0)snprintf(g,n,"TESTE"); return 0; }

static int mode_det(int argc,char**argv){
  int total=atoi(argv[3]), every=atoi(argv[4]), M=atoi(argv[5]); char g[64]; char path[256]; snprintf(path,sizeof path,"%s",getenv("STATEFILE")?getenv("STATEFILE"):"/tmp/ss_test.state");
  FH*A=malloc(sizeof(FH)*M),*B=malloc(sizeof(FH)*M); int fails=0,tests=0;
  if(getenv("START")){ int st=atoi(getenv("START")); for(int k=0;k<st;k++)step(NULL); }   /* START=n: roda n quadros antes de comecar a varredura (para varrer so uma janela, ex.: leitura do CD) */
  for(int i=0;i<total/every;i++){
    for(int k=0;k<every;k++)step(NULL);
    if(getenv("MID"))step_partial(i);
    gid(g,sizeof g); uint64_t K=psx_frame_count();
    if(psx_state_save(path,g)){ printf("FALHA ao salvar no quadro %llu: %s\n",(unsigned long long)K,psx_last_error()); return 1; }
    uint32_t c0=psx_state_crc(); spu_test_take_hash();
    for(int k=0;k<M;k++)step(&A[k]);
    uint32_t cA=psx_state_crc();
    int r=psx_state_load(path,g); if(r){ printf("FALHA ao carregar no quadro %llu: %d %s\n",(unsigned long long)K,r,psx_last_error()); return 1; }
    spu_test_take_hash();
    if(psx_state_crc()!=c0){ printf("FALHA ida e volta (quadro %llu): CRC apos carregar difere do CRC no salvamento\n",(unsigned long long)K); fails++; }
    if(psx_frame_count()!=K){ printf("FALHA contador de quadros (%llu != %llu)\n",(unsigned long long)psx_frame_count(),(unsigned long long)K); fails++; }
    for(int k=0;k<M;k++)step(&B[k]);
    fails+=cmp(A,B,M,"determinismo",(int)K); tests++;
    if(psx_state_crc()!=cA){ printf("FALHA estado final difere (quadro %llu)\n",(unsigned long long)K); fails++; } }
  printf("%s: %d pontos de salvamento testados (%d quadros cada), %d falhas\n",fails?"RESULTADO FALHOU":"OK",tests,M,fails); return fails?1:0; }

static int mode_rec(char**argv){
  int K=atoi(argv[4]),M=atoi(argv[5]); char g[64]; for(int i=0;i<K;i++)step(NULL); gid(g,sizeof g);
  if(psx_state_save(argv[6],g)){ printf("salvar: %s\n",psx_last_error()); return 1; }
  spu_test_take_hash(); FH*A=malloc(sizeof(FH)*M); for(int k=0;k<M;k++)step(&A[k]);
  FILE*f=fopen(argv[7],"wb"); uint32_t c0=0; fwrite(A,sizeof(FH),M,f); fclose(f); (void)c0; printf("gravado: %d quadros a partir do %d\n",M,K); return 0; }
static int mode_rep(char**argv){
  int K=atoi(argv[4]),M=atoi(argv[5]); char g[64]; gid(g,sizeof g);
  /* processo novo: so BIOS+disco, sem rodar nada antes (o estado carregado e que manda) */
  int r=psx_state_load(argv[6],g); if(r){ printf("carregar: %d %s\n",r,psx_last_error()); return 1; }
  spu_test_take_hash(); FH*B=malloc(sizeof(FH)*M),*A=malloc(sizeof(FH)*M); for(int k=0;k<M;k++)step(&B[k]);
  FILE*f=fopen(argv[7],"rb"); if(!f||fread(A,sizeof(FH),M,f)!=(size_t)M){ printf("hashes?\n"); return 1; } fclose(f);
  int fl=cmp(A,B,M,"outro processo",K); printf("%s: outro processo carregou o estado do quadro %d e rodou %d quadros\n",fl?"RESULTADO FALHOU":"OK",K,M); return fl?1:0; }

/* ---------- testes de erro ---------- */
static uint8_t* slurp(const char*p,size_t*n){ FILE*f=fopen(p,"rb"); if(!f)return NULL; fseek(f,0,SEEK_END); *n=ftell(f); fseek(f,0,SEEK_SET); uint8_t*b=malloc(*n); fread(b,1,*n,f); fclose(f); return b; }
static void spit(const char*p,const uint8_t*b,size_t n){ FILE*f=fopen(p,"wb"); fwrite(b,1,n,f); fclose(f); }
static uint32_t g32(const uint8_t*p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24); }
static void p32(uint8_t*p,uint32_t v){ p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24; }
static int expect(const char*what,int got,int want,uint32_t c_before){
  uint32_t c=psx_state_crc(); int ok=(got==want)&&(c==c_before);
  printf("%s %-46s retorno %d (esperado %d), console %s  [%s]\n",ok?"ok  ":"FALHA",what,got,want,c==c_before?"intacto":"ALTERADO",psx_last_error()); return ok?0:1; }
static int mode_err(char**argv){
  (void)argv; int fails=0; for(int i=0;i<500;i++)step(NULL);
  char g[64]; gid(g,sizeof g); const char*P="/tmp/ss_err.state",*Q="/tmp/ss_err2.state";
  if(psx_state_save(P,g)){ printf("salvar: %s\n",psx_last_error()); return 1; }
  for(int i=0;i<40;i++)step(NULL); uint32_t cb=psx_state_crc();
  fails+=expect("jogo diferente",psx_state_load(P,"OUTRO-JOGO"),-5,cb);
  fails+=expect("arquivo inexistente",psx_state_load("/tmp/nao_existe.state",g),-2,cb);
  size_t n; uint8_t*b=slurp(P,&n);
  { uint8_t*t=malloc(n); memcpy(t,b,n); t[0]='X'; spit(Q,t,n); free(t); fails+=expect("magica errada",psx_state_load(Q,g),-3,cb); }
  { spit(Q,b,n-100); fails+=expect("arquivo truncado",psx_state_load(Q,g),-7,cb); }
  { uint8_t*t=malloc(n); memcpy(t,b,n); t[n-50]^=0x5a; spit(Q,t,n); free(t); fails+=expect("byte corrompido no estado (CRC)",psx_state_load(Q,g),-7,cb); }
  { uint8_t*t=malloc(n); memcpy(t,b,n); p32(t+8,99); spit(Q,t,n); free(t); fails+=expect("versao do arquivo desconhecida",psx_state_load(Q,g),-4,cb); }
  { uint8_t*t=malloc(n); memcpy(t,b,n); p32(t+56,g32(t+56)^1); spit(Q,t,n); free(t); fails+=expect("BIOS diferente",psx_state_load(Q,g),-6,cb); }
  { /* CRC e tamanhos validos, mas o conteudo e curto demais: a aplicacao falha no meio e o console tem que voltar ao que era */
    uint32_t hdr=g32(b+12),thb=g32(b+40),raw=g32(b+44),comp=g32(b+48); uLongf rn=raw; uint8_t*r=malloc(raw); uncompress(r,&rn,b+hdr+thb,comp);
    uint32_t nraw=raw*3/5; uLongf bound=compressBound(nraw); uint8_t*cz=malloc(bound); uLongf cn=bound; compress2(cz,&cn,r,nraw,1);
    uint8_t*t=malloc(hdr+thb+cn); memcpy(t,b,hdr+thb); memcpy(t+hdr+thb,cz,cn); p32(t+44,nraw); p32(t+48,(uint32_t)cn); p32(t+52,crc32(0L,r,nraw)); spit(Q,t,hdr+thb+cn);
    fails+=expect("estado curto (restauracao automatica)",psx_state_load(Q,g),-9,cb); free(t); free(cz); free(r); }
  { /* mesmo arquivo bom ainda carrega depois de todas as falhas */
    int r=psx_state_load(P,g); printf("%s carregamento correto depois das falhas: %d\n",r==0?"ok  ":"FALHA",r); fails+=r!=0; }
  { uint64_t info[4]; char gg[64]; int r=psx_state_info(P,info,gg,sizeof gg); static uint32_t th[PSX_STATE_THUMB_W*PSX_STATE_THUMB_H]; int tn=psx_state_thumb(P,th,PSX_STATE_THUMB_W*PSX_STATE_THUMB_H);
    int ok=r==0&&info[2]==PSX_STATE_THUMB_W&&info[3]==PSX_STATE_THUMB_H&&!strcmp(gg,g)&&tn==PSX_STATE_THUMB_W*PSX_STATE_THUMB_H; int nz=0; for(int i=0;i<tn&&tn>0;i++)if((th[i]&0xffffff))nz++;
    printf("%s info/miniatura: ret=%d quadros=%llu miniatura %llux%llu pixels nao pretos=%d id=%s\n",ok?"ok  ":"FALHA",r,(unsigned long long)info[1],(unsigned long long)info[2],(unsigned long long)info[3],nz,gg); fails+=!ok; }
  printf("%s\n",fails?"RESULTADO FALHOU":"OK: todos os testes de erro passaram"); return fails?1:0; }

int main(int argc,char**argv){
  if(argc<4){ fprintf(stderr,"uso: %s bios disco|- modo ...\n",argv[0]); return 1; }
  if(setup(argv[1],argv[2]))return 2;
  const char*m=argv[3];
  if(!strcmp(m,"rec"))return mode_rec(argv); if(!strcmp(m,"rep"))return mode_rep(argv); if(!strcmp(m,"err"))return mode_err(argv);
  return mode_det(argc,argv); }
