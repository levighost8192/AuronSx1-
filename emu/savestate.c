/* Save state do nucleo: serializa TODO o estado do console (CPU/GTE, RAM, barramento/DMA/timers, GPU, SPU, CD-ROM, SIO/cartao, MDEC, XA) num arquivo.
 *
 * Arquivo (little-endian):
 *    0  "AURSTATE"  (8)
 *    8  u32 versao do formato do arquivo        12 u32 tamanho do cabecalho (inicio da miniatura)
 *   16  u64 data/hora (unix)                    24 u64 quadros emulados
 *   32  u32 miniatura largura                   36 u32 miniatura altura          40 u32 bytes da miniatura (ARGB 8888)
 *   44  u32 tamanho bruto do estado             48 u32 tamanho comprimido        52 u32 CRC32 do estado bruto
 *   56  u32 CRC32 da BIOS                       60 u32 versao da estrutura do estado (SS_LAYOUT)
 *   64  char[48] identificador do jogo (serial ou nome)      112 reservado
 *  128  miniatura, depois o estado comprimido (zlib)
 * Carregar so mexe no console depois de conferir magica, versao, jogo, BIOS e CRC; se algo falhar no meio, o estado anterior e restaurado. */
#include "emu.h"
#include "psx.h"
#include <zlib.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>

#define SS_FILE_VER 1u
#define SS_LAYOUT   1u          /* mude quando a ordem/conteudo de qualquer <modulo>_ss mudar */
#define SS_HDR      128u
#define SS_MAX_RAW  (64u<<20)

CPU* psx_cpu(void);
void psx_set_error(const char*msg);

/* ---------------- buffer de serializacao ---------------- */
static int ss_grow(SS*s,size_t need){
  if(s->rd){ s->err=1; return 0; }
  if(s->pos+need<=s->cap)return 1;
  size_t nc=s->cap?s->cap:(1u<<20); while(nc<s->pos+need)nc*=2; if(nc>SS_MAX_RAW){ s->err=1; return 0; }
  uint8_t*nb=(uint8_t*)realloc(s->buf,nc); if(!nb){ s->err=1; return 0; } s->buf=nb; s->cap=nc; return 1; }
void ss_raw(SS*s,void*p,size_t n){
  if(!n)return;
  if(s->rd){ if(s->err||s->pos+n>s->cap){ s->err=1; memset(p,0,n); return; } memcpy(p,s->buf+s->pos,n); s->pos+=n; return; }
  if(s->err||!ss_grow(s,n))return; memcpy(s->buf+s->pos,p,n); s->pos+=n; }
void ss_tag(SS*s,const char*t4){ char t[4]; memcpy(t,t4,4); if(s->rd){ char r[4]; ss_raw(s,r,4); if(memcmp(r,t,4))s->err=1; } else ss_raw(s,t,4); }

static void all_ss(SS*s,CPU*c){
  ss_tag(s,"ASX1");
  cpu_ss(s,c); bus_ss(s,c); gpu_ss(s); spu_ss(s); cd_ss(s); sio_ss(s); mdec_ss(s); xa_ss(s); fastboot_ss(s);
  ss_tag(s,"END_"); }

/* depois de carregar: tudo que e derivado/em cache e nao faz parte do estado e refeito */
static void after_load(CPU*c){ (void)c; cpu_flush_blocks(); gte_ws_reset(); psx_frame_invalidate(); }

/* ---------------- miniatura 4:3 (ARGB, media de area) ---------------- */
static void make_thumb(uint32_t*out){
  static uint32_t fb[1024*512]; int w=0,h=0; psx_frame_rgba(fb,1024,512,&w,&h);
  if(w<1||h<1){ for(int i=0;i<PSX_STATE_THUMB_W*PSX_STATE_THUMB_H;i++)out[i]=0xff000000u; return; }
  for(int y=0;y<PSX_STATE_THUMB_H;y++){ int y0=y*h/PSX_STATE_THUMB_H, y1=(y+1)*h/PSX_STATE_THUMB_H; if(y1<=y0)y1=y0+1; if(y1>h)y1=h;
    for(int x=0;x<PSX_STATE_THUMB_W;x++){ int x0=x*w/PSX_STATE_THUMB_W, x1=(x+1)*w/PSX_STATE_THUMB_W; if(x1<=x0)x1=x0+1; if(x1>w)x1=w;
      uint32_t r=0,g=0,b=0,n=0; for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){ uint32_t p=fb[(size_t)j*w+i]; r+=p&255; g+=(p>>8)&255; b+=(p>>16)&255; n++; }
      if(!n)n=1; out[y*PSX_STATE_THUMB_W+x]=0xff000000u|((r/n)<<16)|((g/n)<<8)|(b/n); } } }   /* entrada: 0xAABBGGRR; saida: 0xAARRGGBB (Bitmap ARGB_8888 do Android) */

static uint32_t bios_crc(CPU*c){ return (uint32_t)crc32(0L,c->bios,0x80000); }
static void put32(uint8_t*p,uint32_t v){ p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24; }
static void put64(uint8_t*p,uint64_t v){ put32(p,(uint32_t)v); put32(p+4,(uint32_t)(v>>32)); }
static uint32_t get32(const uint8_t*p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24); }
static uint64_t get64(const uint8_t*p){ return get32(p)|((uint64_t)get32(p+4)<<32); }

/* le o arquivo inteiro; devolve buffer (free) ou NULL */
static uint8_t* slurp(const char*path,size_t*n){
  FILE*f=fopen(path,"rb"); if(!f)return NULL; fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
  if(sz<(long)SS_HDR||sz>(long)(SS_MAX_RAW+(1u<<20))){ fclose(f); return NULL; }
  uint8_t*b=(uint8_t*)malloc((size_t)sz); if(!b){ fclose(f); return NULL; }
  if(fread(b,1,(size_t)sz,f)!=(size_t)sz){ fclose(f); free(b); return NULL; } fclose(f); *n=(size_t)sz; return b; }

/* ---------------- salvar ---------------- */
int psx_state_save(const char*path,const char*game_id){
  CPU*c=psx_cpu(); if(!c||!c->ram||!c->bios||!path||!*path){ psx_set_error("emulador nao iniciado"); return -1; }
  SS s; memset(&s,0,sizeof s); all_ss(&s,c); if(s.err||!s.buf){ free(s.buf); psx_set_error("sem memoria para salvar o estado"); return -8; }
  uLong rawn=(uLong)s.pos, bound=compressBound(rawn); uint8_t*cb=(uint8_t*)malloc(bound);
  if(!cb){ free(s.buf); psx_set_error("sem memoria para salvar o estado"); return -8; }
  uLongf cn=bound; if(compress2(cb,&cn,s.buf,rawn,2)!=Z_OK){ free(s.buf); free(cb); psx_set_error("falha ao comprimir o estado"); return -8; }
  uint32_t crc=(uint32_t)crc32(0L,s.buf,rawn); free(s.buf);
  static uint32_t th[PSX_STATE_THUMB_W*PSX_STATE_THUMB_H]; make_thumb(th); uint32_t thb=sizeof th;
  uint8_t hd[SS_HDR]; memset(hd,0,sizeof hd); memcpy(hd,"AURSTATE",8);
  put32(hd+8,SS_FILE_VER); put32(hd+12,SS_HDR); put64(hd+16,(uint64_t)time(NULL)); put64(hd+24,frames);
  put32(hd+32,PSX_STATE_THUMB_W); put32(hd+36,PSX_STATE_THUMB_H); put32(hd+40,thb);
  put32(hd+44,(uint32_t)rawn); put32(hd+48,(uint32_t)cn); put32(hd+52,crc); put32(hd+56,bios_crc(c)); put32(hd+60,SS_LAYOUT);
  { const char*g=game_id?game_id:""; size_t k=strlen(g); if(k>47)k=47; memcpy(hd+64,g,k); }
  char tmp[1100]; snprintf(tmp,sizeof tmp,"%s.tmp",path);
  FILE*f=fopen(tmp,"wb"); int ok=f!=NULL;
  if(ok)ok=fwrite(hd,1,sizeof hd,f)==sizeof hd&&fwrite(th,1,thb,f)==thb&&fwrite(cb,1,cn,f)==cn&&fflush(f)==0;
  if(f){ if(ok)fsync(fileno(f)); fclose(f); } free(cb);
  if(!ok){ remove(tmp); psx_set_error("nao consegui gravar o arquivo do estado (sem espaco ou sem permissao)"); return -8; }
  if(rename(tmp,path)!=0){ remove(tmp); psx_set_error("nao consegui gravar o arquivo do estado"); return -8; }
  return 0; }

/* ---------------- ler cabecalho (sem tocar no console) ---------------- */
typedef struct{ uint64_t t,frames; uint32_t tw,th,thb,raw,comp,crc,bios,layout,ver,hdr; char gid[49]; } Hdr;
/* b = inicio do arquivo (pelo menos o cabecalho), n = tamanho TOTAL do arquivo */
static int parse_hdr(const uint8_t*b,size_t n,Hdr*h){
  if(n<SS_HDR||memcmp(b,"AURSTATE",8))return -3;
  h->ver=get32(b+8); h->hdr=get32(b+12); h->t=get64(b+16); h->frames=get64(b+24); h->tw=get32(b+32); h->th=get32(b+36); h->thb=get32(b+40);
  h->raw=get32(b+44); h->comp=get32(b+48); h->crc=get32(b+52); h->bios=get32(b+56); h->layout=get32(b+60); memcpy(h->gid,b+64,48); h->gid[48]=0;
  if(h->ver!=SS_FILE_VER||h->layout!=SS_LAYOUT)return -4;
  if(h->hdr<SS_HDR||(uint64_t)h->hdr+h->thb+h->comp!=n||h->raw==0||h->raw>SS_MAX_RAW||h->thb!=h->tw*h->th*4u)return -7;
  return 0; }

/* carregar */
int psx_state_load(const char*path,const char*game_id){
  CPU*c=psx_cpu(); if(!c||!c->ram||!c->bios||!path||!*path){ psx_set_error("emulador nao iniciado"); return -1; }
  size_t n=0; uint8_t*fb=slurp(path,&n); if(!fb){ psx_set_error("nao consegui abrir o arquivo do estado"); return -2; }
  Hdr h; int r=parse_hdr(fb,n,&h);
  if(r==-3){ free(fb); psx_set_error("arquivo de estado invalido"); return -3; }
  if(r==-4){ free(fb); psx_set_error("estado salvo por uma versao incompativel do emulador"); return -4; }
  if(r){ free(fb); psx_set_error("arquivo de estado corrompido"); return -7; }
  if(game_id&&*game_id&&strncmp(game_id,h.gid,47)){ free(fb); psx_set_error("este estado e de outro jogo"); return -5; }
  if(h.bios!=bios_crc(c)){ free(fb); psx_set_error("este estado foi salvo com outra BIOS"); return -6; }
  uint8_t*raw=(uint8_t*)malloc(h.raw); if(!raw){ free(fb); psx_set_error("sem memoria para carregar o estado"); return -8; }
  uLongf rn=h.raw; int zr=uncompress(raw,&rn,fb+h.hdr+h.thb,h.comp); free(fb);
  if(zr!=Z_OK||rn!=h.raw||(uint32_t)crc32(0L,raw,rn)!=h.crc){ free(raw); psx_set_error("arquivo de estado corrompido"); return -7; }
  /* copia de seguranca do estado atual (para desfazer se a aplicacao falhar no meio) */
  SS bak; memset(&bak,0,sizeof bak); all_ss(&bak,c); if(bak.err){ free(bak.buf); free(raw); psx_set_error("sem memoria para carregar o estado"); return -8; }
  SS s; memset(&s,0,sizeof s); s.rd=1; s.buf=raw; s.cap=rn; all_ss(&s,c);
  if(s.err||s.pos!=s.cap){
    SS rb; memset(&rb,0,sizeof rb); rb.rd=1; rb.buf=bak.buf; rb.cap=bak.pos; all_ss(&rb,c); after_load(c);
    free(raw); free(bak.buf); psx_set_error("estado incompativel com este emulador (nada foi alterado)"); return -9; }
  free(raw); free(bak.buf); after_load(c); return 0; }

/* so para testes/depuracao: CRC32 do estado serializado inteiro (0 em caso de erro) */
uint32_t psx_state_crc(void){ CPU*c=psx_cpu(); SS s; memset(&s,0,sizeof s); all_ss(&s,c); uint32_t r=s.err?0:(uint32_t)crc32(0L,s.buf,(uLong)s.pos); free(s.buf); return r; }

/* ---------------- consulta (para a interface): le so o cabecalho e a miniatura, nao o estado inteiro ---------------- */
static uint8_t* read_head(const char*path,size_t*total,size_t*got){
  FILE*f=fopen(path,"rb"); if(!f)return NULL; fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
  if(sz<(long)SS_HDR||sz>(long)(SS_MAX_RAW+(1u<<20))){ fclose(f); return NULL; }
  size_t want=(size_t)sz<(SS_HDR+(1u<<19))?(size_t)sz:(SS_HDR+(1u<<19)); uint8_t*b=(uint8_t*)malloc(want); if(!b){ fclose(f); return NULL; }
  size_t g=fread(b,1,want,f); fclose(f); if(g<SS_HDR){ free(b); return NULL; } *total=(size_t)sz; *got=g; return b; }
/* 0 = ok. info[0]=data (unix), info[1]=quadros, info[2]=largura da miniatura, info[3]=altura. gid recebe o identificador do jogo. */
int psx_state_info(const char*path,uint64_t*info,char*gid,int gidn){
  size_t tot=0,got=0; uint8_t*b=read_head(path,&tot,&got); if(!b)return -2; Hdr h; int r=parse_hdr(b,tot,&h);
  if(r==0){ if(info){ info[0]=h.t; info[1]=h.frames; info[2]=h.tw; info[3]=h.th; } if(gid&&gidn>0)snprintf(gid,gidn,"%s",h.gid); }
  free(b); return r; }
/* copia a miniatura ARGB para out (cap = quantidade de pixels); devolve a quantidade copiada ou <0 */
int psx_state_thumb(const char*path,uint32_t*out,int cap){
  size_t tot=0,got=0; uint8_t*b=read_head(path,&tot,&got); if(!b)return -2; Hdr h; int r=parse_hdr(b,tot,&h);
  if(r==0){ int px=(int)(h.tw*h.th); if(px>cap||(size_t)h.hdr+h.thb>got){ r=-1; } else { memcpy(out,b+h.hdr,(size_t)px*4); r=px; } }
  free(b); return r; }
