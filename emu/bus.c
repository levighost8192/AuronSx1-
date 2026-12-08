/* Barramento: mapa de memoria, I/O, controlador de interrupcoes, DMA, timers, VBlank. */
#include "emu.h"
uint64_t frames=0; uint16_t g_pad=0xffff;
#define VBL_PERIOD (CPUHZ/60)
static uint64_t next_vbl=VBL_PERIOD;
static uint32_t memctl[9],ramsize=0x00000b88,dpcr=0x07654321,dicr=0;
static uint32_t dma_madr[7],dma_bcr[7],dma_chcr[7];
uint32_t mdec_ready_words(uint64_t); void mdec_set_time(uint64_t); uint32_t mdec_out_words(void); void mdec_reset(void); void mdec_write_word(uint32_t); uint32_t mdec_read_word(void); void mdec_control(uint32_t); uint32_t mdec_status_get(void);
void irq_raise(CPU*c,int bit){ c->istat|=1u<<bit; }
void bus_init(CPU*c){ (void)c; }
static inline uint32_t sub(uint32_t v,uint32_t pa,int sz){ int sh=(pa&3)*8; return sz==4?v:(v>>sh)&(sz==2?0xffffu:0xffu); }
/* ---------------- timers ---------------- */
typedef struct{uint32_t mode,target;uint64_t base,next_t,next_o;int arm,once;uint32_t div;}Tm; static Tm tm[3]={{0,0,0,0,0,0,0,1},{0,0,0,0,0,0,0,1},{0,0,0,0,0,0,0,1}};
static uint32_t tm_div_for(int i,uint32_t mode){ uint32_t src=(mode>>8)&3; if(i==0)return (src&1)?6:1; if(i==1)return (src&1)?2148:1; return (src&2)?8:1; }
static void tm_arm(CPU*c,int i){ Tm*t=&tm[i]; t->div=tm_div_for(i,t->mode); uint64_t tg=t->target?t->target:1;
  t->arm=1; t->next_t=t->base+tg*t->div; t->next_o=(t->mode&8)?~0ull:t->base+0xffffull*t->div; (void)c; }
static uint32_t tm_count(CPU*c,int i){ Tm*t=&tm[i]; uint64_t n=(c->cycles-t->base)/t->div; if(t->mode&8){ n%=((uint64_t)t->target+1); } return (uint32_t)(n&0xffff); }
static void tm_irq(CPU*c,int i){ Tm*t=&tm[i]; if(!(t->mode&0x40)){ if(t->once)return; t->once=1; } irq_raise(c,4+i); t->mode&=~0x400u; }
static void tm_tick(CPU*c){
  for(int i=0;i<3;i++){ Tm*t=&tm[i]; if(!t->arm)continue; int g=0;
    while(c->cycles>=t->next_t&&g++<8){ t->mode|=0x800; if(t->mode&0x10)tm_irq(c,i);
      if(t->mode&8){ t->base=t->next_t; t->next_t+=((uint64_t)t->target+1)*t->div; t->next_o=~0ull; } else t->next_t+=0x10000ull*t->div; }
    while(c->cycles>=t->next_o&&g++<16){ t->mode|=0x1000; if(t->mode&0x20)tm_irq(c,i); t->next_o+=0x10000ull*t->div; } } }
/* ---------------- DMA ---------------- */
static void dma_irq_update(CPU*c){
  uint32_t flags=(dicr>>24)&0x7f,en=(dicr>>16)&0x7f; uint32_t old=(dicr>>31)&1;
  uint32_t nw=((dicr>>15)&1)|(((dicr>>23)&1)&&(flags&en)); dicr=(dicr&0x7fffffffu)|(nw<<31); if(nw&&!old)irq_raise(c,3); }
static void dma_finish(CPU*c,int ch){ dma_chcr[ch]&=~0x11000000u; if(dicr&(1u<<(16+ch)))dicr|=1u<<(24+ch); dma_irq_update(c); }
static uint64_t dma_done_at[7]; static int dma_pending[7];
/* DMA1 (saida do MDEC) espera o decodificador produzir dados, como no hardware */
static struct{ int active; uint32_t madr,remain; int step; } d1;
static void d1_finish_sched(CPU*c){ dma_done_at[1]=c->cycles+32+256; dma_pending[1]=1; }
/* DMA que escreve na RAM: avisa o cache de blocos da CPU (cpu.c) para nao executar codigo antigo */
static void inval_dma(uint32_t m,uint32_t words,int step){ if(!words)return; uint32_t len=words*4; uint32_t lo=step>0?m:m-(len-4); cpu_inval_ram(lo&0x1fffff,len); }
static void d1_service(CPU*c){
  if(!d1.active)return;
  mdec_set_time(c->cycles); uint32_t n=mdec_ready_words(c->cycles); if(n>d1.remain)n=d1.remain;
  inval_dma(d1.madr&0x1ffffc,n,d1.step); for(uint32_t i=0;i<n;i++){ uint32_t w=mdec_read_word(); memcpy(c->ram+(d1.madr&0x1fffff),&w,4); d1.madr=(d1.madr+d1.step)&0x1ffffc; }
  d1.remain-=n; if(d1.remain==0){ d1.active=0; d1_finish_sched(c); } }
static void dma_run(CPU*c,int ch){
  uint32_t m=dma_madr[ch]&0x1ffffc,bcr=dma_bcr[ch],chcr=dma_chcr[ch]; int mode=(chcr>>9)&3,fromram=chcr&1,step=(chcr&2)?-4:4;
  uint32_t words=mode==1?(bcr&0xffff)*(bcr>>16):(bcr&0xffff); if(mode==0&&words==0)words=0x10000;
  uint32_t linked_work=0;
  switch(ch){
   case 6:{ inval_dma(m,words,-4); for(uint32_t i=0;i<words;i++){ uint32_t nx=i==words-1?0xffffff:((m-4)&0x1fffff); memcpy(c->ram+m,&nx,4); m=(m-4)&0x1fffff; } }break;
   case 2:
     if(mode==2){ uint32_t a=dma_madr[ch]&0x1ffffc; int guard=0; while(guard++<400000){ linked_work+=1; uint32_t h; memcpy(&h,c->ram+(a&0x1fffff),4); int cnt=h>>24;
         linked_work+=cnt; for(int i=1;i<=cnt;i++){ uint32_t w; memcpy(&w,c->ram+((a+4*i)&0x1fffff),4); gp0_write(w); }
         if(h&0x800000)break; a=h&0x1ffffc; } }
     else if(fromram){ for(uint32_t i=0;i<words;i++){ uint32_t w; memcpy(&w,c->ram+(m&0x1fffff),4); gp0_write(w); m=(m+step)&0x1ffffc; } }
     else { inval_dma(m,words,step); for(uint32_t i=0;i<words;i++){ uint32_t w=gpu_read(); memcpy(c->ram+(m&0x1fffff),&w,4); m=(m+step)&0x1ffffc; } }
     break;
   case 3:{ inval_dma(m,words,step); for(uint32_t i=0;i<words;i++){ uint32_t w=cd_dma_word(); memcpy(c->ram+(m&0x1fffff),&w,4); m=(m+step)&0x1ffffc; } }break;
   case 4: spu_dma(c,m,words,fromram); break;
   case 0:{ mdec_set_time(c->cycles); for(uint32_t i=0;i<words;i++){ uint32_t w; memcpy(&w,c->ram+(m&0x1fffff),4); mdec_write_word(w); m=(m+step)&0x1ffffc; } d1_service(c); }break;
   case 1:{ d1.active=1; d1.madr=m; d1.remain=words; d1.step=step; d1_service(c); return; }
   default:break; }
  /* o DMA real leva tempo: copia imediata, mas BUSY(bit24)+IRQ so no fim (ciclos/palavra por canal) */
  { static const uint8_t cpw[7]={1,1,1,24,4,1,1}; uint32_t work=words+(ch==2&&mode==2?linked_work:0); dma_done_at[ch]=c->cycles+32+(uint64_t)work*cpw[ch]; dma_pending[ch]=1; } }
/* ---------------- I/O ---------------- */
uint32_t bus_rd(CPU*c,uint32_t a,int sz){
  if(a<0x800000){ uint32_t v=0; memcpy(&v,c->ram+(a&0x1fffff),sz); return v; }
  if(a>=0x1fc00000&&a<0x1fc80000){ uint32_t v=0; memcpy(&v,c->bios+(a-0x1fc00000),sz); return v; }
  if(a>=0x1f800000&&a<0x1f800400){ uint32_t v=0; memcpy(&v,c->scratch+(a-0x1f800000),sz); return v; }
  if(a>=0x1f801000&&a<0x1f802000){
    if(a<0x1f801024)return sub(memctl[(a-0x1f801000)>>2],a,sz);
    if(a>=0x1f801040&&a<0x1f801060)return sio_rd(c,a,sz);
    if(a>=0x1f801060&&a<0x1f801064)return sub(ramsize,a,sz);
    if(a>=0x1f801070&&a<0x1f801074)return sub(c->istat,a,sz);
    if(a>=0x1f801074&&a<0x1f801078)return sub(c->imask,a,sz);
    if(a>=0x1f801080&&a<0x1f8010f0){ int ch=(a-0x1f801080)>>4,r=((a-0x1f801080)>>2)&3; return sub(r==0?dma_madr[ch]:r==1?dma_bcr[ch]:r==2?dma_chcr[ch]:0,a,sz); }
    if(a>=0x1f8010f0&&a<0x1f8010f4)return sub(dpcr,a,sz);
    if(a>=0x1f8010f4&&a<0x1f8010f8)return sub(dicr,a,sz);
    if(a>=0x1f801100&&a<0x1f801130){ int i=(a-0x1f801100)>>4,r=((a-0x1f801100)>>2)&3; if(i>2)return 0;
      if(r==0)return sub(tm_count(c,i),a,sz); if(r==1){ uint32_t m=(tm[i].mode&~0x400u)|0x400; tm[i].mode&=~0x1800u; return sub(m,a,sz);} return sub(tm[i].target,a,sz); }
    if(a>=0x1f801800&&a<=0x1f801803)return cd_rd(c,a);
    if(a==0x1f801810)return gpu_read(); if(a==0x1f801814)return gpu_stat();
    if(a==0x1f801820)return mdec_read_word(); if(a==0x1f801824){ mdec_set_time(c->cycles); return mdec_status_get(); }
    if(a>=0x1f801c00&&a<0x1f801e00)return spu_read(a,sz);
    return 0; }
  if(a>=0x1f000000&&a<0x1f800000)return 0xffffffffu;   /* expansao 1: barramento aberto */
  return 0; }
void bus_wr(CPU*c,uint32_t a,uint32_t v,int sz){
  if(a<0x800000){ memcpy(c->ram+(a&0x1fffff),&v,sz); cpu_inval_ram(a&0x1fffff,sz); return; }
  if(a>=0x1f800000&&a<0x1f800400){ memcpy(c->scratch+(a-0x1f800000),&v,sz); return; }
  if(a>=0x1f801000&&a<0x1f802000){
    if(a<0x1f801024){ memctl[(a-0x1f801000)>>2]=v; return; }
    if(a>=0x1f801040&&a<0x1f801060){ sio_wr(c,a,v,sz); return; }
    if(a>=0x1f801060&&a<0x1f801064){ ramsize=v; return; }
    if(a>=0x1f801070&&a<0x1f801074){ c->istat&=(sz==4?v:(v<<((a&3)*8))|(sz==2?~(0xffffu<<((a&3)*8)):~(0xffu<<((a&3)*8)))); return; }
    if(a>=0x1f801074&&a<0x1f801078){ c->imask=v&0x7ff; return; }
    if(a>=0x1f801080&&a<0x1f8010f0){ int ch=(a-0x1f801080)>>4,r=((a-0x1f801080)>>2)&3;
      if(r==0)dma_madr[ch]=v&0xffffff; else if(r==1)dma_bcr[ch]=v; else if(r==2){ dma_chcr[ch]=v;
        if((v&0x01000000)&&((dpcr>>(ch*4+3))&1)&&(((v>>9)&3)!=0||(v&0x10000000)))dma_run(c,ch); } return; }
    if(a>=0x1f8010f0&&a<0x1f8010f4){ uint32_t sh=(a&3)*8, m=(sz>=4)?0xffffffffu:(((1u<<(8*sz))-1)<<sh); dpcr=(dpcr&~m)|(((sz>=4)?v:(v<<sh))&m); return; }
    if(a>=0x1f8010f4&&a<0x1f8010f8){
      /* DICR aceita escrita de 8/16/32 bits: so os bytes escritos mudam (flags 24-30 = escreve 1 para limpar) */
      uint32_t sh=(a&3)*8, m=(sz>=4)?0xffffffffu:(((1u<<(8*sz))-1)<<sh), vv=((sz>=4)?v:(v<<sh))&m;
      uint32_t wmask=0x00ff803fu; dicr=(dicr&~(m&wmask))|(vv&m&wmask);
      dicr&=~(vv&m&0x7f000000u);
      dma_irq_update(c); return; }
    if(a>=0x1f801100&&a<0x1f801130){ int i=(a-0x1f801100)>>4,r=((a-0x1f801100)>>2)&3; if(i>2)return;
      if(r==0){ tm[i].base=c->cycles-(uint64_t)(v&0xffff)*tm[i].div; tm_arm(c,i); }
      else if(r==1){ tm[i].mode=v&0x1fff; tm[i].once=0; tm[i].base=c->cycles; tm_arm(c,i); }
      else { tm[i].target=v&0xffff; tm_arm(c,i); } return; }
    if(a>=0x1f801800&&a<=0x1f801803){ cd_wr(c,a,v); return; }
    if(a==0x1f801810){ gp0_write(v); return; } if(a==0x1f801814){ gp1_write(v); return; }
    if(a==0x1f801820){ mdec_set_time(c->cycles); mdec_write_word(v); d1_service(c); return; }
    if(a==0x1f801824){ mdec_control(v); return; }
    if(a>=0x1f801c00&&a<0x1f801e00){ spu_write(a,v,sz); return; }
    return; } }
void bus_tick(CPU*c){
  d1_service(c);
  for(int ch=0;ch<7;ch++)if(dma_pending[ch]&&c->cycles>=dma_done_at[ch]){ dma_pending[ch]=0; dma_finish(c,ch); }
  while(c->cycles>=next_vbl){ next_vbl+=VBL_PERIOD; frames++; gte_ws_vblank(); gpu_field_toggle(); irq_raise(c,0); }
  tm_tick(c); spu_tick(c); cd_tick(c); sio_tick(c); }
/* save state: barramento, DMA, timers, MDEC-DMA1, VBlank (tempos sao ciclos absolutos de CPU, restaurados junto com c->cycles) */
void bus_ss(SS*s,CPU*c){ ss_tag(s,"BUS_");
  SSV(s,frames); SSV(s,next_vbl); SSA(s,memctl); SSV(s,ramsize); SSV(s,dpcr); SSV(s,dicr);
  SSA(s,dma_madr); SSA(s,dma_bcr); SSA(s,dma_chcr); SSA(s,dma_done_at); SSA(s,dma_pending);
  SSV(s,d1.active); SSV(s,d1.madr); SSV(s,d1.remain); SSV(s,d1.step);
  for(int i=0;i<3;i++){ Tm*t=&tm[i]; SSV(s,t->mode); SSV(s,t->target); SSV(s,t->base); SSV(s,t->next_t); SSV(s,t->next_o); SSV(s,t->arm); SSV(s,t->once); SSV(s,t->div); }
  ss_tag(s,"RAM_"); ss_raw(s,c->ram,0x200000); ss_raw(s,c->scratch,0x400); }
void cd_reset(void); void spu_reset(void); void sio_reset(void);
void bus_reset(CPU*c){ d1.active=0; memset(dma_pending,0,sizeof dma_pending); memset(memctl,0,sizeof memctl); ramsize=0x00000b88; dpcr=0x07654321; dicr=0; memset(dma_madr,0,sizeof dma_madr); memset(dma_bcr,0,sizeof dma_bcr); memset(dma_chcr,0,sizeof dma_chcr);
  for(int i=0;i<3;i++){ memset(&tm[i],0,sizeof tm[i]); tm[i].div=1; } next_vbl=c->cycles+VBL_PERIOD; mdec_reset(); cd_reset(); spu_reset(); spu_sync(c->cycles); sio_reset(); gp1_write(0); }
