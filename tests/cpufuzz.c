/* cpufuzz: teste diferencial do interpretador simples (REF=1) contra o de blocos (REF=0) com programas MIPS ALEATORIOS.
   Gera um programa a partir da semente, roda alguns quadros (com VBlank, timers e a rotina de excecao de verdade) e imprime um hash do estado
   a cada quadro. As duas saidas precisam ser identicas. Cobre: atrasos de carga em todas as combinacoes (registradores poucos = muitos conflitos),
   LWL/LWR/SWL/SWR, delay slots (inclusive desvio no delay slot e carga no delay slot), overflow de ADD/SUB/ADDI, syscall/break/instrucao invalida,
   mfc0/mtc0 (SR, Cause), RFE, GTE, escritas de E/S (I_STAT/I_MASK/timers/SPU), RAM espelhada (KSEG0/KSEG1), scratchpad, BIOS e escrita no proprio codigo.
   uso:  REF=0|1 cpufuzz bios.bin semente [quadros]   (a semente escolhe tambem o "perfil" do programa) */
#include "psx.h"
#include "emu.h"
CPU* psx_cpu(void);
static uint64_t rs_;
static uint32_t rnd(void){ rs_^=rs_<<13; rs_^=rs_>>7; rs_^=rs_<<17; return (uint32_t)(rs_>>16); }
static uint32_t rn(uint32_t n){ return rnd()%n; }
#define R_(rs,rt,rd,sh,fn) (((uint32_t)(rs)<<21)|((uint32_t)(rt)<<16)|((uint32_t)(rd)<<11)|((uint32_t)(sh)<<6)|(fn))
#define I_(op,rs,rt,imm) (((uint32_t)(op)<<26)|((uint32_t)(rs)<<21)|((uint32_t)(rt)<<16)|((uint32_t)(imm)&0xffff))
#define CODE 0x80010000u
#define DATA 0x80020000u
static uint32_t prog[4096]; static int np;
static int hot[4]={8,9,10,11}; static int nhot;
static int src_reg(void){ int k=rn(100); if(k<60)return hot[rn(nhot)]; if(k<90)return 2+rn(14); if(k<95)return 0; return 22+rn(4); }
static int dst_reg(void){ int k=rn(100); if(k<65)return hot[rn(nhot)]; if(k<92)return 2+rn(14); if(k<96)return 0; if(k<98)return 31; return 22+rn(4); }
static void emit(uint32_t w){ if(np<4000)prog[np++]=w; }
static uint32_t rand_imm(void){ int k=rn(10); if(k<3)return rn(16); if(k<5)return 0xffff-rn(16); if(k<7)return 0x7fff-rn(4); if(k<8)return 0x8000+rn(4); return rnd()&0xffff; }
static void set_t8(uint32_t v){ emit(I_(0x0f,0,24,v>>16)); emit(I_(0x0d,24,24,v&0xffff)); }
/* 1 instrucao "simples" (pode ser delay slot) */
static uint32_t simple(void){
  int k=rn(100);
  if(k<18){ static const int fn[]={0x21,0x23,0x24,0x25,0x26,0x27,0x2a,0x2b,0x20,0x22,0x04,0x06,0x07}; return R_(src_reg(),src_reg(),dst_reg(),0,fn[rn(13)]); }
  if(k<26){ static const int fn[]={0x00,0x02,0x03}; return R_(0,src_reg(),dst_reg(),rn(32),fn[rn(3)]); }
  if(k<38){ static const int op[]={0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x08}; return I_(op[rn(7)],src_reg(),dst_reg(),rand_imm()); }
  if(k<41)return I_(0x0f,0,dst_reg(),rand_imm());
  if(k<46){ static const int fn[]={0x18,0x19,0x1a,0x1b}; return R_(src_reg(),src_reg(),0,0,fn[rn(4)]); }
  if(k<50){ static const int fn[]={0x10,0x12}; return R_(0,0,dst_reg(),0,fn[rn(2)]); }
  if(k<52){ static const int fn[]={0x11,0x13}; return R_(src_reg(),0,0,0,fn[rn(2)]); }
  /* memoria: base em s0..s5 (16..21) */
  int base, off; int pick=rn(100);
  if(pick<50){ base=16; off=rn(0x3f0); }              /* RAM KSEG0 */
  else if(pick<62){ base=20; off=rn(0x3f0); }         /* RAM KSEG1 (espelho) */
  else if(pick<76){ base=17; off=rn(0x3fc); }         /* scratchpad */
  else if(pick<82){ base=19; off=rn(0x3f0); }         /* BIOS (leitura; escrita ignorada) */
  else if(pick<90){ base=18; static const int io[]={0x70,0x74,0x100,0x104,0x108,0x110,0x114,0x118,0x120,0x124,0x128,0x814,0x800,0xc00,0xc10,0xd80,0xd88,0xdaa,0xda6,0x1040<0?0:0x44}; off=io[rn(20)]; }
  else { base=21; off=rn(1200)*4+rn(4); }             /* o proprio codigo (leitura/escrita: codigo auto-modificavel) */
  if(base==21&&rn(4)!=0)off&=~3;
  k=rn(100);
  if(k<45){ static const int op[]={0x20,0x21,0x23,0x24,0x25,0x22,0x26}; return I_(op[rn(7)],base,dst_reg(),off); }
  if(k<85){ static const int op[]={0x28,0x29,0x2b,0x2a,0x2e}; int o=op[rn(5)]; if(base==21&&rn(3))o=0x2b; if(base==18&&(rn(2)))o=0x2b; return I_(o,base,src_reg(),off); }
  if(k<90)return I_(0x32,base,rn(32),off);   /* lwc2 */
  if(k<94)return I_(0x3a,base,rn(32),off);   /* swc2 */
  if(k<96)return (0x10u<<26)|(0u<<21)|((uint32_t)dst_reg()<<16)|((uint32_t)(rn(2)?13:12)<<11);   /* mfc0 */
  if(k<98)return (0x12u<<26)|((uint32_t)(rn(2)?0:2)<<21)|((uint32_t)dst_reg()<<16)|((uint32_t)rn(32)<<11);   /* mfc2/cfc2 */
  if(k<99)return (0x12u<<26)|((uint32_t)(rn(2)?4:6)<<21)|((uint32_t)src_reg()<<16)|((uint32_t)rn(32)<<11);   /* mtc2/ctc2 */
  return (0x12u<<26)|(1u<<25)|(0x400012u&0x1ffffff)|(rn(64)<<0);   /* comando GTE */
}
static uint32_t branch(int idx,int total){
  int k=rn(100); int tgt=(int)rn(total+1);       /* alvo: indice absoluto no programa */
  int off=tgt-(idx+1); if(off>30)off=30; if(off<-30)off=-30;
  if(k<22)return I_(0x04,src_reg(),src_reg(),off); if(k<44)return I_(0x05,src_reg(),src_reg(),off);
  if(k<52)return I_(0x06,src_reg(),0,off); if(k<60)return I_(0x07,src_reg(),0,off);
  if(k<68)return I_(0x01,src_reg(),0,off);      /* bltz */
  if(k<76)return I_(0x01,src_reg(),1,off);      /* bgez */
  if(k<80)return I_(0x01,src_reg(),16,off);     /* bltzal */
  if(k<84)return I_(0x01,src_reg(),17,off);     /* bgezal */
  if(k<88)return I_(0x01,src_reg(),2+rn(14),off);  /* variantes do campo rt de REGIMM */
  if(k<94)return (0x02u<<26)|(((CODE>>2)+tgt)&0x3ffffff);
  if(k<97)return (0x03u<<26)|(((CODE>>2)+tgt)&0x3ffffff);
  if(k<99)return R_(31,0,0,0,0x08);             /* jr ra */
  return R_(src_reg(),0,dst_reg(),0,0x09);      /* jalr */
}
static void emit_ctl(void){ /* mexe no SR/Cause/I_MASK por um t8 conhecido */
      static const uint32_t sr[]={0x00000001,0x0000ff01,0x00000401,0x00000000,0x00010001,0x00010000,0x0000fd01,0x00000003,0x00000301,0x00000000,0x0000ff00,0x00000101};
      int w=rn(8); if(w<3){ set_t8(sr[rn(12)]); emit((0x10u<<26)|(4u<<21)|(24u<<16)|(12u<<11)); }
      else if(w==3){ set_t8(rn(2)?0x300:0x100); emit((0x10u<<26)|(4u<<21)|(24u<<16)|(13u<<11)); }
      else if(w<6){ set_t8(rn(3)?0x7ff:rn(0x7ff)); emit(I_(0x2b,18,24,0x74)); }               /* sw t8,I_MASK */
      else if(w==6){ emit(I_(0x2b,18,0,0x70)); }                                                   /* sw zero,I_STAT (limpa) */
      else emit((0x10u<<26)|(0x10u<<21)|0x10);                                                   /* rfe */ }
static int grp=0; static uint32_t g_seed=0;
static void gen(int total,int profile){
  np=0; nhot=profile%3==0?2:profile%3==1?3:4;     /* poucos registradores = muitos conflitos de atraso de carga */
  for(int i=0;i<4;i++)hot[i]=8+i;
  int pb=profile>>2;                              /* intensidades */
  grp=(g_seed%3==1)?14:0;
  while(np<total){
    if(grp&&rn(100)<grp){ emit_ctl(); if(rn(3)==0)emit(simple()); continue; }
    if(rn(100)<1){ /* salto para o mesmo codigo por outro segmento (KUSEG/KSEG0/KSEG1): os blocos guardam enderecos absolutos */
      static const uint32_t seg[]={0x00000000u,0x80000000u,0xa0000000u}; uint32_t t=seg[rn(3)]|(CODE&0x1fffffffu)|(4u*rn(total)); set_t8(t); emit(R_(24,0,rn(2)?31:0,0,rn(2)?0x08:0x09)); emit(simple()); continue; }
    int k=rn(100);
    if(k<14+4*(pb&1)){ int idx=np; uint32_t b=branch(idx,total); emit(b);
      int kk=rn(100); if(kk<55)emit(simple()); else if(kk<70)emit(0); else if(kk<82){ /* delay slot: carga */ emit(I_(0x23,16,dst_reg(),rn(0x3f0))); }
      else if(kk<88)emit(branch(np,total));        /* desvio no delay slot */
      else if(kk<92)emit(R_(0,0,0,0,0x0c));        /* syscall no delay slot */
      else emit(simple()); }
    else if(k<17){ emit(R_(0,0,0,rn(1000),0x0c)); }                       /* syscall */
    else if(k<18){ emit(R_(0,0,0,rn(1000),0x0d)); }                       /* break */
    else if(k<19+(pb&2)){ emit((rn(2)?0x13u<<26:0x1fu<<26)|rn(1<<20)); }   /* instrucao invalida / coprocessador 3 */
    else if(k<20){ emit((0x11u<<26)|rn(1<<20)); }                         /* COP1 */
    else if(k<22){ emit_ctl(); }
    else if(k<24){ set_t8(rn(8)==0?0x2000:rnd()); emit(I_(0x2b,18,24,0x100+16*rn(3)+4*(rn(3)))); }   /* timers: contador/modo/alvo */
    else if(k<26){ int tg=rn(3); set_t8(0x1000|rn(0x300)|((rn(2))?0x40:0)|0x10|0x20); emit(I_(0x2b,18,24,0x104+16*tg)); set_t8(100+rn(5000)); emit(I_(0x2b,18,24,0x108+16*tg)); }
    else emit(simple());
  }
  /* volta ao inicio */
  emit((0x02u<<26)|((CODE>>2)&0x3ffffff)); emit(0);
}
/* programas dirigidos (semente >= 1000000): cada um exercita UMA condicao de saida no meio de um bloco */
static void gen_directed(uint32_t seed){
  np=0; int v=seed%6;
  for(int i=0;i<6;i++)emit(I_(0x09,8,8,1));                                 /* addiu t0,t0,1 */
  if(v==0){ emit(I_(0x0f,0,24,0)); emit(I_(0x0d,24,24,1)); emit(I_(0x2b,18,24,0x74)); }   /* sw 1,I_MASK: habilita uma interrupcao ja pendente */
  else if(v==1){ emit((0x10u<<26)|(0x10u<<21)|0x10); }                                      /* rfe com IEp=1: liga IE */
  else if(v==2){ emit(I_(0x0f,0,24,0)); emit(I_(0x0d,24,24,0x401)); emit((0x10u<<26)|(4u<<21)|(24u<<16)|(12u<<11)); }   /* mtc0 SR=0x401 */
  else if(v==3){ emit(I_(0x0f,0,24,0x2529)); emit(I_(0x0d,24,24,0x0077)); int tgt=np+3; emit(I_(0x2b,21,24,tgt*4)); }   /* sw t8,codigo+3: reescreve uma instrucao logo adiante no mesmo bloco */
  else if(v==4){ emit(I_(0x0f,0,24,0)); emit(I_(0x0d,24,24,1)); emit(I_(0x29,18,24,0x74)); }       /* sh 1,I_MASK */
  else { /* DMA6 (OTC) escrevendo por cima do codigo logo adiante, no mesmo bloco */
    emit(I_(0x0f,0,24,0x0800)); emit(I_(0x0d,24,24,0x4321)); emit(I_(0x2b,18,24,0xf0));                    /* DPCR: habilita o canal 6 */
    uint32_t m=(CODE&0x1fffff)+4*(np+14); emit(I_(0x0f,0,24,m>>16)); emit(I_(0x0d,24,24,m&0xffff)); emit(I_(0x2b,18,24,0xe0));   /* MADR (alto) */
    emit(I_(0x0f,0,24,0)); emit(I_(0x0d,24,24,8)); emit(I_(0x2b,18,24,0xe4));                              /* BCR = 8 palavras */
    emit(I_(0x0f,0,24,0x1100)); emit(I_(0x0d,24,24,0x0002)); emit(I_(0x2b,18,24,0xe8)); }                  /* CHCR: inicia */
  for(int i=0;i<12;i++)emit(I_(0x09,9,9,3));                               /* addiu t1,t1,3 */
  emit((0x02u<<26)|((CODE>>2)&0x3ffffff)); emit(0); }
/* programas de "laco de espera" (seed >= 2000000; tipo = (seed/6)%6; SR/IRQ pelo mesmo mapa dos dirigidos): exercitam o salto exato de lacos ociosos do nucleo de blocos */
static void gen_idle(uint32_t seed){
  np=0; int v=(seed/6)%6; int L;
  emit(I_(0x2b,16,0,0)); emit(I_(0x2b,16,0,4)); for(int i=0;i<4;i++)emit(I_(0x09,8,8,1));
  L=np;
  if(v==0){ emit(I_(0x23,16,8,0)); emit(0); emit(I_(0x04,8,0,(uint32_t)(L-(np+1)))); emit(0); }                         /* lw t0,0(s0); nop; beq t0,zero,L; nop */
  else if(v==1){ emit(I_(0x09,9,9,0)); emit(I_(0x0a,9,10,5)); emit(I_(0x05,10,0,(uint32_t)(L-(np+1)))); emit(0); }       /* addiu t1,t1,0; slti t2,t1,5; bne t2,zero,L; nop */
  else if(v==2){ emit(I_(0x23,16,8,0)); emit(0); emit(I_(0x04,8,0,(uint32_t)(L-(np+1)))); emit(I_(0x23,16,11,4)); }       /* carga no delay slot */
  else if(v==3){ emit(I_(0x0f,0,10,1)); emit(I_(0x0d,10,10,0x86a0)); L=np; emit(I_(0x09,9,9,1)); emit(I_(0x05,9,10,(uint32_t)(L-(np+1)))); emit(0); }   /* contador finito de 100000 voltas */
  else if(v==4){ emit(R_(9,9,0,0,0x18)); emit(R_(0,0,11,0,0x12)); emit(R_(0,0,12,0,0x10)); emit(I_(0x04,0,0,(uint32_t)(L-(np+1)))); emit(0); }   /* mult/mflo/mfhi: ponto fixo com HI/LO */
  else { emit(R_(9,10,9,0,0x26)); emit(R_(10,9,10,0,0x26)); emit(I_(0x04,0,0,(uint32_t)(L-(np+1)))); emit(0); }            /* xor alternante: periodo 2, sem ponto fixo */
  for(int i=0;i<5;i++)emit(I_(0x09,12,12,1));
  emit((0x02u<<26)|((CODE>>2)&0x3ffffff)); emit(0); }
static uint64_t h64(uint64_t h,const void*p,size_t n){ const uint8_t*b=p; for(size_t i=0;i<n;i++){ h^=b[i]; h*=1099511628211ull; } return h; }
int main(int argc,char**argv){
  if(argc<3)return 1; uint32_t seed=atoi(argv[2]); g_seed=seed; int frames=argc>3?atoi(argv[3]):3; rs_=0x9e3779b97f4a7c15ull^((uint64_t)seed*0x2545F4914F6CDD1Dull); for(int i=0;i<8;i++)rnd();
  if(psx_init(argv[1]))return 2;
  int profile=seed%12; int total=200+rn(1200);
  if(seed>=2000000)gen_idle(seed); else if(seed>=1000000)gen_directed(seed); else gen(total,profile);
  psx_reset(); CPU*c=psx_cpu(); c->cycles=0; c->insns=0; psx_reset();
  cpu_set_ref(getenv("REF")&&atoi(getenv("REF")));
  /* programa e dados */
  uint32_t*ram=(uint32_t*)c->ram; for(int i=0;i<np;i++)ram[((CODE&0x1fffff)>>2)+i]=prog[i];
  for(int i=0;i<1024;i++)ram[((DATA&0x1fffff)>>2)+i]=rnd();
  for(int i=0;i<256;i++)((uint32_t*)c->scratch)[i]=rnd();
  /* rotina de excecao em 0x80000080 (BEV=0) */
  static const uint32_t hnd[]={
    (0x10u<<26)|(26u<<16)|(13u<<11),                 /* mfc0 k0,Cause */
    (0x10u<<26)|(27u<<16)|(14u<<11),                 /* mfc0 k1,EPC */
    I_(0x0c,26,26,0x7c),                             /* andi k0,k0,0x7c */
    I_(0x04,26,0,2),                                 /* beq k0,zero,+2 (interrupcao: volta ao EPC) */
    0,                                               /* nop */
    I_(0x09,27,27,4),                                /* addiu k1,k1,4 (excecao: pula a instrucao) */
    I_(0x0f,0,26,0x1f80),                            /* lui k0,0x1f80 */
    I_(0x2b,26,0,0x1070),                            /* sw zero,0x1070(k0)  (confirma I_STAT) */
    R_(27,0,0,0,0x08),                               /* jr k1 */
    (0x10u<<26)|(0x10u<<21)|0x10 };                  /* rfe (delay slot) */
  for(unsigned i=0;i<sizeof hnd/4;i++)ram[(0x80>>2)+i]=hnd[i];
  for(int i=2;i<16;i++)c->r[i]=rnd(); for(int i=22;i<26;i++)c->r[i]=rnd();
  c->r[16]=DATA; c->r[17]=0x1f800000u; c->r[18]=0x1f801000u; c->r[19]=0xbfc00000u+(rn(2)?0:0x1000); c->r[20]=0xa0000000u|DATA; c->r[21]=CODE; c->r[29]=DATA+0x800; c->r[31]=CODE;
  static const uint32_t sr0[]={0x00000000,0x00000001,0x0000ff01,0x00000401,0x00000101};
  c->cop0[12]=sr0[seed%5]; if(seed>=1000000){ int v=seed%6; c->cop0[12]=(v==0||v==4)?0x401:(v==1)?0x0000ff04:0; } c->cop0[13]=0; c->pc=CODE; c->npc=CODE+4; c->bd_next=0; c->ld_reg=0; c->istat=((seed/12)%2)?0x7ff:0; c->imask=(seed%2)?0x7ff:0; if(seed>=1000000){ int v=seed%6; c->istat=1; c->imask=(v==1||v==2)?1:0; }
  if(getenv("SLICE")){   /* depuracao: fatias de K ciclos, sem dispositivos; imprime pc/regs a cada fatia */
    int K=atoi(getenv("SLICE")), N=getenv("NSLICE")?atoi(getenv("NSLICE")):100000;
    for(int i=0;i<N;i++){ cpu_run(c,c->cycles+K); uint64_t h=1469598103934665603ull; if(i%64==63){ h=h64(h,c->ram,0x200000); h=h64(h,c->scratch,0x400); } h=h64(h,c->r,32*4); h=h64(h,&c->hi,4); h=h64(h,&c->lo,4); h=h64(h,c->cop0,32*4); h=h64(h,&c->ld_reg,4); if(c->ld_reg)h=h64(h,&c->ld_val,4);
      printf("i%d pc=%08x npc=%08x bd=%d ld=%u/%08x cyc=%llu insns=%llu h=%016llx\n",i,c->pc,c->npc,c->bd_next,c->ld_reg,c->ld_val,(unsigned long long)c->cycles,(unsigned long long)c->insns,(unsigned long long)h);
      if(getenv("DUMP")){ for(int k=0;k<34;k++)printf(" r%d=%08x",k,c->r[k]); printf(" hi=%08x lo=%08x\n",c->hi,c->lo); for(int k=0;k<16;k++)printf(" c%d=%08x",k,c->cop0[k]); printf("\n"); } }
    return 0; }
  for(int f=0;f<frames;f++){ psx_set_pad(0xffff); psx_run_frame();
    uint64_t h=1469598103934665603ull;
    h=h64(h,c->ram,0x200000); h=h64(h,c->scratch,0x400); h=h64(h,c->r,32*4); h=h64(h,&c->hi,4); h=h64(h,&c->lo,4); h=h64(h,&c->pc,4); h=h64(h,&c->npc,4); h=h64(h,c->cop0,32*4);
    h=h64(h,&c->ld_reg,4); if(c->ld_reg)h=h64(h,&c->ld_val,4); h=h64(h,&c->istat,4); h=h64(h,&c->imask,4); h=h64(h,&c->bd_next,4);
    printf("s%u f%d pc=%08x npc=%08x cyc=%llu insns=%llu sr=%08x cause=%08x h=%016llx\n",seed,f,c->pc,c->npc,(unsigned long long)c->cycles,(unsigned long long)c->insns,c->cop0[12],c->cop0[13],(unsigned long long)h); }
  if(getenv("DUMPW")){ uint32_t a=strtoul(getenv("DUMPW"),0,16); for(int i=0;i<40;i++)printf("%08x ",((uint32_t*)c->ram)[((a&0x1fffff)>>2)+i]); printf("\n"); }
  return 0; }
