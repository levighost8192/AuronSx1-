/* Nucleo da CPU MIPS R3000A (PS1).
 *
 * Dois executores com o MESMO comportamento exato:
 *  - cpu_run_ref: interpretador simples instrucao a instrucao (o de sempre; serve de referencia nos testes e de caminho lento);
 *  - cpu_run (padrao): interpretador de BLOCOS pre-decodificados com despacho direto ("threaded code") e encadeamento de blocos.
 *    Cada bloco e uma sequencia de instrucoes decodificadas uma unica vez (campos ja extraidos, destino $zero desviado para um registrador
 *    ralo, deslocamentos e alvos de desvio resolvidos). Os atrasos de carga (load delay) sao resolvidos na decodificacao quando a instrucao
 *    seguinte esta no mesmo bloco; o que for incomum (syscall/break, instrucao invalida, COP1/3, desvio com delay slot que e desvio, etc.)
 *    simplesmente fica de fora do bloco e roda no interpretador simples. Tempo (ciclos/instrucoes), excecoes, interrupcoes e o Cause "preguicoso"
 *    ficam identicos ao interpretador simples (tests/cpufuzz.c compara os dois com programas aleatorios).
 *  Cache de blocos invalidada por pedaco de 256 bytes de RAM quando uma instrucao ou um DMA escreve em codigo ja decodificado.
 */
#include "emu.h"
static inline int32_t S16(uint32_t w){return (int16_t)(w&0xffff);}
static inline uint32_t ld32(CPU*c,uint32_t a){ uint32_t pa=a&0x1fffffff; if(pa<0x800000){uint32_t v;memcpy(&v,c->ram+(pa&0x1fffff),4);return v;} return bus_rd(c,pa,4); }
static inline uint32_t ld16(CPU*c,uint32_t a){ uint32_t pa=a&0x1fffffff; if(pa<0x800000){uint16_t v;memcpy(&v,c->ram+(pa&0x1fffff),2);return v;} return bus_rd(c,pa,2)&0xffff; }
static inline uint32_t ld8 (CPU*c,uint32_t a){ uint32_t pa=a&0x1fffffff; if(pa<0x800000)return c->ram[pa&0x1fffff]; return bus_rd(c,pa,1)&0xff; }
static inline void st32(CPU*c,uint32_t a,uint32_t v){ if(c->cop0[12]&0x10000)return; uint32_t pa=a&0x1fffffff; if(pa<0x800000){memcpy(c->ram+(pa&0x1fffff),&v,4);return;} bus_wr(c,pa,v,4); }
static inline void st16(CPU*c,uint32_t a,uint32_t v){ if(c->cop0[12]&0x10000)return; uint32_t pa=a&0x1fffffff; if(pa<0x800000){uint16_t x=v;memcpy(c->ram+(pa&0x1fffff),&x,2);return;} bus_wr(c,pa,v&0xffff,2); }
static inline void st8 (CPU*c,uint32_t a,uint32_t v){ if(c->cop0[12]&0x10000)return; uint32_t pa=a&0x1fffffff; if(pa<0x800000){c->ram[pa&0x1fffff]=v;return;} bus_wr(c,pa,v&0xff,1); }
static inline uint32_t fetch(CPU*c,uint32_t pc){ uint32_t pa=pc&0x1fffffff;
  if(pa<0x800000){uint32_t v;memcpy(&v,c->ram+(pa&0x1fffff),4);return v;}
  if(pa>=0x1fc00000&&pa<0x1fc80000){uint32_t v;memcpy(&v,c->bios+(pa-0x1fc00000),4);return v;}
  return 0; }
void cpu_reset(CPU*c){ memset(c->r,0,sizeof c->r); c->hi=c->lo=0; c->pc=0xbfc00000; c->npc=c->pc+4; c->ld_reg=0; c->bd=c->bd_next=0;
  memset(c->cop0,0,sizeof c->cop0); c->cop0[12]=0x10900000; c->cop0[15]=0x2; }
static int exc_dbg=-1; static int exc_n=0;
static void take_exception(CPU*c,uint32_t code,uint32_t epc,int bd){
  uint32_t sr=c->cop0[12];
  if(exc_dbg<0)exc_dbg=getenv("EXCTRACE")?1:0; if(exc_dbg&&code!=0&&exc_n++<40)fprintf(stderr,"[EXC] code=%u epc=%08x bd=%d sr=%08x instr=%08x ra=%08x cyc=%llu\n",code,epc,bd,sr,((epc&0x1fffffff)<0x800000)?*(uint32_t*)(c->ram+((epc&0x1fffffff)&0x1fffff)):0,c->r[31],(unsigned long long)c->cycles);
  c->cop0[14]=bd?epc-4:epc; c->cop0[13]=(c->cop0[13]&~0x7c)|(code<<2); if(bd)c->cop0[13]|=0x80000000u; else c->cop0[13]&=~0x80000000u;
  c->cop0[12]=(sr&~0x3fu)|((sr<<2)&0x3f);
  c->pc=(sr&(1u<<22))?0xbfc00180u:0x80000080u; c->npc=c->pc+4; c->bd=c->bd_next=0; }

uint64_t g_run_until;
/* save state: so os campos de estado (RAM/scratch/BIOS sao tratados a parte; o cache de blocos e refeito depois com cpu_flush_blocks) */
void cpu_ss(SS*s,CPU*c){ ss_tag(s,"CPU_");
  SSA(s,c->r); SSV(s,c->hi); SSV(s,c->lo); SSV(s,c->pc); SSV(s,c->npc); SSV(s,c->ld_reg); SSV(s,c->ld_val); SSV(s,c->bd); SSV(s,c->bd_next);
  SSA(s,c->cop0); SSA(s,c->gted); SSA(s,c->gtec); SSV(s,c->istat); SSV(s,c->imask); SSV(s,c->cycles); SSV(s,c->insns); SSV(s,c->hook_pc); SSV(s,c->hook_hit); }
#define LIKELY(x) __builtin_expect(!!(x),1)
#define UNLIKELY(x) __builtin_expect(!!(x),0)
#define IRQC ((((c)->istat&(c)->imask)|((c)->cop0[13]&0x300))!=0)

/* ================= interpretador simples (referencia) ================= */
/* parte "antes da instrucao": interrupcoes. Igual ao laco antigo. */
static inline void irq_check(CPU*c){
  uint32_t*r=c->r;
    /* interrupcoes */
    /* bit 10 do Cause (IRQ externa) e derivado de istat&imask: so e materializado quando alguem le o Cause (mfc0) ou aqui, se ha algo pendente */
    if(__builtin_expect(((c->istat&c->imask)|(c->cop0[13]&0x300))!=0,0)){
      uint32_t sr=c->cop0[12], cause=(c->cop0[13]&~0x400u)|((c->istat&c->imask)?0x400u:0u); c->cop0[13]=cause;
      if((sr&1)&&(sr&cause&0xff00)){
        if(c->ld_reg){r[c->ld_reg]=c->ld_val;c->ld_reg=0;}
        take_exception(c,0,c->pc,c->bd_next); } }
}
/* executa UMA instrucao (sem checar interrupcao/gancho) */
static __attribute__((noinline)) void exec_one(CPU*c){
  uint32_t*r=c->r;
    uint32_t ipc=c->pc, w=fetch(c,ipc); int bd=c->bd_next; c->bd_next=0;
    c->pc=c->npc; c->npc+=4; c->cycles+=CPI; c->insns++;
    uint32_t lr=c->ld_reg,lv=c->ld_val; c->ld_reg=0;
    uint32_t op=w>>26,rs=(w>>21)&31,rt=(w>>16)&31,rd=(w>>11)&31,sh=(w>>6)&31,fn=w&63,imm=w&0xffff; int32_t si=S16(w);
    #define WR(i,v) do{uint32_t _v=(v);unsigned _i=(i);if(_i){r[_i]=_v;if(_i==lr)lr=0;}}while(0)
    #define LD(i,v) do{unsigned _i=(i);if(_i){c->ld_reg=_i;c->ld_val=(v);}}while(0)
    #define BRANCH(cond,tgt) do{c->bd_next=1;if(cond)c->npc=(tgt);}while(0)
    uint32_t bt=ipc+4+((uint32_t)si<<2);
    switch(op){
    case 0x00:
      switch(fn){
       case 0x00:WR(rd,r[rt]<<sh);break; case 0x02:WR(rd,r[rt]>>sh);break; case 0x03:WR(rd,(uint32_t)((int32_t)r[rt]>>sh));break;
       case 0x04:WR(rd,r[rt]<<(r[rs]&31));break; case 0x06:WR(rd,r[rt]>>(r[rs]&31));break; case 0x07:WR(rd,(uint32_t)((int32_t)r[rt]>>(r[rs]&31)));break;
       case 0x08:c->bd_next=1;c->npc=r[rs];break;
       case 0x09:{uint32_t t=r[rs];WR(rd,ipc+8);c->bd_next=1;c->npc=t;}break;
       case 0x0c:take_exception(c,8,ipc,bd);goto done; case 0x0d:take_exception(c,9,ipc,bd);goto done;
       case 0x10:WR(rd,c->hi);break; case 0x11:c->hi=r[rs];break; case 0x12:WR(rd,c->lo);break; case 0x13:c->lo=r[rs];break;
       case 0x18:{int64_t p=(int64_t)(int32_t)r[rs]*(int32_t)r[rt];c->lo=(uint32_t)p;c->hi=(uint32_t)(p>>32);}break;
       case 0x19:{uint64_t p=(uint64_t)r[rs]*r[rt];c->lo=(uint32_t)p;c->hi=(uint32_t)(p>>32);}break;
       case 0x1a:{int32_t a=r[rs],b=r[rt]; if(!b){c->lo=a<0?1:-1;c->hi=a;}else if(a==(int32_t)0x80000000&&b==-1){c->lo=a;c->hi=0;}else{c->lo=a/b;c->hi=a%b;}}break;
       case 0x1b:{uint32_t a=r[rs],b=r[rt]; if(!b){c->lo=-1;c->hi=a;}else{c->lo=a/b;c->hi=a%b;}}break;
       case 0x20:{int32_t a=r[rs],b=r[rt],s;if(__builtin_add_overflow(a,b,&s)){take_exception(c,12,ipc,bd);goto done;}WR(rd,s);}break;
       case 0x21:WR(rd,r[rs]+r[rt]);break;
       case 0x22:{int32_t a=r[rs],b=r[rt],s;if(__builtin_sub_overflow(a,b,&s)){take_exception(c,12,ipc,bd);goto done;}WR(rd,s);}break;
       case 0x23:WR(rd,r[rs]-r[rt]);break;
       case 0x24:WR(rd,r[rs]&r[rt]);break; case 0x25:WR(rd,r[rs]|r[rt]);break; case 0x26:WR(rd,r[rs]^r[rt]);break; case 0x27:WR(rd,~(r[rs]|r[rt]));break;
       case 0x2a:WR(rd,(int32_t)r[rs]<(int32_t)r[rt]);break; case 0x2b:WR(rd,r[rs]<r[rt]);break;
       default:take_exception(c,10,ipc,bd);goto done; }
      break;
    case 0x01:{ c->bd_next=1; int ge=(rt&1); int link=(rt&0x1e)==0x10; int neg=(int32_t)r[rs]<0; int cond=ge?!neg:neg;
      if(link)WR(31,ipc+8); if(cond)c->npc=bt; }break;
    case 0x02:c->bd_next=1;c->npc=((ipc+4)&0xf0000000)|((w&0x3ffffff)<<2);break;
    case 0x03:WR(31,ipc+8);c->bd_next=1;c->npc=((ipc+4)&0xf0000000)|((w&0x3ffffff)<<2);break;
    case 0x04:BRANCH(r[rs]==r[rt],bt);break; case 0x05:BRANCH(r[rs]!=r[rt],bt);break;
    case 0x06:BRANCH((int32_t)r[rs]<=0,bt);break; case 0x07:BRANCH((int32_t)r[rs]>0,bt);break;
    case 0x08:{int32_t a=r[rs],s;if(__builtin_add_overflow(a,si,&s)){take_exception(c,12,ipc,bd);goto done;}WR(rt,s);}break;
    case 0x09:WR(rt,r[rs]+(uint32_t)si);break; case 0x0a:WR(rt,(int32_t)r[rs]<si);break; case 0x0b:WR(rt,r[rs]<(uint32_t)si);break;
    case 0x0c:WR(rt,r[rs]&imm);break; case 0x0d:WR(rt,r[rs]|imm);break; case 0x0e:WR(rt,r[rs]^imm);break; case 0x0f:WR(rt,imm<<16);break;
    case 0x10:
      if(rs==0){ uint32_t v=c->cop0[rd]; if(rd==13)v=(v&~0x400u)|((c->istat&c->imask)?0x400u:0u); LD(rt,v); }
      else if(rs==4){ uint32_t v=r[rt]; if(rd==13)c->cop0[13]=(c->cop0[13]&~0x300)|(v&0x300); else if(rd==12||rd==3||rd==5||rd==6||rd==7||rd==9||rd==11)c->cop0[rd]=v; }
      else if(rs==0x10&&fn==0x10){uint32_t s=c->cop0[12];c->cop0[12]=(s&~0xfu)|((s>>2)&0xfu);}
      else {take_exception(c,10,ipc,bd);goto done;} break;
    case 0x12:
      if(w&(1u<<25)){gte_cmd(c,w&0x1ffffff);}
      else if(rs==0){LD(rt,gte_rd_data(c,rd));} else if(rs==2){LD(rt,gte_rd_ctl(c,rd));}
      else if(rs==4)gte_wr_data(c,rd,r[rt]); else if(rs==6)gte_wr_ctl(c,rd,r[rt]); break;
    case 0x20:{uint32_t v=ld8(c,r[rs]+si);LD(rt,(uint32_t)(int32_t)(int8_t)v);}break;
    case 0x21:{uint32_t v=ld16(c,r[rs]+si);LD(rt,(uint32_t)(int32_t)(int16_t)v);}break;
    case 0x22:{uint32_t a=r[rs]+si,wv=ld32(c,a&~3u),o=a&3;uint32_t cur=(lr==rt&&rt)?lv:r[rt];if(lr==rt)lr=0;
      static const uint32_t m[4]={0x00ffffff,0x0000ffff,0x000000ff,0};static const uint32_t s[4]={24,16,8,0};LD(rt,(cur&m[o])|(wv<<s[o]));}break;
    case 0x23:{uint32_t v=ld32(c,r[rs]+si);LD(rt,v);}break;
    case 0x24:{uint32_t v=ld8(c,r[rs]+si);LD(rt,v);}break;
    case 0x25:{uint32_t v=ld16(c,r[rs]+si);LD(rt,v);}break;
    case 0x26:{uint32_t a=r[rs]+si,wv=ld32(c,a&~3u),o=a&3;uint32_t cur=(lr==rt&&rt)?lv:r[rt];if(lr==rt)lr=0;
      static const uint32_t m[4]={0,0xff000000,0xffff0000,0xffffff00};static const uint32_t s[4]={0,8,16,24};LD(rt,(cur&m[o])|(wv>>s[o]));}break;
    case 0x28:st8(c,r[rs]+si,r[rt]);break; case 0x29:st16(c,r[rs]+si,r[rt]);break; case 0x2b:st32(c,r[rs]+si,r[rt]);break;
    case 0x2a:{uint32_t a=r[rs]+si,wv=ld32(c,a&~3u),o=a&3;static const uint32_t m[4]={0xffffff00,0xffff0000,0xff000000,0};static const uint32_t s[4]={24,16,8,0};st32(c,a&~3u,(wv&m[o])|(r[rt]>>s[o]));}break;
    case 0x2e:{uint32_t a=r[rs]+si,wv=ld32(c,a&~3u),o=a&3;static const uint32_t m[4]={0,0x000000ff,0x0000ffff,0x00ffffff};static const uint32_t s[4]={0,8,16,24};st32(c,a&~3u,(wv&m[o])|(r[rt]<<s[o]));}break;
    case 0x32:gte_wr_data(c,rt,ld32(c,r[rs]+si));break; case 0x3a:st32(c,r[rs]+si,gte_rd_data(c,rt));break;
    default:take_exception(c,10,ipc,bd);goto done; }
    done:
    if(lr)r[lr]=lv;
    r[0]=0;
}
static int g_ref=0;
void cpu_set_ref(int on){ g_ref=on?1:0; } int cpu_get_ref(void){ return g_ref; }
static void cpu_run_ref(CPU*c){
  while(c->cycles<g_run_until){
    irq_check(c);
    if(c->pc==c->hook_pc&&!c->bd_next){ uint32_t*r=c->r; if(c->ld_reg){r[c->ld_reg]=c->ld_val;c->ld_reg=0;} c->hook_hit=1; return; }   /* gancho (boot rapido) */
    exec_one(c); } }

/* ================= cache de blocos ================= */
typedef struct Ins{ const void*h; int32_t imm; uint8_t a,b,d,x; } Ins;     /* x: bit0 = nao e a ultima do bloco, bit2 = esta num delay slot de desvio */
typedef struct Block{ uint32_t pc,fall,n,gen; struct Block*lk[2]; uint32_t lkpc[2]; uint32_t idle_ok; Ins code[]; } Block;
#define NCH_RAM 8192                  /* pedacos de 256 bytes da RAM (2 MB) */
#define NCH_ALL (8192+2048)           /* + 512 KB de BIOS */
#define STRIKE_MAX 24                 /* escritas da CPU em codigo de um mesmo pedaco antes de desistir de cachea-lo (codigo auto-modificavel / dados junto do codigo) */
#define MAXBLK 64
static Block**ctab[NCH_ALL];          /* pedaco -> Block*[64] (indexado pela palavra dentro do pedaco) */
static uint8_t cflag[NCH_ALL], cstrike[NCH_ALL], cnocache[NCH_ALL];
static uint32_t code_gen=1;
static uint64_t st_blocks=0, st_bytes=0, st_idle=0;
#ifdef CPU_STATS
static uint64_t ST[16]; static const char*STN[16]={"until","ld_pend","unaligned","hook","arena","isc","irq_take","nolink","tail_fit","mid_exit","exc","slow_exec","blocks_run","chain",0,0};
#define STAT(i) (ST[i]++)
void cpu_stats_print(void){ for(int i=0;i<14;i++)fprintf(stderr,"[CPUSTAT] %-10s %llu\n",STN[i],(unsigned long long)ST[i]); }
#else
#define STAT(i) ((void)0)
#endif
/* arena de blocos: fatias grandes, liberadas todas juntas */
#define SLAB (1u<<20)
static uint8_t*slab_cur=NULL; static size_t slab_left=0; static uint8_t**slabs=NULL; static int nslabs=0, capslabs=0; static size_t arena_used=0; static int g_arena_full=0;
#define ARENA_MAX (24u<<20)
static void*arena_alloc(size_t n){
  n=(n+15)&~(size_t)15;
  if(n>slab_left){ size_t sz=n>SLAB?n:SLAB; uint8_t*p=(uint8_t*)malloc(sz); if(!p)return NULL;
    if(nslabs==capslabs){ capslabs=capslabs?capslabs*2:16; slabs=(uint8_t**)realloc(slabs,capslabs*sizeof*slabs); }
    slabs[nslabs++]=p; slab_cur=p; slab_left=sz; }
  void*r=slab_cur; slab_cur+=n; slab_left-=n; arena_used+=n; if(arena_used>ARENA_MAX)g_arena_full=1; return r; }
void cpu_flush_blocks(void){
  for(int i=0;i<NCH_ALL;i++){ free(ctab[i]); ctab[i]=NULL; }
  for(int i=0;i<nslabs;i++)free(slabs[i]); nslabs=0; slab_cur=NULL; slab_left=0; arena_used=0; g_arena_full=0;
  memset(cflag,0,sizeof cflag); memset(cstrike,0,sizeof cstrike); memset(cnocache,0,sizeof cnocache); code_gen++; st_blocks=st_bytes=0; }
void cpu_block_stats(uint64_t*b,uint64_t*by,uint64_t*idle){ if(b)*b=st_blocks; if(by)*by=st_bytes; if(idle)*idle=st_idle; }
static void inval_chunk(uint32_t ch,int strike){
  if(!cflag[ch])return;
  if(ctab[ch])memset(ctab[ch],0,64*sizeof(Block*));
  cflag[ch]=0; code_gen++;
  if(strike&&++cstrike[ch]>=STRIKE_MAX)cnocache[ch]=1; }
void cpu_inval_ram(uint32_t ofs,uint32_t len){
  if(!len)return; uint32_t a=(ofs&0x1fffff)>>8, b=((ofs+len-1)&0x1fffff)>>8;
  if(b<a){ for(uint32_t i=a;i<NCH_RAM;i++)inval_chunk(i,0); for(uint32_t i=0;i<=b;i++)inval_chunk(i,0); return; }
  for(uint32_t i=a;i<=b;i++)inval_chunk(i,0); }
static void smc(uint32_t o,uint32_t len){ uint32_t a=(o&0x1fffff)>>8,b=((o+len-1)&0x1fffff)>>8; inval_chunk(a,1); if(b!=a)inval_chunk(b,1); }

/* ---- operacoes ---- */
#define OPLIST(X) X(ADDU) X(SUBU) X(AND) X(OR) X(XOR) X(NOR) X(SLT) X(SLTU) X(SLLV) X(SRLV) X(SRAV) X(SLL) X(SRL) X(SRA) \
  X(ADDIU) X(SLTI) X(SLTIU) X(ANDI) X(ORI) X(XORI) X(LUI) X(ADD) X(SUB) X(ADDI) X(MULT) X(MULTU) X(DIV) X(DIVU) X(MFHI) X(MTHI) X(MFLO) X(MTLO) \
  X(J) X(JAL) X(JR) X(JALR) X(BEQ) X(BNE) X(BLEZ) X(BGTZ) X(BLTZ) X(BGEZ) X(BLTZAL) X(BGEZAL) \
  X(LB_I) X(LB_P) X(LBU_I) X(LBU_P) X(LH_I) X(LH_P) X(LHU_I) X(LHU_P) X(LW_I) X(LW_P) X(LWL_I) X(LWL_P) X(LWR_I) X(LWR_P) \
  X(MFC0_I) X(MFC0_P) X(MFC2_I) X(MFC2_P) X(CFC2_I) X(CFC2_P) \
  X(SB) X(SH) X(SW) X(SWL) X(SWR) X(LWC2) X(SWC2) X(MTC0) X(RFE) X(MTC2) X(CTC2) X(GTECMD) X(END)
enum {
#define X(n) OP_##n,
OPLIST(X)
#undef X
OP_COUNT };
static const void* const* LBL=NULL;   /* enderecos dos rotulos (preenchido pela 1a chamada de run_blocks) */
#define SINK 32
#define SHADOW 33
#define K_LD 1      /* gera valor com atraso de carga */
#define K_LWLR 2
#define K_EXC 4     /* pode levantar excecao (overflow) */
#define K_BR 8      /* desvio/salto */
#define K_BAD 16    /* nao entra no bloco */
typedef struct DI{ uint8_t ra,rb,dst,kind; } DI;     /* ra/rb: os campos a/b da Ins sao LEITURAS; dst: registrador escrito pela instrucao (0 = nenhum) */

/* decodifica uma instrucao. Devolve o Ins (h = id da operacao por enquanto) e as informacoes de uso de registradores. */
static void decode1(uint32_t w,uint32_t pc,Ins*o,DI*di){
  uint32_t op=w>>26,rs=(w>>21)&31,rt=(w>>16)&31,rd=(w>>11)&31,sh=(w>>6)&31,fn=w&63,imm=w&0xffff; int32_t si=(int16_t)imm;
  memset(o,0,sizeof*o); memset(di,0,sizeof*di);
  #define OPID(n) (o->h=(const void*)(uintptr_t)OP_##n)
  #define RR(n,A,B,D) do{ OPID(n); o->a=A; o->b=B; o->d=(D)?(D):SINK; di->ra=1; di->rb=1; di->dst=D; }while(0)
  switch(op){
  case 0x00:
    switch(fn){
      case 0x00:OPID(SLL);o->b=rt;o->d=rd?rd:SINK;o->imm=sh;di->rb=1;di->dst=rd;break;
      case 0x02:OPID(SRL);o->b=rt;o->d=rd?rd:SINK;o->imm=sh;di->rb=1;di->dst=rd;break;
      case 0x03:OPID(SRA);o->b=rt;o->d=rd?rd:SINK;o->imm=sh;di->rb=1;di->dst=rd;break;
      case 0x04:RR(SLLV,rs,rt,rd);break; case 0x06:RR(SRLV,rs,rt,rd);break; case 0x07:RR(SRAV,rs,rt,rd);break;
      case 0x08:OPID(JR);o->a=rs;di->ra=1;di->kind=K_BR;break;
      case 0x09:OPID(JALR);o->a=rs;o->d=rd?rd:SINK;di->ra=1;di->dst=rd;di->kind=K_BR;break;
      case 0x10:OPID(MFHI);o->d=rd?rd:SINK;di->dst=rd;break; case 0x11:OPID(MTHI);o->a=rs;di->ra=1;break;
      case 0x12:OPID(MFLO);o->d=rd?rd:SINK;di->dst=rd;break; case 0x13:OPID(MTLO);o->a=rs;di->ra=1;break;
      case 0x18:OPID(MULT);o->a=rs;o->b=rt;di->ra=di->rb=1;break; case 0x19:OPID(MULTU);o->a=rs;o->b=rt;di->ra=di->rb=1;break;
      case 0x1a:OPID(DIV);o->a=rs;o->b=rt;di->ra=di->rb=1;break;   case 0x1b:OPID(DIVU);o->a=rs;o->b=rt;di->ra=di->rb=1;break;
      case 0x20:RR(ADD,rs,rt,rd);di->kind=K_EXC;break; case 0x21:RR(ADDU,rs,rt,rd);break;
      case 0x22:RR(SUB,rs,rt,rd);di->kind=K_EXC;break; case 0x23:RR(SUBU,rs,rt,rd);break;
      case 0x24:RR(AND,rs,rt,rd);break; case 0x25:RR(OR,rs,rt,rd);break; case 0x26:RR(XOR,rs,rt,rd);break; case 0x27:RR(NOR,rs,rt,rd);break;
      case 0x2a:RR(SLT,rs,rt,rd);break; case 0x2b:RR(SLTU,rs,rt,rd);break;
      default:di->kind=K_BAD; }   /* syscall, break, instrucao invalida */
    break;
  case 0x01:{ int ge=(rt&1), link=(rt&0x1e)==0x10; OPID(BLTZ); o->h=(const void*)(uintptr_t)(ge?(link?OP_BGEZAL:OP_BGEZ):(link?OP_BLTZAL:OP_BLTZ)); o->a=rs; di->ra=1; o->imm=(int32_t)(pc+4+((uint32_t)si<<2)); di->kind=K_BR; if(link)di->dst=31; }break;
  case 0x02:OPID(J);o->imm=(int32_t)(((pc+4)&0xf0000000u)|((w&0x3ffffff)<<2));di->kind=K_BR;break;
  case 0x03:OPID(JAL);o->imm=(int32_t)(((pc+4)&0xf0000000u)|((w&0x3ffffff)<<2));di->kind=K_BR;di->dst=31;break;
  case 0x04:OPID(BEQ);o->a=rs;o->b=rt;di->ra=di->rb=1;o->imm=(int32_t)(pc+4+((uint32_t)si<<2));di->kind=K_BR;break;
  case 0x05:OPID(BNE);o->a=rs;o->b=rt;di->ra=di->rb=1;o->imm=(int32_t)(pc+4+((uint32_t)si<<2));di->kind=K_BR;break;
  case 0x06:OPID(BLEZ);o->a=rs;di->ra=1;o->imm=(int32_t)(pc+4+((uint32_t)si<<2));di->kind=K_BR;break;
  case 0x07:OPID(BGTZ);o->a=rs;di->ra=1;o->imm=(int32_t)(pc+4+((uint32_t)si<<2));di->kind=K_BR;break;
  #define RI(n,IMMV,K) do{ OPID(n); o->a=rs; o->d=rt?rt:SINK; o->imm=(IMMV); di->ra=1; di->dst=rt; di->kind=(K); }while(0)
  case 0x08:RI(ADDI,si,K_EXC);break; case 0x09:RI(ADDIU,si,0);break; case 0x0a:RI(SLTI,si,0);break; case 0x0b:RI(SLTIU,si,0);break;
  case 0x0c:RI(ANDI,(int32_t)imm,0);break; case 0x0d:RI(ORI,(int32_t)imm,0);break; case 0x0e:RI(XORI,(int32_t)imm,0);break;
  case 0x0f:OPID(LUI);o->d=rt?rt:SINK;o->imm=(int32_t)(imm<<16);di->dst=rt;break;
  case 0x10:
    if(rs==0){ OPID(MFC0_I); o->d=rt?rt:SINK; o->imm=rd; di->dst=rt; di->kind=K_LD; }
    else if(rs==4){ OPID(MTC0); o->b=rt; o->imm=rd; di->rb=1; }
    else if(rs==0x10&&fn==0x10){ OPID(RFE); }
    else di->kind=K_BAD; break;
  case 0x12:
    if(w&(1u<<25)){ OPID(GTECMD); o->imm=(int32_t)(w&0x1ffffff); }
    else if(rs==0){ OPID(MFC2_I); o->d=rt?rt:SINK; o->imm=rd; di->dst=rt; di->kind=K_LD; }
    else if(rs==2){ OPID(CFC2_I); o->d=rt?rt:SINK; o->imm=rd; di->dst=rt; di->kind=K_LD; }
    else if(rs==4){ OPID(MTC2); o->b=rt; o->imm=rd; di->rb=1; }
    else if(rs==6){ OPID(CTC2); o->b=rt; o->imm=rd; di->rb=1; }
    else OPID(SLL);   /* outros valores de rs: o interpretador simples nao faz nada (equivale a um nop, d=0 -> ralo) */
    if(o->h==(const void*)(uintptr_t)OP_SLL){ o->d=SINK; o->b=0; }
    break;
  #define LD(n,IMMV) do{ OPID(n); o->a=rs; o->d=rt?rt:SINK; o->imm=(IMMV); di->ra=1; di->dst=rt; di->kind=K_LD; }while(0)
  case 0x20:LD(LB_I,si);break; case 0x21:LD(LH_I,si);break; case 0x23:LD(LW_I,si);break; case 0x24:LD(LBU_I,si);break; case 0x25:LD(LHU_I,si);break;
  case 0x22:LD(LWL_I,si);o->b=rt;di->kind=K_LD|K_LWLR;break; case 0x26:LD(LWR_I,si);o->b=rt;di->kind=K_LD|K_LWLR;break;
  #define ST(n) do{ OPID(n); o->a=rs; o->b=rt; o->imm=si; di->ra=di->rb=1; }while(0)
  case 0x28:ST(SB);break; case 0x29:ST(SH);break; case 0x2b:ST(SW);break; case 0x2a:ST(SWL);break; case 0x2e:ST(SWR);break;
  case 0x32:OPID(LWC2);o->a=rs;o->b=rt;o->imm=si;di->ra=1;break;
  case 0x3a:OPID(SWC2);o->a=rs;o->b=rt;o->imm=si;di->ra=1;break;
  default:di->kind=K_BAD; }
}

static Block*build(CPU*c,uint32_t pc){
  uint32_t pa=pc&0x1fffffffu; const uint8_t*base; uint32_t off,ch;
  if(pa<0x800000u){ off=pa&0x1fffff; base=c->ram; ch=off>>8; }
  else if(pa-0x1fc00000u<0x80000u){ off=pa-0x1fc00000u; base=c->bios; ch=8192+(off>>8); }
  else return NULL;
  if(cnocache[ch]||(pc&3))return NULL;
  uint32_t nmax=(256-(off&255))>>2; if(nmax>MAXBLK)nmax=MAXBLK;
  Ins t[MAXBLK]; DI di[MAXBLK]; uint32_t n=0;
  uint32_t hook=c->hook_pc;
  while(n<nmax){
    uint32_t w; memcpy(&w,base+off+4*n,4); uint32_t ipc=pc+4*n;
    if(n&&ipc==hook)break;                                   /* o gancho (boot rapido) precisa cair no comeco de um bloco */
    decode1(w,ipc,&t[n],&di[n]);
    if(di[n].kind&K_BAD)break;
    if(di[n].kind&K_BR){                                      /* desvio: precisa do delay slot no mesmo bloco, e ele nao pode ser desvio nem estranho */
      if(n+1>=nmax)break;
      uint32_t w2; memcpy(&w2,base+off+4*(n+1),4); Ins t2; DI d2; decode1(w2,ipc+4,&t2,&d2);
      if((d2.kind&(K_BAD|K_BR))||(ipc+4==hook))break;
      t[n+1]=t2; di[n+1]=d2; n+=2; break; }
    n++; }
  /* atrasos de carga: cada carga com a instrucao seguinte no bloco usa o modelo "imediato" (escreve ja e guarda o valor antigo em r[SHADOW]);
     se a seguinte reescreve o mesmo registrador de forma complicada, o bloco termina antes da carga. A ultima carga do bloco usa o modelo "pendente". */
  for(;;){ int again=0;
    for(uint32_t i=0;i+1<n;i++){
      if(!(di[i].kind&K_LD)||di[i].dst==0)continue;
      const DI*d=&di[i+1];
      if(d->dst==di[i].dst&&(d->kind&(K_EXC|K_LD))){ n=i; again=1; break; }     /* cancelamento com excecao / outra carga no mesmo registrador: deixa o interpretador simples */
    }
    if(!again)break; }
  if(n==0){ /* nada aproveitavel aqui */ }
  uint32_t ninst=n;
  Block*b=(Block*)arena_alloc(sizeof(Block)+(size_t)(ninst+1)*sizeof(Ins)); if(!b)return NULL;
  memset(b,0,sizeof(Block)); b->pc=pc; b->n=ninst; b->fall=pc+4*ninst; b->gen=code_gen;
  for(uint32_t i=0;i<ninst;i++){
    Ins o=t[i];
    if(di[i].kind&K_LD){
      int fused=(i+1<ninst)&&di[i].dst!=0;
      if(i+1>=ninst&&di[i].dst!=0) o.h=(const void*)(uintptr_t)((unsigned)(uintptr_t)o.h+1);      /* variante _P (pendente) */
      if(fused&&(di[i+1].dst==di[i].dst)){ o.d=SINK; }                                        /* o seguinte (sem excecao) reescreve o registrador: a carga some, so o acesso ao barramento fica */
      else if(fused){ Ins*nx=&t[i+1]; const DI*d=&di[i+1]; unsigned rt=di[i].dst;
        if(d->ra&&nx->a==rt)nx->a=SHADOW; if(d->rb&&nx->b==rt)nx->b=SHADOW; }
    }
    t[i]=o; }
  { int ok=(ninst>0); for(uint32_t i=0;i<ninst&&ok;i++){ unsigned id=(unsigned)(uintptr_t)t[i].h; if(di[i].kind&K_LD)id&=~0u;
      switch(id){
        case OP_ADDU: case OP_SUBU: case OP_AND: case OP_OR: case OP_XOR: case OP_NOR: case OP_SLT: case OP_SLTU: case OP_SLLV: case OP_SRLV: case OP_SRAV:
        case OP_SLL: case OP_SRL: case OP_SRA: case OP_ADDIU: case OP_SLTI: case OP_SLTIU: case OP_ANDI: case OP_ORI: case OP_XORI: case OP_LUI:
        case OP_MULT: case OP_MULTU: case OP_DIV: case OP_DIVU: case OP_MFHI: case OP_MTHI: case OP_MFLO: case OP_MTLO:
        case OP_J: case OP_JAL: case OP_JR: case OP_JALR: case OP_BEQ: case OP_BNE: case OP_BLEZ: case OP_BGTZ: case OP_BLTZ: case OP_BGEZ: case OP_BLTZAL: case OP_BGEZAL:
        case OP_LB_I: case OP_LBU_I: case OP_LH_I: case OP_LHU_I: case OP_LW_I: case OP_LWL_I: case OP_LWR_I:
        case OP_LB_P: case OP_LBU_P: case OP_LH_P: case OP_LHU_P: case OP_LW_P: case OP_LWL_P: case OP_LWR_P: break;
        default: ok=0; } }
    b->idle_ok=ok; }
  for(uint32_t i=0;i<ninst;i++){
    Ins o=t[i]; o.h=LBL[(unsigned)(uintptr_t)o.h];
    o.x=(i+1<ninst)?1:0;
    if(i>0&&(di[i-1].kind&K_BR))o.x|=4;
    b->code[i]=o; }
  memset(&b->code[ninst],0,sizeof(Ins)); b->code[ninst].h=LBL[OP_END];
  cflag[ch]=1;
  if(!ctab[ch]){ ctab[ch]=(Block**)calloc(64,sizeof(Block*)); if(!ctab[ch])return NULL; }
  ctab[ch][(off>>2)&63]=b; st_blocks++; st_bytes+=sizeof(Block)+(size_t)(ninst+1)*sizeof(Ins);
  return b; }
static inline Block*find_block(CPU*c,uint32_t pc){
  uint32_t pa=pc&0x1fffffffu, ch, off;
  if(LIKELY(pa<0x800000u)){ off=pa&0x1fffff; ch=off>>8; }
  else if(pa-0x1fc00000u<0x80000u){ off=pa-0x1fc00000u; ch=8192+(off>>8); }
  else return NULL;
  Block**t=ctab[ch]; Block*b=t?t[(off>>2)&63]:NULL;
  if(LIKELY(b!=NULL&&b->pc==pc)) return b->n?b:NULL;    /* o bloco guarda enderecos ABSOLUTOS (alvos, ra): o mesmo codigo visto por outro segmento (KUSEG/KSEG0/KSEG1) e outro bloco */
  b=build(c,pc); return (b&&b->n)?b:NULL; }

/* ---- execucao de blocos ---- */
#define NEXT do{ ins++; goto *ins->h; }while(0)
#define H(n) H_##n:
#define KIDX ((uint32_t)(ins-blk->code))
#define LINK (blk->pc+4u*KIDX+8u)
#define IOSYNC (c->cycles=cyc+(uint64_t)CPI*(KIDX+1))
#define IOFIN (cyc=c->cycles-(uint64_t)CPI*(KIDX+1))
#define RD8(OUT,ADDR) do{ uint32_t _p=(ADDR)&0x1fffffffu; if(LIKELY(_p<0x800000u))(OUT)=c->ram[_p&0x1fffff]; else if(_p-0x1f800000u<0x400u)(OUT)=c->scratch[_p-0x1f800000u]; \
  else if(_p-0x1fc00000u<0x80000u)(OUT)=c->bios[_p-0x1fc00000u]; else{ iocnt++; IOSYNC; (OUT)=bus_rd(c,_p,1)&0xffu; IOFIN; } }while(0)
#define RD16(OUT,ADDR) do{ uint32_t _p=(ADDR)&0x1fffffffu; uint16_t _t; if(LIKELY(_p<0x800000u)){ memcpy(&_t,c->ram+(_p&0x1fffff),2); (OUT)=_t; } else if(_p-0x1f800000u<0x400u){ memcpy(&_t,c->scratch+(_p-0x1f800000u),2); (OUT)=_t; } \
  else if(_p-0x1fc00000u<0x80000u){ memcpy(&_t,c->bios+(_p-0x1fc00000u),2); (OUT)=_t; } else{ iocnt++; IOSYNC; (OUT)=bus_rd(c,_p,2)&0xffffu; IOFIN; } }while(0)
#define RD32(OUT,ADDR) do{ uint32_t _p=(ADDR)&0x1fffffffu; if(LIKELY(_p<0x800000u))memcpy(&(OUT),c->ram+(_p&0x1fffff),4); else if(_p-0x1f800000u<0x400u)memcpy(&(OUT),c->scratch+(_p-0x1f800000u),4); \
  else if(_p-0x1fc00000u<0x80000u)memcpy(&(OUT),c->bios+(_p-0x1fc00000u),4); else{ iocnt++; IOSYNC; (OUT)=bus_rd(c,_p,4); IOFIN; } }while(0)
/* escritas: hit=1 -> escreveu em codigo ja decodificado (ou um DMA invalidou); hit=2 -> escrita de E/S (pode ter mudado interrupcoes/fatia) */
#define WRSZ(ADDR,VAL,SZ,TY) do{ uint32_t _p=(ADDR)&0x1fffffffu; TY _v=(TY)(VAL); \
  if(LIKELY(_p<0x800000u)){ uint32_t _o=_p&0x1fffff; memcpy(c->ram+_o,&_v,SZ); if(UNLIKELY(cflag[_o>>8]|cflag[(_o+SZ-1)>>8])){ smc(_o,SZ); hit=1; } } \
  else if(_p-0x1f800000u<0x400u)memcpy(c->scratch+(_p-0x1f800000u),&_v,SZ); \
  else{ uint32_t _g=code_gen; IOSYNC; bus_wr(c,_p,_v,SZ); IOFIN; hit=(code_gen!=_g)?1:2; } }while(0)
#define WR8(A,V) WRSZ(A,V,1,uint8_t)
#define WR16(A,V) WRSZ(A,V,2,uint16_t)
#define WR32(A,V) WRSZ(A,V,4,uint32_t)
#define ST_TAIL do{ if((ins->x&1)&&UNLIKELY(hit)){ if(hit==1||IRQC||cyc+(uint64_t)CPI*(KIDX+1)>=g_run_until)goto MID_EXIT; } NEXT; }while(0)
#define DEST_I(V) do{ uint32_t _dv=(V); unsigned _dd=ins->d; r[SHADOW]=r[_dd]; r[_dd]=_dv; }while(0)
#define DEST_P(V) do{ c->ld_reg=ins->d; c->ld_val=(V); }while(0)
#define LOADOP(NM,...) H(NM##_I){ uint32_t _v; __VA_ARGS__; DEST_I(_v); NEXT; } H(NM##_P){ uint32_t _v; __VA_ARGS__; DEST_P(_v); NEXT; }

static void run_blocks(CPU*c,Block*blk){
  if(UNLIKELY(blk==NULL)){
    static const void* const tbl[OP_COUNT]={
#define X(n) &&H_##n,
    OPLIST(X)
#undef X
    }; LBL=tbl; return; }
  uint32_t*r=c->r; Ins*ins=blk->code; uint64_t cyc=c->cycles; uint32_t nxt=blk->fall; int hit; uint32_t iocnt=0, io_mark=0; Block*idle_blk=NULL; uint32_t idle_snap[34];
  goto *ins->h;
  H(ADDU){ r[ins->d]=r[ins->a]+r[ins->b]; NEXT; }
  H(SUBU){ r[ins->d]=r[ins->a]-r[ins->b]; NEXT; }
  H(AND){ r[ins->d]=r[ins->a]&r[ins->b]; NEXT; }
  H(OR){ r[ins->d]=r[ins->a]|r[ins->b]; NEXT; }
  H(XOR){ r[ins->d]=r[ins->a]^r[ins->b]; NEXT; }
  H(NOR){ r[ins->d]=~(r[ins->a]|r[ins->b]); NEXT; }
  H(SLT){ r[ins->d]=(int32_t)r[ins->a]<(int32_t)r[ins->b]; NEXT; }
  H(SLTU){ r[ins->d]=r[ins->a]<r[ins->b]; NEXT; }
  H(SLLV){ r[ins->d]=r[ins->b]<<(r[ins->a]&31); NEXT; }
  H(SRLV){ r[ins->d]=r[ins->b]>>(r[ins->a]&31); NEXT; }
  H(SRAV){ r[ins->d]=(uint32_t)((int32_t)r[ins->b]>>(r[ins->a]&31)); NEXT; }
  H(SLL){ r[ins->d]=r[ins->b]<<ins->imm; NEXT; }
  H(SRL){ r[ins->d]=r[ins->b]>>ins->imm; NEXT; }
  H(SRA){ r[ins->d]=(uint32_t)((int32_t)r[ins->b]>>ins->imm); NEXT; }
  H(ADDIU){ r[ins->d]=r[ins->a]+(uint32_t)ins->imm; NEXT; }
  H(SLTI){ r[ins->d]=(int32_t)r[ins->a]<ins->imm; NEXT; }
  H(SLTIU){ r[ins->d]=r[ins->a]<(uint32_t)ins->imm; NEXT; }
  H(ANDI){ r[ins->d]=r[ins->a]&(uint32_t)ins->imm; NEXT; }
  H(ORI){ r[ins->d]=r[ins->a]|(uint32_t)ins->imm; NEXT; }
  H(XORI){ r[ins->d]=r[ins->a]^(uint32_t)ins->imm; NEXT; }
  H(LUI){ r[ins->d]=(uint32_t)ins->imm; NEXT; }
  H(ADD){ int32_t s; if(__builtin_add_overflow((int32_t)r[ins->a],(int32_t)r[ins->b],&s))goto EXC_OVF; r[ins->d]=(uint32_t)s; NEXT; }
  H(SUB){ int32_t s; if(__builtin_sub_overflow((int32_t)r[ins->a],(int32_t)r[ins->b],&s))goto EXC_OVF; r[ins->d]=(uint32_t)s; NEXT; }
  H(ADDI){ int32_t s; if(__builtin_add_overflow((int32_t)r[ins->a],(int32_t)ins->imm,&s))goto EXC_OVF; r[ins->d]=(uint32_t)s; NEXT; }
  H(MULT){ int64_t p=(int64_t)(int32_t)r[ins->a]*(int32_t)r[ins->b]; c->lo=(uint32_t)p; c->hi=(uint32_t)(p>>32); NEXT; }
  H(MULTU){ uint64_t p=(uint64_t)r[ins->a]*r[ins->b]; c->lo=(uint32_t)p; c->hi=(uint32_t)(p>>32); NEXT; }
  H(DIV){ int32_t a=r[ins->a],b=r[ins->b]; if(!b){ c->lo=a<0?1:-1; c->hi=a; } else if(a==(int32_t)0x80000000&&b==-1){ c->lo=a; c->hi=0; } else { c->lo=a/b; c->hi=a%b; } NEXT; }
  H(DIVU){ uint32_t a=r[ins->a],b=r[ins->b]; if(!b){ c->lo=-1; c->hi=a; } else { c->lo=a/b; c->hi=a%b; } NEXT; }
  H(MFHI){ r[ins->d]=c->hi; NEXT; }  H(MTHI){ c->hi=r[ins->a]; NEXT; }
  H(MFLO){ r[ins->d]=c->lo; NEXT; }  H(MTLO){ c->lo=r[ins->a]; NEXT; }
  /* desvios: so calculam o destino em nxt; o delay slot e a proxima instrucao do bloco */
  H(J){ nxt=(uint32_t)ins->imm; NEXT; }
  H(JAL){ r[31]=LINK; nxt=(uint32_t)ins->imm; NEXT; }
  H(JR){ nxt=r[ins->a]; NEXT; }
  H(JALR){ uint32_t t=r[ins->a]; r[ins->d]=LINK; nxt=t; NEXT; }
  H(BEQ){ nxt=r[ins->a]==r[ins->b]?(uint32_t)ins->imm:LINK; NEXT; }
  H(BNE){ nxt=r[ins->a]!=r[ins->b]?(uint32_t)ins->imm:LINK; NEXT; }
  H(BLEZ){ nxt=(int32_t)r[ins->a]<=0?(uint32_t)ins->imm:LINK; NEXT; }
  H(BGTZ){ nxt=(int32_t)r[ins->a]>0?(uint32_t)ins->imm:LINK; NEXT; }
  H(BLTZ){ nxt=(int32_t)r[ins->a]<0?(uint32_t)ins->imm:LINK; NEXT; }
  H(BGEZ){ nxt=(int32_t)r[ins->a]>=0?(uint32_t)ins->imm:LINK; NEXT; }
  H(BLTZAL){ int cnd=(int32_t)r[ins->a]<0; r[31]=LINK; nxt=cnd?(uint32_t)ins->imm:LINK; NEXT; }
  H(BGEZAL){ int cnd=(int32_t)r[ins->a]>=0; r[31]=LINK; nxt=cnd?(uint32_t)ins->imm:LINK; NEXT; }
  /* cargas */
  LOADOP(LB, {uint32_t t; RD8(t,r[ins->a]+(uint32_t)ins->imm); _v=(uint32_t)(int32_t)(int8_t)t;})
  LOADOP(LBU,{uint32_t t; RD8(t,r[ins->a]+(uint32_t)ins->imm); _v=t;})
  LOADOP(LH, {uint32_t t; RD16(t,r[ins->a]+(uint32_t)ins->imm); _v=(uint32_t)(int32_t)(int16_t)t;})
  LOADOP(LHU,{uint32_t t; RD16(t,r[ins->a]+(uint32_t)ins->imm); _v=t;})
  LOADOP(LW, {uint32_t t; RD32(t,r[ins->a]+(uint32_t)ins->imm); _v=t;})
  LOADOP(LWL,{uint32_t a=r[ins->a]+(uint32_t)ins->imm,wv,o=a&3; RD32(wv,a&~3u); uint32_t cur=r[ins->b];
     static const uint32_t m[4]={0x00ffffff,0x0000ffff,0x000000ff,0}; static const uint32_t s[4]={24,16,8,0}; _v=(cur&m[o])|(wv<<s[o]);})
  LOADOP(LWR,{uint32_t a=r[ins->a]+(uint32_t)ins->imm,wv,o=a&3; RD32(wv,a&~3u); uint32_t cur=r[ins->b];
     static const uint32_t m[4]={0,0xff000000,0xffff0000,0xffffff00}; static const uint32_t s[4]={0,8,16,24}; _v=(cur&m[o])|(wv>>s[o]);})
  LOADOP(MFC0,{ unsigned rd=ins->imm; uint32_t v=c->cop0[rd]; if(rd==13)v=(v&~0x400u)|((c->istat&c->imask)?0x400u:0u); _v=v; })
  LOADOP(MFC2,{ _v=gte_rd_data(c,ins->imm); })
  LOADOP(CFC2,{ _v=gte_rd_ctl(c,ins->imm); })
  /* escritas */
  H(SB){ hit=0; WR8(r[ins->a]+(uint32_t)ins->imm,r[ins->b]); ST_TAIL; }
  H(SH){ hit=0; WR16(r[ins->a]+(uint32_t)ins->imm,r[ins->b]); ST_TAIL; }
  H(SW){ hit=0; WR32(r[ins->a]+(uint32_t)ins->imm,r[ins->b]); ST_TAIL; }
  H(SWL){ hit=0; uint32_t a=r[ins->a]+(uint32_t)ins->imm,wv,o=a&3; RD32(wv,a&~3u); static const uint32_t m[4]={0xffffff00,0xffff0000,0xff000000,0}; static const uint32_t s[4]={24,16,8,0};
    WR32(a&~3u,(wv&m[o])|(r[ins->b]>>s[o])); ST_TAIL; }
  H(SWR){ hit=0; uint32_t a=r[ins->a]+(uint32_t)ins->imm,wv,o=a&3; RD32(wv,a&~3u); static const uint32_t m[4]={0,0x000000ff,0x0000ffff,0x00ffffff}; static const uint32_t s[4]={0,8,16,24};
    WR32(a&~3u,(wv&m[o])|(r[ins->b]<<s[o])); ST_TAIL; }
  H(LWC2){ uint32_t t; RD32(t,r[ins->a]+(uint32_t)ins->imm); gte_wr_data(c,ins->b,t); NEXT; }
  H(SWC2){ hit=0; uint32_t v=gte_rd_data(c,ins->b); WR32(r[ins->a]+(uint32_t)ins->imm,v); ST_TAIL; }
  H(MTC2){ gte_wr_data(c,ins->imm,r[ins->b]); NEXT; }
  H(CTC2){ gte_wr_ctl(c,ins->imm,r[ins->b]); NEXT; }
  H(GTECMD){ gte_cmd(c,(uint32_t)ins->imm); NEXT; }
  H(MTC0){ uint32_t v=r[ins->b]; unsigned rd=ins->imm;
    if(rd==13)c->cop0[13]=(c->cop0[13]&~0x300u)|(v&0x300); else if(rd==12||rd==3||rd==5||rd==6||rd==7||rd==9||rd==11)c->cop0[rd]=v;
    if((ins->x&1)&&((rd==12&&(v&0x10000))||IRQC))goto MID_EXIT;     /* IsC ligado muda como as proximas escritas se comportam; ou uma interrupcao ficou pendente */
    NEXT; }
  H(RFE){ uint32_t s=c->cop0[12]; c->cop0[12]=(s&~0xfu)|((s>>2)&0xfu); if((ins->x&1)&&IRQC)goto MID_EXIT; NEXT; }
  H(END){
    { uint32_t n=blk->n; cyc+=(uint64_t)CPI*n; c->insns+=n; }
   CHAIN:
    STAT(13);
    if(UNLIKELY(cyc>=g_run_until||c->ld_reg||(nxt&3)||nxt==c->hook_pc||g_arena_full||(c->cop0[12]&0x10000))){ if(cyc>=g_run_until)STAT(0); else if(c->ld_reg)STAT(1); else if(nxt&3)STAT(2); else STAT(5); goto RET; }
    if(UNLIKELY(IRQC)){   /* mesma logica do laco simples: materializa o bit 10 do Cause; se a interrupcao vai ser aceita, volta ao despachante */
      uint32_t sr=c->cop0[12], cause=(c->cop0[13]&~0x400u)|((c->istat&c->imask)?0x400u:0u); c->cop0[13]=cause;
      if((sr&1)&&(sr&cause&0xff00)){ STAT(6); goto RET; } }
    { Block*nb; int sl=(nxt==blk->fall);
      if(UNLIKELY(blk->gen!=code_gen)){ blk->gen=code_gen; blk->lk[0]=blk->lk[1]=NULL; }
      nb=blk->lk[sl]; if(UNLIKELY(nb==NULL||blk->lkpc[sl]!=nxt)){ nb=find_block(c,nxt); if(!nb){ STAT(7); goto RET; } blk->lk[sl]=nb; blk->lkpc[sl]=nxt; }
      if(UNLIKELY(nb==blk&&blk->idle_ok)){      /* laco de espera: se uma volta inteira nao muda nenhum registrador (nem HI/LO), nao leu E/S e nao escreveu na memoria, as proximas voltas sao identicas ate o fim da fatia -> avanca o relogio de uma vez */
        if(idle_blk==blk&&iocnt==io_mark&&memcmp(r,idle_snap,32*4)==0&&c->hi==idle_snap[32]&&c->lo==idle_snap[33]){
          uint64_t step=(uint64_t)CPI*blk->n, avail=g_run_until-cyc, lim=(uint64_t)CPI*(blk->n-1);
          if(avail>lim){ uint64_t m=(avail-lim-1)/step+1; cyc+=m*step; c->insns+=m*blk->n; st_idle+=m; } }
        else{ memcpy(idle_snap,r,32*4); idle_snap[32]=c->hi; idle_snap[33]=c->lo; idle_blk=blk; io_mark=iocnt; } }
      else idle_blk=NULL;
      if(cyc+(uint64_t)CPI*(nb->n-1)>=g_run_until){ STAT(8); goto RET; }
      blk=nb; ins=blk->code; nxt=blk->fall; goto *ins->h; } }
  MID_EXIT:{ STAT(9); uint32_t k=KIDX; nxt=blk->pc+4u*(k+1); cyc+=(uint64_t)CPI*(k+1); c->insns+=k+1; goto RET; }
  EXC_OVF:{ STAT(10); uint32_t k=KIDX; c->cycles=cyc+(uint64_t)CPI*(k+1); c->insns+=k+1; take_exception(c,12,blk->pc+4u*k,(ins->x>>2)&1); c->r[0]=0; return; }
  RET: c->pc=nxt; c->npc=nxt+4; c->bd_next=0; c->cycles=cyc; r[0]=0; return;
}

void cpu_run(CPU*c,uint64_t until){
  g_run_until=until;
  if(UNLIKELY(g_ref)){ cpu_run_ref(c); return; }
  if(UNLIKELY(LBL==NULL))run_blocks(c,NULL);
  while(c->cycles<g_run_until){
    irq_check(c);
    if(c->pc==c->hook_pc&&!c->bd_next){ uint32_t*r=c->r; if(c->ld_reg){r[c->ld_reg]=c->ld_val;c->ld_reg=0;} c->hook_hit=1; return; }
    if(LIKELY(!c->bd_next&&!c->ld_reg&&c->npc==c->pc+4&&!(c->pc&3)&&!(c->cop0[12]&0x10000))){
      if(UNLIKELY(g_arena_full))cpu_flush_blocks();
      Block*b=find_block(c,c->pc);
      if(b&&c->cycles+(uint64_t)CPI*(b->n-1)<g_run_until){ STAT(12); run_blocks(c,b); continue; } }
    STAT(11); exec_one(c); } }
