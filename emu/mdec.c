/* MDEC do PS1 (decodificador de macroblocos MPEG-like usado nas FMVs/STR).
   Fase 2: implementa os comandos 1 (decode), 2 (tabela de quantizacao) e 3 (tabela de escala/IDCT),
   saidas 4/8/15/24 bits, ordem de blocos Cr,Cb,Y1..Y4, e FIFO de saida lida pelo DMA1.
   Referencia: psx-spx "MDEC Decompression". */
#include "emu.h"
#include <string.h>
#include <stdio.h>

static const uint8_t zigzag[64]={0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
  35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};

static uint8_t  qt_y[64], qt_c[64];
static int16_t  scale[64];
enum{ST_IDLE,ST_DECODE,ST_QUANT,ST_SCALE};
static int st=ST_IDLE; static uint32_t remain; static int depth,is_signed,bit15;
static uint32_t cmdword, qwords, qgot; static uint8_t qbuf[128]; static uint32_t sgot;
/* estado do bloco em decodificacao */
static int blk_no, blk_wait_dc, blk_k, blk_qs; static int32_t blk[64]; static int blk_done_flag;
static int16_t cr_blk[64], cb_blk[64], y_blk[4][64];
/* FIFO de saida */
#define OUT_CAP (1<<21)
static uint8_t outbuf[OUT_CAP]; static uint32_t out_w,out_r;
/* tempo de decodificacao (ciclos de CPU): o DMA1 real so termina depois que o MDEC produziu os dados */
#define BLOCK_CYCLES 448
static uint64_t g_now,mdec_busy;
#define RQ 4096
static uint64_t rq_t[RQ]; static uint32_t rq_end[RQ]; static unsigned rq_h,rq_n;   /* fila: instante em que a saida ate 'rq_end' (bytes) fica pronta */
void mdec_set_time(uint64_t t){ g_now=t; }
static void mark_ready(int blocks){ if(mdec_busy<g_now)mdec_busy=g_now; mdec_busy+=(uint64_t)blocks*BLOCK_CYCLES; if(rq_n<RQ){ unsigned i=(rq_h+rq_n)%RQ; rq_t[i]=mdec_busy; rq_end[i]=out_w; rq_n++; } }
/* palavras ja prontas (liberadas pelo tempo) */
uint32_t mdec_ready_words(uint64_t now){ uint32_t ready=out_r; for(unsigned k=0;k<rq_n;k++){ unsigned i=(rq_h+k)%RQ; if(rq_t[i]<=now)ready=rq_end[i]; else break; } return ready>out_r?(ready-out_r)/4:0; } static int enable_in=0,enable_out=0;

unsigned g_mh[256];
void mdec_reset(void){ rq_h=rq_n=0; mdec_busy=0; st=ST_IDLE; remain=0; out_w=out_r=0; blk_no=0; blk_wait_dc=1; cmdword=0; memset(qt_y,1,64); memset(qt_c,1,64); }

static inline int clampi(int v,int lo,int hi){ return v<lo?lo:v>hi?hi:v; }
static void out_byte(uint8_t b){ if(out_w<OUT_CAP)outbuf[out_w++]=b; }

/* A tabela de escala enviada pelo jogo (cmd 3) e a base DCT ortonormal x 65536 (0x5A82 = 0.3536*65536),
   logo cada passada divide por 0x10000 e um bloco so-DC com coeficiente c vira pixel c/8. */
unsigned g_ovf,g_underrun,g_cmds,g_badcmd;
static void idct(int32_t*b,int16_t*dst){
  /* mesma conta de antes, mas pula os termos com coeficiente zero (contribuem 0): resultado identico, bem mais rapido em blocos esparsos */
  int32_t tmp[64];
  for(int y=0;y<8;y++){ int zs[8],nz=0; for(int z=0;z<8;z++)if(b[y+z*8])zs[nz++]=z;
    for(int x=0;x<8;x++){ int64_t sum=0; for(int k=0;k<nz;k++)sum+=(int64_t)b[y+zs[k]*8]*scale[x+zs[k]*8]; tmp[x+y*8]=(int32_t)((sum+0x8000)>>16); } }
  for(int y=0;y<8;y++){ int zs[8],nz=0; for(int z=0;z<8;z++)if(tmp[y+z*8])zs[nz++]=z;
    for(int x=0;x<8;x++){ int64_t sum=0; for(int k=0;k<nz;k++)sum+=(int64_t)tmp[y+zs[k]*8]*scale[x+zs[k]*8]; int32_t v=(int32_t)((sum+0x8000)>>16); if(v>255||v<-256)g_ovf++; dst[x+y*8]=(int16_t)clampi(v,-128,127); } }
}

static void emit_macroblock(void){
  int dr[64],dg[64],db[64];   /* parcelas de croma: dependem so de (cr,cb), calculadas 1x por amostra de croma em vez de 4x por pixel */
  for(int i=0;i<64;i++){ int cr=cr_blk[i],cb=cb_blk[i]; dr[i]=(int)((1.402f*cr)); dg[i]=(int)((-0.3437f*cb)+(-0.7143f*cr)); db[i]=(int)((1.772f*cb)); }
  for(int y=0;y<16;y++)for(int x=0;x<16;x++){
    int yy=y_blk[(y>>3)*2+(x>>3)][(x&7)+(y&7)*8]; int ci=(x>>1)+(y>>1)*8;
    int r=yy+dr[ci], g=yy+dg[ci], b=yy+db[ci];
    r=clampi(r,-128,127); g=clampi(g,-128,127); b=clampi(b,-128,127);
    if(!is_signed){ r+=128; g+=128; b+=128; }
    if(depth==3){ uint16_t p=(uint16_t)(((r>>3)&31)|(((g>>3)&31)<<5)|(((b>>3)&31)<<10)|(bit15?0x8000:0)); out_byte(p&0xff); out_byte(p>>8); }
    else { out_byte((uint8_t)r); out_byte((uint8_t)g); out_byte((uint8_t)b); }
  }
}
static void emit_mono(int16_t*yb){
  if(depth==1){ for(int i=0;i<64;i++){ int v=yb[i]; if(!is_signed)v+=128; out_byte((uint8_t)clampi(v,0,255)); } }
  else { for(int i=0;i<64;i+=2){ int a=yb[i],b=yb[i+1]; if(!is_signed){a+=128;b+=128;} a=clampi(a,0,255)>>4; b=clampi(b,0,255)>>4; out_byte((uint8_t)(a|(b<<4))); } }
}

/* um bloco terminou: faz IDCT e roteia */
static void block_finished(void){
  int16_t res[64];
  const uint8_t*qt; (void)qt;
  idct(blk,res);
  int color=(depth>=2);
  if(color){
    if(blk_no==0)memcpy(cr_blk,res,sizeof res);
    else if(blk_no==1)memcpy(cb_blk,res,sizeof res);
    else memcpy(y_blk[blk_no-2],res,sizeof res);
    blk_no++;
    if(blk_no==6){ emit_macroblock(); mark_ready(6); blk_no=0; }
  } else { emit_mono(res); mark_ready(1); }
  blk_wait_dc=1;
}

static void push_halfword(uint16_t hw){
  const uint8_t*qt=(depth>=2&&blk_no<2)?qt_c:qt_y;
  if(blk_wait_dc){
    if(hw==0xFE00)return;                   /* padding entre blocos/ao fim do fluxo: o MDEC ignora FE00h onde esperaria o DC */
    memset(blk,0,sizeof blk); blk_qs=(hw>>10)&0x3f; int dc=(int16_t)(hw<<6)>>6;
    blk[0]=clampi(dc*qt[0],-0x400,0x3ff);
    if(blk_qs==0)blk[0]=clampi(dc*2,-0x400,0x3ff);
    blk_k=0; blk_wait_dc=0; return; }
  if(hw==0xFE00){ block_finished(); return; }
  blk_k+=((hw>>10)&0x3f)+1;
  if(blk_k>63)return;                      /* ignora ate o marcador de fim */
  int v=(int16_t)(hw<<6)>>6; int val;
  if(blk_qs==0)val=v*2; else val=(v*qt[blk_k]*blk_qs+4)/8;
  val=clampi(val,-0x400,0x3ff);
  blk[zigzag[blk_k]]=val;
}

extern uint64_t frames;
void mdec_write_word(uint32_t w){
  static int dbg=-1; if(dbg<0)dbg=getenv("MDECDBG")?1:0;
  if(dbg){ static int n=0; if(st==ST_IDLE&&n++<60)fprintf(stderr,"[MDEC] f%llu cmd %08x\n",(unsigned long long)frames,w); }
  switch(st){
   case ST_IDLE:{
     int cmd=w>>29; cmdword=w; { extern uint64_t frames; if(cmd==1)g_mh[(frames/100)&255]++; } g_cmds++; if(cmd==0||cmd>3)g_badcmd++;
     if(cmd==1){ st=ST_DECODE; remain=w&0xffff; depth=(w>>27)&3; is_signed=(w>>26)&1; bit15=(w>>25)&1; blk_no=0; blk_wait_dc=1; if(remain==0)st=ST_IDLE; }
     else if(cmd==2){ st=ST_QUANT; qwords=(w&1)?32:16; qgot=0; }
     else if(cmd==3){ st=ST_SCALE; sgot=0; }
     /* outros comandos: so mudam o status */
     break; }
   case ST_DECODE:
     push_halfword(w&0xffff); push_halfword(w>>16);
     if(--remain==0)st=ST_IDLE; break;
   case ST_QUANT:
     memcpy(qbuf+qgot*4,&w,4); qgot++;
     if(qgot==qwords){ memcpy(qt_y,qbuf,64); if(qwords==32)memcpy(qt_c,qbuf+64,64); st=ST_IDLE; } break;
   case ST_SCALE:
     scale[sgot*2]=(int16_t)(w&0xffff); scale[sgot*2+1]=(int16_t)(w>>16); sgot++;
     if(sgot==32)st=ST_IDLE; break; }
}

uint32_t mdec_read_word(void){
  uint32_t w=0; if(out_r+4>out_w)g_underrun++; if(out_r+4<=out_w){ memcpy(&w,outbuf+out_r,4); out_r+=4; while(rq_n&&rq_end[rq_h]<=out_r){ rq_h=(rq_h+1)%RQ; rq_n--; } if(out_r>=out_w){ out_r=out_w=0; rq_h=rq_n=0; } } return w; }

void mdec_control(uint32_t v){
  if(v&0x80000000u){ int e1=enable_in,e2=enable_out; mdec_reset(); enable_in=e1; enable_out=e2; }
  enable_in=(v>>30)&1; enable_out=(v>>29)&1; }

uint32_t mdec_status_get(void){
  uint32_t s=0; int empty=(out_r>=out_w);
  if(empty)s|=0x80000000u; else s|=(1u<<27);
  if(st!=ST_IDLE||g_now<mdec_busy)s|=(1u<<29);
  s|=(1u<<28);                                   /* pronto para receber dados */
  s|=((cmdword>>27)&0xf)<<23;                    /* profundidade/sinal/bit15 do ultimo comando de decode */
  s|=(blk_no&7)<<16;
  s|=(st==ST_IDLE)?0xffffu:((remain-1)&0xffff);
  return s; }

void mdec_stats(void){ for(int i=0;i<256;i++)if(g_mh[i])fprintf(stderr,"[MH] %d:%u ",i*100,g_mh[i]); fprintf(stderr,"\n"); fprintf(stderr,"[MDECSTAT] cmds=%u badcmd=%u idct_overflow=%u fifo_underrun=%u\n",g_cmds,g_badcmd,g_ovf,g_underrun); }

/* save state: decodificador + FIFO de saida (so a parte usada do buffer de 2 MB) + fila de tempo do DMA1 */
void mdec_ss(SS*s){ ss_tag(s,"MDEC");
  SSV(s,st); SSV(s,remain); SSV(s,depth); SSV(s,is_signed); SSV(s,bit15); SSV(s,cmdword); SSV(s,qwords); SSV(s,qgot); SSA(s,qbuf); SSV(s,sgot);
  SSV(s,blk_no); SSV(s,blk_wait_dc); SSV(s,blk_k); SSV(s,blk_qs); SSA(s,blk); SSV(s,blk_done_flag); SSA(s,cr_blk); SSA(s,cb_blk); SSA(s,y_blk);
  SSA(s,qt_y); SSA(s,qt_c); SSA(s,scale); SSV(s,enable_in); SSV(s,enable_out); SSV(s,g_now); SSV(s,mdec_busy);
  SSA(s,rq_t); SSA(s,rq_end); SSV(s,rq_h); SSV(s,rq_n); SSV(s,out_w); SSV(s,out_r);
  if(s->rd&&(out_w>OUT_CAP||out_r>out_w||rq_n>RQ||rq_h>=RQ||st<0||st>ST_SCALE)){ s->err=1; out_w=out_r=0; rq_h=rq_n=0; st=ST_IDLE; return; }
  ss_raw(s,outbuf,out_w); }
uint32_t mdec_out_words(void){ return (out_w-out_r)/4; }

void mdec_dbg(void){ fprintf(stderr,"[Q] n=%u h=%u t0=%llu end0=%u out_r=%u out_w=%u busy=%llu now=%llu st=%d remain=%u\n",rq_n,rq_h,(unsigned long long)(rq_n?rq_t[rq_h]:0),rq_n?rq_end[rq_h]:0,out_r,out_w,(unsigned long long)mdec_busy,(unsigned long long)g_now,st,remain); }
