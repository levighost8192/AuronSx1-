/* Teste do protocolo do controle (digital e DualShock) em emu/sio.c, sem precisar de BIOS.
   gcc -O1 -I emu tests/padtest.c emu/sio.c -o padtest && ./padtest */
#include "emu.h"
uint16_t g_pad=0xffff; uint64_t g_run_until=~0ull; void irq_raise(CPU*c,int n){(void)c;(void)n;}
int sio_selftest_xfer(const uint8_t*tx,int n,uint8_t*rx); void sio_set_pad_type(int t); void sio_set_analog_req(int on); void sio_set_analog_real(int on); int sio_pad_seen(void); void sio_set_sticks(int,int,int,int); int sio_pad_mode(void); void sio_reset(void);
static int fails=0;
static void xfer(const char*nome,const uint8_t*tx,int n,const uint8_t*esp,int acks){   /* esp[0] = 0xFF sempre (byte de endereco) */
  uint8_t rx[16]={0}; int a=sio_selftest_xfer(tx,n,rx); int ok=(a==acks); for(int i=0;i<n;i++)if(rx[i]!=esp[i])ok=0;
  printf("%s %-34s rx=",ok?"ok  ":"FALHA",nome); for(int i=0;i<n;i++)printf("%02X ",rx[i]); printf("acks=%d\n",a); if(!ok){ fails++; printf("     esperado: "); for(int i=0;i<n;i++)printf("%02X ",esp[i]); printf("acks=%d\n",acks); } }
#define X(nome,acks,...) do{ const uint8_t t[]={__VA_ARGS__}; (void)t; }while(0)
#define POLL5(nome,lo,hi) do{ uint8_t t[]={1,0x42,0,0,0}, e[]={0xff,0x41,0x5a,lo,hi}; xfer(nome,t,5,e,4); }while(0)
#define POLL9(nome,btlo,bthi,rx,ry,lx,ly) do{ uint8_t t[]={1,0x42,0,0,0,0,0,0,0}, e[]={0xff,0x73,0x5a,btlo,bthi,rx,ry,lx,ly}; xfer(nome,t,9,e,8); }while(0)
static void cfg_enter(void){ uint8_t t[]={1,0x43,0,1,0}, rx[16]; sio_selftest_xfer(t,5,rx); }                     /* 5 bytes: como um jogo faz com o controle em modo digital */
static void cfg_exit(void){ uint8_t t[]={1,0x43,0,0,0,0,0,0,0}, rx[16]; sio_selftest_xfer(t,9,rx); }
static void cfg_mode(int mode,int key){ uint8_t t[]={1,0x44,0,(uint8_t)mode,(uint8_t)key,0,0,0,0}, rx[16]; sio_selftest_xfer(t,9,rx); }
int main(void){
  /* ---- controle digital puro (tipo 0) ---- */
  sio_reset(); g_pad=0xffff;
  POLL5("digital: poll",0xff,0xff);
  g_pad=0xfffe; { uint8_t t[]={1,0x43,0,1,0}, e[]={0xff,0x41,0x5a,0xfe,0xff}; xfer("digital: 0x43 ignorado (SELECT)",t,5,e,4); }
  /* ---- DualShock: COMECA EM MODO DIGITAL (como o hardware) ---- */
  g_pad=0xffff; sio_set_pad_type(1); sio_set_sticks(0x80,0x80,0x80,0x80);
  POLL5("dualshock: ID 41, 2 bytes (digital)",0xff,0xff);
  if(sio_pad_mode()!=1){ printf("FALHA modo inicial=%d (esperado 1)\n",sio_pad_mode()); fails++; }
  /* ---- analogico esquerdo -> cruz (jogo que ve um controle digital): 8 direcoes, zona morta e histerese ---- */
  sio_set_sticks(10,200,30,40);  POLL5("stick (10,200): ESQ+BAIXO",0x3f,0xff);
  sio_set_sticks(250,150,0,0);   POLL5("stick (250,150): so DIREITA (quase reto)",0xdf,0xff);
  sio_set_sticks(250,200,0,0);   POLL5("stick (250,200): DIREITA+BAIXO",0x9f,0xff);
  sio_set_sticks(250,185,0,0);   POLL5("histerese: BAIXO continua (47% > 34%)",0x9f,0xff);
  sio_set_sticks(250,165,0,0);   POLL5("BAIXO solta (30% < 34%)",0xdf,0xff);
  sio_set_sticks(250,185,0,0);   POLL5("e nao volta (47% < 50%)",0xdf,0xff);
  sio_set_sticks(128,60,0,0);    POLL5("stick para cima: CIMA",0xef,0xff);
  sio_set_sticks(150,128,0,0);   POLL5("dentro da zona morta: nada",0xff,0xff);
  sio_set_sticks(180,128,0,0);   POLL5("passa de 40%: DIREITA liga",0xdf,0xff);
  sio_set_sticks(166,128,0,0);   POLL5("histerese radial: continua em 30%",0xdf,0xff);
  sio_set_sticks(160,128,0,0);   POLL5("abaixo de 28%: desliga",0xff,0xff);
  sio_set_sticks(0x80,0x80,0x80,0x80);
  /* ---- jogo que NAO conhece o DualShock + usuario liga o Analog: continua digital (ID 41), nada "irreconhecivel" ---- */
  sio_reset(); sio_set_analog_req(1);
  POLL5("analog pedido, jogo digital: segue ID 41",0xff,0xff);
  sio_set_sticks(250,128,0,0); POLL5("  ...e o stick vira cruz",0xdf,0xff); sio_set_sticks(0x80,0x80,0x80,0x80);
  /* ---- "analogico real" (jogos antigos de Dual Analog que so olham o ID) ---- */
  sio_set_analog_real(1);
  POLL9("analogico real: ID 73 sem configurar",0xff,0xff,0x80,0x80,0x80,0x80);
  sio_set_sticks(10,200,30,40); POLL9("  stick no analogico, sem cruz por cima",0xff,0xff,30,40,10,200); sio_set_sticks(0x80,0x80,0x80,0x80);
  sio_set_analog_req(0); POLL5("  Analog desligado: volta ao ID 41",0xff,0xff);
  sio_set_analog_real(0);
  /* ---- jogo com DualShock: 1a conversa. Nunca muda o comprimento da transferencia no meio dela (acks=4 nas de 5 bytes) ---- */
  sio_reset(); sio_set_analog_req(0);
  cfg_enter(); if(!sio_pad_seen()){ printf("FALHA: 43h/01 deveria marcar 'jogo conhece o DualShock'\n"); fails++; }
  { uint8_t t[]={1,0x45,0,0,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0x01,0x02,0x00,0x02,0x01,0x00}; xfer("0x45 status (LED apagado)",t,9,e,8); }
  { uint8_t t[]={1,0x46,0,0,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0,0,0x01,0x02,0x00,0x0a}; xfer("0x46 param 0",t,9,e,8); }
  { uint8_t t[]={1,0x46,0,1,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0,0,0x01,0x01,0x01,0x14}; xfer("0x46 param 1",t,9,e,8); }
  { uint8_t t[]={1,0x47,0,0,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0,0,2,0,1,0}; xfer("0x47",t,9,e,8); }
  { uint8_t t[]={1,0x4c,0,0,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0,0,0,0x04,0,0}; xfer("0x4C param 0",t,9,e,8); }
  { uint8_t t[]={1,0x4c,0,1,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0,0,0,0x07,0,0}; xfer("0x4C param 1",t,9,e,8); }
  { uint8_t t[]={1,0x4d,0,0,1,0xff,0xff,0xff,0xff}, e[]={0xff,0xf3,0x5a,0xff,0xff,0xff,0xff,0xff,0xff}; xfer("0x4D (vibracao) 1a vez",t,9,e,8); }
  { uint8_t t[]={1,0x4d,0,0,1,0xff,0xff,0xff,0xff}, e[]={0xff,0xf3,0x5a,0,1,0xff,0xff,0xff,0xff}; xfer("0x4D devolve o valor antigo",t,9,e,8); }
  { uint8_t t[]={1,0x42,0,0,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0xff,0xff,0x80,0x80,0x80,0x80}; xfer("0x42 em config: 6 bytes mesmo em digital",t,9,e,8); }
  cfg_mode(1,3);   /* analogico + trava */
  { uint8_t t[]={1,0x45,0,0,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0x01,0x02,0x01,0x02,0x01,0x00}; xfer("0x45 status (LED ligado)",t,9,e,8); }
  cfg_exit();
  POLL9("jogo travou o analogico: ID 73, 6 bytes",0xff,0xff,0x80,0x80,0x80,0x80);
  if(sio_pad_mode()!=2){ printf("FALHA modo=%d (esperado 2)\n",sio_pad_mode()); fails++; }
  sio_set_analog_req(1); sio_set_analog_req(0);
  POLL9("botao Analog ignorado com a trava",0xff,0xff,0x80,0x80,0x80,0x80);
  /* ---- jogo com DualShock sem trava: o botao Analog alterna o modo ---- */
  sio_reset(); sio_set_analog_req(0); cfg_enter(); cfg_exit();
  POLL5("conhece o DualShock, nada pediu: digital",0xff,0xff);
  sio_set_analog_req(1); POLL9("botao Analog liga: ID 73",0xff,0xff,0x80,0x80,0x80,0x80);
  sio_set_analog_req(0); POLL5("botao Analog desliga: ID 41",0xff,0xff);
  cfg_enter(); cfg_mode(1,0); cfg_exit(); POLL9("jogo liga o analogico sem trava",0xff,0xff,0x80,0x80,0x80,0x80);
  sio_set_analog_req(1); sio_set_analog_req(0); POLL5("usuario ainda pode desligar (sem trava)",0xff,0xff);
  cfg_enter(); cfg_mode(0,3); cfg_exit(); POLL5("jogo trava o digital",0xff,0xff);
  sio_set_analog_req(1); POLL5("Analog ignorado: digital travado",0xff,0xff);
  /* ---- usuario ja estava em analogico quando o jogo faz a 1a conversa: vale na hora (transferencia de 5 bytes intacta) ---- */
  sio_reset(); sio_set_analog_req(1);
  { uint8_t t[]={1,0x43,0,1,0}, e[]={0xff,0x41,0x5a,0xff,0xff}; xfer("43h em digital com Analog ligado: 5 bytes, 4 acks",t,5,e,4); }
  { uint8_t t[]={1,0x43,0,0,0,0,0,0,0}, e[]={0xff,0xf3,0x5a,0,0,0,0,0,0}; xfer("43h sai da config",t,9,e,8); }
  POLL9("e o analogico passa a valer",0xff,0xff,0x80,0x80,0x80,0x80);
  /* ---- reset do console volta ao modo digital; o pedido do usuario continua ---- */
  sio_reset(); POLL5("reset: DualShock volta digital",0xff,0xff);
  sio_set_analog_req(0);
  /* ---- stick direito nunca mexe na cruz; L3/R3 so em analogico ---- */
  g_pad=0xfff9; sio_set_sticks(128,128,250,128); POLL5("digital: L3/R3 escondidos",0xff,0xff); g_pad=0xffff;
  sio_set_pad_type(0); POLL5("voltou ao controle digital puro",0xff,0xff);
  printf(fails?"\n%d FALHA(S)\n":"\nTODOS OS TESTES PASSARAM\n",fails); return fails?1:0; }
