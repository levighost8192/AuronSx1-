/* SPU do PS1: 24 vozes ADPCM, ADSR, pitch, volumes; saida estereo 44,1 kHz em buffer circular (sem reverb). */
#include "emu.h"
#include <string.h>
#include <stdlib.h>
static uint8_t ram[512*1024]; static uint16_t reg[0x200]; static uint32_t taddr=0;
enum{ATK,DEC,SUS,REL};
typedef struct{int on,phase,ecnt;int32_t env;uint32_t pos;int16_t buf[56];uint8_t flg[2];uint32_t addr,rep;int16_t old,older;int endx;}V;
static V v[24]; static uint32_t endx_bits=0;
/* ---- IRQ do SPU (reg 0x1f801da4 = endereco; SPUCNT bit6 = habilita; SPUSTAT bit6 = flag) ----
   O hardware dispara quando o SPU acessa a RAM de som no endereco do IRQ: leitura de bloco ADPCM de voz,
   escrita nos buffers de captura (0x000-0xFFF) ou transferencia manual/DMA. O jogo CTR usa isso sobre o buffer de captura do CD. */
static int irq_flag=0, irq_req=0; static uint32_t cap_idx=0; static uint64_t spu_t=0;
static inline int irq_en(void){ return (reg[(0x1daa-0x1c00)>>1]&0x40)!=0; }
static inline uint32_t irq_addr(void){ return ((uint32_t)reg[(0x1da4-0x1c00)>>1]*8)&0x7fff8; }
static inline void irq_hit(void){ if(!irq_flag){ irq_flag=1; irq_req=1; } }
static inline void chk_addr(uint32_t a){ if(irq_en()&&((a&0x7fffe)==irq_addr()))irq_hit(); }
static inline void chk_range(uint32_t a,uint32_t n){ if(irq_en()){ uint32_t t=irq_addr(); a&=0x7fff0; if(t>=a&&t<a+n)irq_hit(); } }
static const int f0[5]={0,60,115,98,122}, f1[5]={0,0,-52,-55,-60};
static void dec_block(V*x,int16_t*out,uint8_t*flag){
  chk_range(x->addr,16); const uint8_t*b=ram+(x->addr&0x7fff0); int sh=b[0]&15,ft=(b[0]>>4)&7; if(sh>12)sh=9; if(ft>4)ft=4; uint8_t fl=b[1]; *flag=fl;
  if(fl&4)x->rep=x->addr&0x7fff0;
  for(int i=0;i<28;i++){ int nib=(i&1)?(b[2+i/2]>>4):(b[2+i/2]&15); int s=(int16_t)(nib<<12)>>sh;
    s+=(x->old*f0[ft]+x->older*f1[ft]+32)>>6; if(s>32767)s=32767; if(s<-32768)s=-32768; x->older=x->old;x->old=(int16_t)s; out[i]=(int16_t)s; }
  if(fl&1){ if(fl&2)x->addr=x->rep; else x->addr+=16; } else x->addr+=16; }
static void keyon(int n){
  V*x=&v[n]; memset(x,0,sizeof *x); x->on=1;x->phase=ATK;x->env=0;x->ecnt=1; x->addr=(uint32_t)reg[n*8+3]*8;
  dec_block(x,x->buf,&x->flg[0]); dec_block(x,x->buf+28,&x->flg[1]); endx_bits&=~(1u<<n); if(x->flg[0]&1)endx_bits|=1u<<n; }
static void keyoff(int n){ if(v[n].on)v[n].phase=REL; }
static void env_step(V*x,int n){
  uint16_t a1=reg[n*8+4],a2=reg[n*8+5]; int ex,dc,sh,st;
  switch(x->phase){
   case ATK: ex=a1>>15;dc=0;sh=(a1>>10)&31;st=7-((a1>>8)&3);break;
   case DEC: ex=1;dc=1;sh=(a1>>4)&15;st=-8;break;
   case SUS: ex=a2>>15;dc=(a2>>14)&1;sh=(a2>>8)&31;st=(a2>>6)&3;st=dc?-8+st:7-st;break;
   default:  ex=(a2>>5)&1;dc=1;sh=a2&31;st=-8; }
  int cyc=1<<(sh>11?sh-11:0); int sv=st*(1<<(sh<11?11-sh:0));
  if(ex&&dc)sv=(int)(((int64_t)sv*x->env)>>15); if(ex&&!dc&&x->env>0x6000)cyc*=4;
  if(--x->ecnt>0)return; x->ecnt=cyc;
  x->env+=sv; if(x->env<0)x->env=0; if(x->env>0x7fff)x->env=0x7fff;
  if(x->phase==ATK&&x->env>=0x7fff)x->phase=DEC;
  else if(x->phase==DEC&&x->env<=(((a1&15)+1)<<11))x->phase=SUS;
  else if(x->phase==REL&&x->env<=0){x->on=0;x->env=0;} }
static inline int vol(uint16_t r){ if(r&0x8000)return 0x3fff; return ((int32_t)((uint32_t)r<<17))>>17; }
/* ---- REVERB (algoritmo padrao do PS1) ----
   Roda a 22,05 kHz: a entrada (vozes com EON + CD se SPUCNT bit2) e reduzida de 44,1 para 22,05 kHz com FIR de 39 taps,
   processada pela rede (4 IIR de reflexao, 4 comb, 2 all-pass) na area de trabalho que termina no fim da RAM (a partir de mBASE) e
   a saida e reamostrada de volta com o mesmo FIR (insercao de zeros, ganho 2). Registradores 0x1DC0-0x1DFE em unidades de 8 bytes. */
static const int rv_c[39]={-1,0,2,0,-10,0,35,0,-103,0,266,0,-616,0,1332,0,-2960,0,10246,16384,10246,0,-2960,0,1332,0,-616,0,266,0,-103,0,35,0,-10,0,2,0,-1};
static int16_t rv_in[2][39], rv_up[2][39]; static int rv_ip=0, rv_upp=0, rv_phase=0; static uint32_t rv_cur=0; static int rv_dirty=0;
static inline int clamp16(int64_t v){ return v>32767?32767:v<-32768?-32768:(int)v; }
static inline int rvu(uint32_t a){ return reg[(a-0x1c00)>>1]; }          /* valor bruto (16 bits sem sinal) */
static inline int rvs(uint32_t a){ return (int16_t)reg[(a-0x1c00)>>1]; }   /* valor com sinal */
static inline uint32_t rv_base(void){ return ((uint32_t)reg[(0x1da2-0x1c00)>>1]*4)&0x3ffff; }
static inline uint32_t rv_addr(int regv,int woff){      /* endereco (em palavras de 16 bits) dentro da area de trabalho, com wrap */
  uint32_t base=rv_base(); int64_t size=0x40000-(int64_t)base; if(size<=0)return 0;
  int64_t rel=((int64_t)rv_cur-(int64_t)base)+(int64_t)regv*4+woff; rel%=size; if(rel<0)rel+=size; return (uint32_t)(base+rel); }
static inline int rv_rd(int regv,int woff){ uint32_t a=rv_addr(regv,woff)*2; return (int16_t)(ram[a]|(ram[a+1]<<8)); }
static inline void rv_wr(int regv,int v){ uint32_t a=rv_addr(regv,0)*2; ram[a]=v&255; ram[a+1]=(v>>8)&255; }
static void rv_net(int inL,int inR,int*oL,int*oR){
  int vWALL=rvs(0x1dce),vIIR=rvs(0x1dc4),vLIN=rvs(0x1dfc),vRIN=rvs(0x1dfe),vA1=rvs(0x1dd0),vA2=rvs(0x1dd2);
  int vC1=rvs(0x1dc6),vC2=rvs(0x1dc8),vC3=rvs(0x1dca),vC4=rvs(0x1dcc), dA1=rvu(0x1dc0),dA2=rvu(0x1dc2);
  int Lin=clamp16(((int64_t)inL*vLIN)>>15), Rin=clamp16(((int64_t)inR*vRIN)>>15);
  int mLS=rvu(0x1dd4),mRS=rvu(0x1dd6),dLS=rvu(0x1de0),dRS=rvu(0x1de2),mLD=rvu(0x1de4),mRD=rvu(0x1de6),dLD=rvu(0x1df0),dRD=rvu(0x1df2);
  #define IIR(IN,PREV) clamp16((((int64_t)(IN)*vIIR)+((int64_t)(PREV)*(32768-vIIR)))>>15)
  int a0=IIR(clamp16(Lin+(((int64_t)rv_rd(dLS,0)*vWALL)>>15)),rv_rd(mLS,-1));
  int a1=IIR(clamp16(Rin+(((int64_t)rv_rd(dRS,0)*vWALL)>>15)),rv_rd(mRS,-1));
  int b0=IIR(clamp16(Lin+(((int64_t)rv_rd(dRD,0)*vWALL)>>15)),rv_rd(mLD,-1));
  int b1=IIR(clamp16(Rin+(((int64_t)rv_rd(dLD,0)*vWALL)>>15)),rv_rd(mRD,-1));
  rv_wr(mLS,a0); rv_wr(mRS,a1); rv_wr(mLD,b0); rv_wr(mRD,b1);
  int outv[2];
  for(int sd=0;sd<2;sd++){ int o=sd?2:0;   /* 0 = esquerdo, 1 = direito: registradores mXCOMBn estao em pares L,R */
    int64_t acc=(int64_t)rv_rd(rvu(0x1dd8+o),0)*vC1+(int64_t)rv_rd(rvu(0x1ddc+o),0)*vC2+(int64_t)rv_rd(rvu(0x1de8+o),0)*vC3+(int64_t)rv_rd(rvu(0x1dec+o),0)*vC4;
    int x=clamp16(acc>>15);
    int m1=rvu(0x1df4+o), f1=rv_rd((m1-dA1)&0xffff,0); x=clamp16(x-(((int64_t)f1*vA1)>>15)); rv_wr(m1,x); x=clamp16((((int64_t)x*vA1)>>15)+f1);
    int m2=rvu(0x1df8+o), f2=rv_rd((m2-dA2)&0xffff,0); x=clamp16(x-(((int64_t)f2*vA2)>>15)); rv_wr(m2,x); x=clamp16((((int64_t)x*vA2)>>15)+f2);
    outv[sd]=x; }
  *oL=outv[0]; *oR=outv[1]; }
/* 1 amostra de entrada (44,1 kHz) -> 1 amostra de saida do reverb (44,1 kHz) */
static void rv_tick(int inL,int inR,int enabled,int*oL,int*oR){
  if(!enabled){ if(rv_dirty){ memset(rv_up,0,sizeof rv_up); rv_dirty=0; } rv_in[0][rv_ip]=clamp16(inL); rv_in[1][rv_ip]=clamp16(inR); rv_ip=(rv_ip+1)%39; rv_phase++; *oL=*oR=0; return; } rv_dirty=1;   /* reverb desligado: sem custo de CPU */
  rv_in[0][rv_ip]=clamp16(inL); rv_in[1][rv_ip]=clamp16(inR); int ip=rv_ip; rv_ip=(rv_ip+1)%39;
  int ul=0,ur=0;
  if((rv_phase++&1)&&enabled){   /* a cada 2 amostras: um passo a 22,05 kHz */
    int64_t sl=0,sr=0; for(int k=0;k<39;k++){ if(!rv_c[k])continue; int ix=(ip-k+39)%39; sl+=(int64_t)rv_c[k]*rv_in[0][ix]; sr+=(int64_t)rv_c[k]*rv_in[1][ix]; }
    int rl,rr; rv_net(clamp16(sl>>15),clamp16(sr>>15),&rl,&rr); ul=rl; ur=rr;
    uint32_t base=rv_base(); if(++rv_cur>=0x40000||rv_cur<base)rv_cur=base; }
  rv_up[0][rv_upp]=ul; rv_up[1][rv_upp]=ur; int up=rv_upp; rv_upp=(rv_upp+1)%39;
  int64_t ol=0,or_=0; for(int k=0;k<39;k++){ if(!rv_c[k])continue; int ix=(up-k+39)%39; ol+=(int64_t)rv_c[k]*rv_up[0][ix]; or_+=(int64_t)rv_c[k]*rv_up[1][ix]; }
  *oL=enabled?clamp16(ol>>14):0; *oR=enabled?clamp16(or_>>14):0; }
/* ---- buffer circular ---- */
#define RING 32768
static int16_t ring[RING*2]; static volatile uint32_t rw=0,rr=0; static uint32_t frac=0;
static inline void put16(uint32_t a,int v){ a&=0x7fffe; ram[a]=v&255; ram[a+1]=(v>>8)&255; }
static void spu_sample(void){
  uint16_t cnt=reg[(0x1daa-0x1c00)>>1]; int on=(cnt&0xc000)==0xc000; int ml=vol(reg[(0x1d80-0x1c00)>>1]),mr=vol(reg[(0x1d82-0x1c00)>>1]);
  int32_t L=0,R=0; int cv1=0,cv3=0; int32_t rvL=0,rvR=0; uint32_t eon=(uint32_t)reg[(0x1d98-0x1c00)>>1]|((uint32_t)reg[(0x1d9a-0x1c00)>>1]<<16);
  for(int i=0;i<24;i++){ V*x=&v[i]; if(!x->on)continue;
    uint32_t idx=x->pos>>12,fr=x->pos&0xfff; int s0=x->buf[idx],s1=x->buf[idx+1]; int s=s0+(((s1-s0)*(int)fr)>>12);
    s=(s*x->env)>>15; if(i==1)cv1=s; else if(i==3)cv3=s; { int vl=(s*vol(reg[i*8+0]))>>14, vr=(s*vol(reg[i*8+1]))>>14; L+=vl; R+=vr; if((eon>>i)&1){ rvL+=vl; rvR+=vr; } }
    env_step(x,i); uint32_t p=reg[i*8+2]; if(p>0x3fff)p=0x3fff; x->pos+=p;
    if((x->pos>>12)>=28){ x->pos-=28u<<12; uint8_t f=x->flg[0]; /* terminou o bloco 0 */
      if((f&1)&&!(f&2)){ x->on=0; endx_bits|=1u<<i; continue; }
      memcpy(x->buf,x->buf+28,28*2); x->flg[0]=x->flg[1]; dec_block(x,x->buf+28,&x->flg[1]); if(x->flg[0]&1)endx_bits|=1u<<i; } }
  int16_t xl=0,xr=0; /* audio do CD (XA/CD-DA): sempre consome o fluxo; so mistura se SPUCNT bit0 (CD audio enable) estiver ligado */
  if(xa_pop(&xl,&xr)&&(cnt&1)){ int cl=(xl*(int16_t)reg[(0x1db0-0x1c00)>>1])>>15, cr=(xr*(int16_t)reg[(0x1db2-0x1c00)>>1])>>15; L+=cl; R+=cr; if(cnt&4){ rvL+=cl; rvR+=cr; } }
  /* buffers de captura (sempre escritos, mesmo com o CD audio desligado): CD-L 0x000, CD-R 0x400, voz1 0x800, voz3 0xC00 */
  { uint32_t ca=cap_idx*2; if(cv1>32767)cv1=32767; if(cv1<-32768)cv1=-32768; if(cv3>32767)cv3=32767; if(cv3<-32768)cv3=-32768;
    put16(ca,xl); put16(0x400+ca,xr); put16(0x800+ca,cv1); put16(0xc00+ca,cv3);
    chk_addr(ca); chk_addr(0x400+ca); chk_addr(0x800+ca); chk_addr(0xc00+ca); cap_idx=(cap_idx+1)&0x1ff; }
  { int ol,or_; rv_tick(rvL,rvR,(cnt&0x80)!=0,&ol,&or_); L+=(ol*rvs(0x1d84))>>15; R+=(or_*rvs(0x1d86))>>15; }   /* reverb entra antes do volume master */
  if(!on){L=R=0;} L=(L*ml)>>14; R=(R*mr)>>14; if(L>32767)L=32767; if(L<-32768)L=-32768; if(R>32767)R=32767; if(R<-32768)R=-32768;
  uint32_t w=rw; if(w-rr>=RING-1)return; /* buffer cheio (consumidor parado): descarta a amostra nova; so a thread de audio mexe em rr */
  ring[(w&(RING-1))*2]=(int16_t)L; ring[(w&(RING-1))*2+1]=(int16_t)R; rw=w+1; }
/* 1 amostra (44,1 kHz) a cada 768 ciclos de CPU: 735 por quadro (CPUHZ/60). Chamado por bus_tick; levanta o IRQ 9 no instante certo. */
void spu_tick(CPU*c){
  while(spu_t<=c->cycles){ spu_sample(); spu_t+=768; if(irq_req){ irq_req=0; irq_raise(c,9); } }
  if(irq_req){ irq_req=0; irq_raise(c,9); } }
void spu_sync(uint64_t t){ spu_t=t; }
void spu_run_frame(void){ for(int k=0;k<735;k++)spu_sample(); irq_req=0; }   /* legado (testes sem CPU) */
/* Velocidade de emulacao (psx_set_speed): 100 = original (caminho abaixo, inalterado). Diferente de 100 o jogo roda mais rapido/lento e o som e ESTICADO no tempo
   (timestretch.h) para acompanhar sem mudar o tom. A taxa de entrada (quadros do SPU consumidos por quadro de saida) e a velocidade REAL medida da emulacao
   (amostras produzidas por amostra tocada), corrigida pelo nivel do buffer: assim o som acompanha mesmo que o aparelho nao alcance a velocidade pedida. */
#include "timestretch.h"
static volatile int spd_pct=100;
void spu_set_speed(int pct){ if(pct<1)pct=1; if(pct>300)pct=300; spd_pct=pct; }
int  spu_get_speed(void){ return spd_pct; }
static int ts_avail_cb(void*x){ (void)x; return (int)((rw-rr)&0xffffffffu); }
static void ts_pull_cb(void*x,int16_t*d,int n){ (void)x; for(int i=0;i<n;i++){ d[i*2]=ring[(rr&(RING-1))*2]; d[i*2+1]=ring[(rr&(RING-1))*2+1]; rr++; } }
static TS ts_st; static int ts_on=0, ts_pct=100; static double ts_est=1.0; static uint32_t ts_out=0, ts_w0=0; static long ts_under=0, ts_jumps=0;
/* so testes: faltas de som (subfluxo), saltos por atraso, velocidade medida e quadros no buffer */
void spu_test_audio_stats(long*under,long*jumps,double*est,int*fill){ *under=ts_under; *jumps=ts_jumps; *est=ts_est; *fill=(int)((rw-rr)&0xffffffffu); }
void spu_test_audio_clear(void){ ts_under=ts_jumps=0; }
#define TS_TARGET 1024   /* nivel de buffer (quadros) que o controle procura manter, alem da reserva interna do esticador */
static int audio_read_stretch(int16_t*out,int frames,int pct){
  uint32_t avail=(rw-rr)&0xffffffffu;
  if(pct!=ts_pct){ ts_pct=pct; ts_on=0; ts_est=pct/100.0; ts_out=0; ts_w0=rw; }                  /* mudou a velocidade: recomeca */
  /* velocidade real medida (producao do SPU / reproducao), a cada ~0,37 s; sempre, mesmo durante falta de som, para o som acompanhar um aparelho mais lento que o pedido */
  ts_out+=(uint32_t)frames;
  if(ts_out>=16384){ uint32_t prod=rw-ts_w0; if(prod>0){ double inst=(double)prod/ts_out; ts_est=0.5*ts_est+0.5*inst; } ts_w0=rw; ts_out=0; }
  if(ts_est<TS_RMIN){ rr=rw; memset(out,0,(size_t)frames*4); ts_on=0; return frames; }       /* lento demais para o som fazer sentido: silencio */
  double want=ts_est; if(want>TS_RMAX)want=TS_RMAX;
  /* o esticador consome ~ratio*frames por chamada e o SPU entrega 735 quadros por vez: a reserva precisa cobrir os dois */
  double target=1100.0+want*frames+200.0;
  if(!ts_on){ if(avail<2600){ memset(out,0,(size_t)frames*4); return frames; } ts_reset(&ts_st); ts_on=1; }
  if(avail>12000){ rr=rw-(uint32_t)target; avail=(uint32_t)target; ts_reset(&ts_st); ts_jumps++; }   /* muito atrasado (ex.: apos pausa): salta */
  double e=((double)avail-target)/22050.0; if(e>0.2)e=0.2; if(e<-0.2)e=-0.2;
  double ratio=want*(1.0+e); if(ratio>TS_RMAX)ratio=TS_RMAX;
  TSrc src; src.avail=ts_avail_cb; src.pull=ts_pull_cb; src.ctx=0;
  int n=ts_read(&ts_st,out,frames,ratio,&src);
  if(n<frames){ memset(out+n*2,0,(size_t)(frames-n)*4); ts_on=0; ts_under++; }               /* faltou som: silencio e recompoe a reserva */
  return frames; }
static int audio_read_plain(int16_t*out,int frames){
  static int started=0; uint32_t avail=(rw-rr)&0xffffffffu;
  if(started&&avail>6144){ rr=rw-2048; avail=2048; }   /* atraso acumulado (>~140 ms, ex.: apos pausa): salta para ~46 ms em vez de atrasar o som para sempre */
  if(!started){ if(avail<1500){memset(out,0,(size_t)frames*4);return frames;}   /* ~2 quadros de reserva antes de comecar: tolera 1 quadro atrasado sem estalo */ started=1; }
  for(int i=0;i<frames;i++){ if(rr==rw){started=0;memset(out+i*2,0,(size_t)(frames-i)*4);break;} out[i*2]=ring[(rr&(RING-1))*2]; out[i*2+1]=ring[(rr&(RING-1))*2+1]; rr++; }
  return frames; }
int spu_audio_read(int16_t*out,int frames){ int p=spd_pct; if(p==100){ ts_on=0; ts_pct=100; return audio_read_plain(out,frames); } return audio_read_stretch(out,frames,p); }
/* ---- registradores ---- */
uint32_t spu_read(uint32_t a,int sz){
  uint32_t o=(a-0x1f801c00)>>1; a&=~1u;
  if(a>=0x1f801c00&&a<0x1f801d80&&(a&0xe)==0xc){ int n=(a-0x1f801c00)>>4; if(n<24)return v[n].on?(uint32_t)(v[n].env&0x7fff):0; }
  if(a==0x1f801d9c)return endx_bits&0xffff; if(a==0x1f801d9e)return (endx_bits>>16)&0xff;
  if(a==0x1f801dae){ uint16_t cn=reg[(0x1daa-0x1c00)>>1]; int dm=(cn>>4)&3; uint32_t st=cn&0x3f; if(irq_flag)st|=0x40; if(dm>=2)st|=0x80; if(dm==2)st|=0x100; if(dm==3)st|=0x200; if(cap_idx>=0x100)st|=0x800; return st; }
  if(a==0x1f801da4)return reg[(0x1da4-0x1c00)>>1];
  uint32_t r=o<0x200?reg[o]:0; if(sz==4&&o+1<0x200)r|=(uint32_t)reg[o+1]<<16; return r; }
static void spu_w16(uint32_t a,uint32_t val){
  uint32_t o=(a-0x1f801c00)>>1; if(o>=0x200)return; reg[o]=val;
  if(a==0x1f801d88){for(int n=0;n<16;n++)if(val&(1u<<n))keyon(n);} else if(a==0x1f801d8a){for(int n=0;n<8;n++)if(val&(1u<<n))keyon(16+n);}
  else if(a==0x1f801d8c){for(int n=0;n<16;n++)if(val&(1u<<n))keyoff(n);} else if(a==0x1f801d8e){for(int n=0;n<8;n++)if(val&(1u<<n))keyoff(16+n);}
  else if(a==0x1f801daa){ if(!(val&0x40)){ irq_flag=0; irq_req=0; } }
  else if(a==0x1f801da2)rv_cur=rv_base();
  else if(a==0x1f801da6)taddr=(val&0xffff)*8;
  else if(a==0x1f801da8){ chk_addr(taddr); ram[taddr&0x7fffe]=val&255; ram[(taddr&0x7fffe)+1]=(val>>8)&255; taddr+=2; } }
extern uint64_t frames;
void spu_write(uint32_t a,uint32_t val,int sz){
  a&=~(sz==1?0u:1u); if(sz==4){ spu_w16(a,val&0xffff); spu_w16(a+2,val>>16); } else if(sz==2)spu_w16(a,val); else { uint32_t o=(a-0x1f801c00)>>1; uint16_t cur=o<0x200?reg[o]:0; uint32_t aa=a&~1u; spu_w16(aa,(a&1)?((cur&0xff)|(val<<8)):((cur&0xff00)|(val&255))); } }
void spu_dma(CPU*c,uint32_t madr,uint32_t words,int fromram){
  if(!fromram&&words){ uint32_t len=words*4; cpu_inval_ram(madr&0x1fffff,len); }   /* escrita na RAM: invalida blocos de codigo da CPU */
  for(uint32_t i=0;i<words;i++){ uint8_t*m=c->ram+((madr+4*i)&0x1fffff); uint8_t*s=ram+(taddr&0x7fffc);
    chk_addr(taddr); chk_addr(taddr+2); if(fromram)memcpy(s,m,4); else memcpy(m,s,4); taddr+=4; } }
/* save state: RAM de som, registradores, vozes, reverb e IRQ. O buffer circular de saida (ring/rw/rr) NAO entra: ele pertence a thread de audio
   (que o consome em paralelo); as poucas amostras ja geradas tocam normalmente e o som novo continua de onde o estado foi salvo. */
void spu_ss(SS*s){ ss_tag(s,"SPU_");
  ss_raw(s,ram,sizeof ram); SSA(s,reg); SSV(s,taddr);
  for(int i=0;i<24;i++){ V*x=&v[i]; SSV(s,x->on); SSV(s,x->phase); SSV(s,x->ecnt); SSV(s,x->env); SSV(s,x->pos); SSA(s,x->buf); SSA(s,x->flg); SSV(s,x->addr); SSV(s,x->rep); SSV(s,x->old); SSV(s,x->older); SSV(s,x->endx); }
  SSV(s,endx_bits); SSV(s,irq_flag); SSV(s,irq_req); SSV(s,cap_idx); SSV(s,spu_t);
  SSA(s,rv_in); SSA(s,rv_up); SSV(s,rv_ip); SSV(s,rv_upp); SSV(s,rv_phase); SSV(s,rv_cur); SSV(s,rv_dirty); }
/* so para testes: CRC das amostras de saida geradas desde a ultima chamada (e descarta o buffer) */
uint32_t spu_test_take_hash(void){ uint32_t h=2166136261u; uint32_t r=rr,w=rw; while(r!=w){ h=(h^(uint16_t)ring[(r&(RING-1))*2])*16777619u; h=(h^(uint16_t)ring[(r&(RING-1))*2+1])*16777619u; r++; } rr=w; return h; }
void spu_reset(void){ memset(v,0,sizeof v); memset(reg,0,sizeof reg); endx_bits=0; taddr=0; rr=rw=0; irq_flag=irq_req=0; cap_idx=0; memset(ram,0,0x1000); memset(rv_in,0,sizeof rv_in); memset(rv_up,0,sizeof rv_up); rv_ip=rv_upp=rv_phase=0; rv_cur=0; }
