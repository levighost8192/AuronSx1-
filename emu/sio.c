/* SIO0: controle digital OU DualShock/analogico (porta 1) e cartao de memoria virtual de 128 KB (porta 1). */
#include "emu.h"
static uint32_t ctrl,mode_r,baud; static uint8_t rx; static int rx_full=0,dsr=0,irqf=0; static uint64_t rx_at=0,dsr_off=0; static int pending=0,pend_ack=0; static int ack_wait=0; static uint64_t ack_at=0; static uint8_t pend_byte=0;
static int dev=0,idx=0; static uint8_t card[128*1024]; static int card_flag=0x08; static uint8_t cur_chk; static uint16_t cur_addr; static int card_init=0; static char card_path[1024]="";
static uint8_t cmdc; static uint8_t sbuf[128]; static int ok;   /* transferencia em andamento com o cartao (antes eram locais estaticos de device_byte) */
static void card_format_blank(void){
  memset(card,0,sizeof card);
  uint8_t*h=card; h[0]='M';h[1]='C'; uint8_t x=0; for(int i=0;i<127;i++)x^=h[i]; h[127]=x;                 /* quadro 0: cabecalho */
  for(int f=1;f<=15;f++){ uint8_t*d=card+f*128; d[0]=0xa0; d[8]=0xff; d[9]=0xff; uint8_t c=0; for(int i=0;i<127;i++)c^=d[i]; d[127]=c; }  /* diretorio: livre */
  for(int f=16;f<=35;f++){ uint8_t*d=card+f*128; d[0]=d[1]=d[2]=d[3]=0xff; d[8]=0xff; d[9]=0xff; uint8_t c=0; for(int i=0;i<127;i++)c^=d[i]; d[127]=c; } /* setores defeituosos: nenhum */
  memcpy(card+63*128,card,128); }
void sio_set_memcard(const char*path){ snprintf(card_path,sizeof card_path,"%s",path?path:"");
  int loaded=0; FILE*f=card_path[0]?fopen(card_path,"rb"):NULL;
  if(f){ size_t n=fread(card,1,sizeof card,f); fclose(f); if(n==sizeof card&&card[0]=='M'&&card[1]=='C')loaded=1; }
  if(!loaded){ card_format_blank(); card_flag=0x08; if(card_path[0]){ FILE*o=fopen(card_path,"wb"); if(o){fwrite(card,1,sizeof card,o);fclose(o);} } }  /* cartao novo ja formatado */
  else card_flag=0x00;
  card_init=1; }
/* grava de forma atomica: escreve num arquivo temporario e so entao troca pelo cartao. Se o app for fechado/morto no meio da gravacao,
   o cartao anterior continua inteiro (antes o arquivo podia ficar truncado e as saves eram perdidas). */
static void card_save(void){ if(!card_path[0])return; char tmp[sizeof card_path+8]; snprintf(tmp,sizeof tmp,"%s.tmp",card_path);
  FILE*f=fopen(tmp,"wb"); if(!f){ f=fopen(card_path,"wb"); if(f){fwrite(card,1,sizeof card,f);fclose(f);} return; }
  size_t n=fwrite(card,1,sizeof card,f); int ok=(n==sizeof card)&&fflush(f)==0; fclose(f);
  if(ok){ if(rename(tmp,card_path)!=0){ FILE*g=fopen(card_path,"wb"); if(g){fwrite(card,1,sizeof card,g);fclose(g);} remove(tmp); } } else remove(tmp); }
/* ---------- DualShock (controle analogico) ----------
   Tipo 0 = controle digital (ID 0x41; responde 0x41 5A + 2 bytes a QUALQUER comando). Tipo 1 = DualShock, que o app deixa SEMPRE ligado.
   Como o hardware, o DualShock COMECA EM MODO DIGITAL (ID 0x41, 2 bytes de resposta): para o jogo ele e um controle digital ate alguem mudar o modo.
   Quem muda o modo: (1) o proprio jogo, pelo modo de configuracao (comandos 43h/44h/45h/46h/47h/4Ch/4Dh, ID 0xF3), que liga o modo analogico (ID 0x73,
   6 bytes: botoes, RX RY LX LY; 0x00 = esquerda/cima, 0x80 = centro, 0xFF = direita/baixo) e pode TRAVAR o botao Analog; (2) o "botao Analog",
   que no app e o botao redondo da tela (sio_set_analog_req). O tipo do controle NUNCA muda durante o jogo (antes a troca D-pad/analogico trocava o tipo
   0x41 <-> 0x73 com o estado zerado, e o jogo passava a ver um controle desconhecido).
   Jogo que nunca fala com o DualShock (nunca entrou no modo de configuracao): por padrao continua vendo um controle digital mesmo com o botao Analog ligado
   (o analogico esquerdo vira a cruz, em 8 direcoes) - assim nenhum jogo "perde" o controle. Jogos antigos de Dual Analog, que so olham o ID 0x73 e nao
   configuram nada, precisam da opcao "analogico real" (sio_set_analog_real): ai o botao Analog muda o ID de verdade, como no controle fisico.
   Vibracao: aceita e ignora. */
static int pad_type=0, ds_analog=0, ds_lock=0, ds_cfg=0, ds_tcfg=0, ds_seen=0, ds_par=0, ds_req=0, ds_real=0, ds_fb=0, ds_n=2; static uint8_t ds_cmd=0, ds_ax[4]={0x80,0x80,0x80,0x80}, ds_rum[6]={0xff,0xff,0xff,0xff,0xff,0xff};
/* jogo que ainda nao falou com o DualShock: modo analogico so se o usuario pediu E escolheu o "analogico real" */
static void ds_apply_unseen(void){ if(!ds_seen&&!ds_lock)ds_analog=(ds_real&&ds_req)?1:0; }
static void ds_reset_state(void){ ds_analog=0; ds_lock=0; ds_cfg=0; ds_tcfg=0; ds_seen=0; ds_par=0; ds_cmd=0; ds_fb=0; memset(ds_rum,0xff,sizeof ds_rum); ds_apply_unseen(); }
void sio_set_pad_type(int t){ t=t?1:0; if(t!=pad_type){ pad_type=t; ds_reset_state(); } }
int  sio_get_pad_type(void){ return pad_type; }
/* "botao Analog": true = o usuario quer o modo analogico. So age quando o pedido MUDA e se o jogo nao travou o botao (comando 44h, chave 3). */
void sio_set_analog_req(int on){ on=on?1:0; if(on==ds_req)return; ds_req=on; if(ds_lock)return; if(ds_seen)ds_analog=on; else ds_apply_unseen(); }
void sio_set_analog_real(int on){ on=on?1:0; if(on==ds_real)return; ds_real=on; ds_apply_unseen(); }
/* 0 = digital (controle comum), 1 = DualShock em modo digital, 2 = DualShock em modo analogico (o que o jogo esta vendo agora) */
int  sio_pad_mode(void){ return pad_type?(ds_analog?2:1):0; }
int  sio_pad_seen(void){ return pad_type&&ds_seen; }      /* o jogo ja falou com o DualShock (modo de configuracao) */
void sio_set_sticks(int lx,int ly,int rx,int ry){ ds_ax[0]=(uint8_t)lx; ds_ax[1]=(uint8_t)ly; ds_ax[2]=(uint8_t)rx; ds_ax[3]=(uint8_t)ry; }
/* analogico esquerdo -> cruz (para o jogo que ve um controle digital): zona morta radial com histerese (liga a 40%, desliga a 28% do curso) e 8 direcoes por setores:
   o eixo dominante sempre vale; o outro so entra quando passa de 50% do dominante (sai em 34%), assim um empurrao quase reto nao vira diagonal. */
static uint16_t ds_dpad_from_stick(void){
  int x=(int)ds_ax[0]-128, y=(int)ds_ax[1]-128, m2=x*x+y*y, th=ds_fb?36:51;
  if(m2<th*th){ ds_fb=0; return 0; }
  int ax=x<0?-x:x, ay=y<0?-y:y, r=0;
  int hx=(ds_fb&0xa0)!=0, hy=(ds_fb&0x50)!=0;                 /* direcoes que ja estavam ligadas */
  int xin=ax>=ay||ax*100>=ay*(hx?34:50), yin=ay>=ax||ay*100>=ax*(hy?34:50);
  if(xin)r|=x<0?0x80:0x20; if(yin)r|=y<0?0x10:0x40;
  ds_fb=r; return (uint16_t)r; }
static uint16_t ds_buttons(void){ uint16_t b=g_pad;
  if(!ds_analog){ b&=~ds_dpad_from_stick(); b|=0x0006; }   /* controle digital: stick esquerdo vira a cruz; L3/R3 so existem no modo analogico */
  else ds_fb=0;
  return b; }
static uint8_t device_byte(uint8_t tx,int*ack);
static uint8_t ds_byte(uint8_t tx,int*ack){
  int i=idx++;
  if(i==1){ ds_cmd=tx; ds_par=0; ds_tcfg=ds_cfg; ds_n=(ds_cfg||ds_analog)?6:2; return ds_cfg?0xF3:(ds_analog?0x73:0x41); }   /* o tamanho da resposta e fixado pelo ID enviado: mudar de modo no meio da transferencia (43h, 44h) nao pode alterar o comprimento */
  if(i==2)return 0x5a;
  int n=ds_n, j=i-3, r=0;
  if(j<0||j>=n){ *ack=0; dev=0; idx=0; return 0xff; }
  if(j==n-1){ *ack=0; dev=0; idx=0; }                                  /* ultimo byte: sem ACK */
  if(j==0)ds_par=tx;                                                    /* primeiro parametro (apos o byte 00 do comando) */
  if(!ds_tcfg){
    if(ds_cmd==0x43&&j==0){ if(tx==1){ ds_cfg=1; if(!ds_seen){ ds_seen=1; if(!ds_lock&&ds_req)ds_analog=1; } } }   /* 1a conversa com o DualShock: se o usuario ja tinha ligado o Analog, vale agora */         /* entrar no modo de configuracao */
    uint16_t b=ds_buttons();
    switch(j){ case 0:r=b&0xff; break; case 1:r=b>>8; break; case 2:r=ds_ax[2]; break; case 3:r=ds_ax[3]; break; case 4:r=ds_ax[0]; break; default:r=ds_ax[1]; }
    return (uint8_t)r; }
  switch(ds_cmd){
    case 0x42:{ uint16_t b=ds_buttons(); switch(j){ case 0:r=b&0xff; break; case 1:r=b>>8; break; case 2:r=ds_ax[2]; break; case 3:r=ds_ax[3]; break; case 4:r=ds_ax[0]; break; default:r=ds_ax[1]; } break; }
    case 0x43: if(j==0&&tx==0)ds_cfg=0; break;                          /* sair da configuracao (a resposta ja sai como F3 5A 00..) */
    case 0x44: if(j==0){ if(tx==0||tx==1)ds_analog=tx; } else if(j==1){ ds_lock=((tx&3)==3); } break;   /* modo (LED) e trava do botao Analog */
    case 0x45:{ static const uint8_t v[6]={0x01,0x02,0x00,0x02,0x01,0x00}; r=(j==2)?ds_analog:v[j]; break; }
    case 0x46:{ if(j>=2){ static const uint8_t a0[4]={0x01,0x02,0x00,0x0a}, a1[4]={0x01,0x01,0x01,0x14}; r=ds_par==0?a0[j-2]:ds_par==1?a1[j-2]:0; } break; }
    case 0x47: { static const uint8_t v[6]={0,0,2,0,1,0}; r=v[j]; break; }
    case 0x4c: if(j==3)r=ds_par==0?0x04:ds_par==1?0x07:0; break;
    case 0x4d: r=ds_rum[j]; ds_rum[j]=tx; break;
    default: break; }
  return (uint8_t)r; }
/* gancho de teste: executa uma transferencia completa de n bytes no dispositivo do controle e devolve as respostas */
int sio_selftest_xfer(const uint8_t*tx,int n,uint8_t*rx){ ctrl=0; idx=0; dev=0; int acks=0; for(int k=0;k<n;k++){ int a=0; rx[k]=device_byte(tx[k],&a); acks+=a; } idx=0; dev=0; return acks; }
/* retorna resposta; *ack = 1 se o dispositivo envia ACK */
static uint8_t device_byte(uint8_t tx,int*ack){
  *ack=1;
  if(idx==0){ if(tx==0x01&&!(ctrl&0x2000)){dev=1;idx=1;return 0xff;} if(tx==0x81&&!(ctrl&0x2000)&&card_init){dev=2;idx=1;return 0xff;} dev=0;*ack=0;return 0xff; }
  if(dev==1&&pad_type)return ds_byte(tx,ack);
  if(dev==1){ /* pad digital 0x41 */
    int i=idx++; if(i==1)return 0x41; if(i==2)return 0x5a; if(i==3)return g_pad&0xff; if(i==4){*ack=0;dev=0;idx=0;return g_pad>>8;} *ack=0;return 0xff; }
  if(dev==2){ int i=idx++;
    if(i==1){cmdc=tx; return card_flag;}
    if(cmdc=='R'){ if(i==2)return 0x5a; if(i==3)return 0x5d; if(i==4){cur_addr=(tx<<8);return 0;} if(i==5){cur_addr|=tx;cur_chk=(cur_addr>>8)^(cur_addr&0xff);return cur_addr>>8;}
      if(i==6)return 0x5c; if(i==7)return 0x5d; if(i==8)return cur_addr>>8; if(i==9)return cur_addr&0xff;
      if(i>=10&&i<138){ uint8_t b=cur_addr<0x400?card[cur_addr*128+(i-10)]:0; cur_chk^=b; return b; }
      if(i==138)return cur_chk; if(i==139){*ack=0;dev=0;idx=0; if(getenv("CARDTRACE")){static int rc=0; if(rc++<40)fprintf(stderr,"[CARD] R setor %u\n",cur_addr);} return cur_addr<0x400?0x47:0xff;} }
    else if(cmdc=='W'){ if(i==2)return 0x5a; if(i==3)return 0x5d; if(i==4){cur_addr=(tx<<8);return 0;} if(i==5){cur_addr|=tx;cur_chk=(cur_addr>>8)^(cur_addr&0xff);ok=cur_addr<0x400;return cur_addr>>8;}
      if(i>=6&&i<134){ sbuf[i-6]=tx; cur_chk^=tx; return i==6?(cur_addr&0xff):sbuf[i-7]; }
      if(i==134){ ok=ok&&(tx==cur_chk); return sbuf[127]; } if(i==135)return 0x5c; if(i==136)return 0x5d;
      if(i==137){ *ack=0;dev=0;idx=0; if(getenv("CARDTRACE"))fprintf(stderr,"[CARD] W setor %u ok=%d\n",cur_addr,ok); if(!ok)return cur_addr<0x400?0x4e:0xff; memcpy(card+cur_addr*128,sbuf,128); card_flag=0; card_save(); return 0x47; } }
    else if(cmdc=='S'){ static const uint8_t idr[]={0x5a,0x5d,0x5c,0x5d,0x04,0x00,0x00,0x80}; if(i-2<8){ if(i==9){*ack=0;dev=0;idx=0;} return idr[i-2]; } }
    *ack=0;dev=0;idx=0;return 0xff; }
  *ack=0;return 0xff; }
static uint32_t sio_reg_rd(uint32_t off){   /* leitura de 16 bits (STAT: 32) */
  switch(off){
   case 0x40:{ uint32_t r=rx_full?rx:0xff; rx_full=0; return r; }
   case 0x44:return 0x5|(rx_full?2:0)|(dsr?0x80:0)|(irqf?0x200:0);
   case 0x46:return 0;
   case 0x48:return mode_r&0xffff; case 0x4a:return ctrl&0xffff; case 0x4e:return baud&0xffff; }
  return 0; }
uint32_t sio_rd(CPU*c,uint32_t a,int sz){ (void)c; uint32_t off=a&0xff;
  if(sz==1)return sio_reg_rd(off&~1u)>>((off&1)*8)&0xff;
  if(sz==2)return sio_reg_rd(off)&0xffff;
  if(off==0x40){ uint32_t r=rx_full?rx:0xff; rx_full=0; return r; }       /* DATA (32 bits): ate 4 bytes, so 1 */
  if(off==0x44)return sio_reg_rd(0x44);
  return sio_reg_rd(off)|(sio_reg_rd(off+2)<<16); }
static void sio_reg_wr(CPU*c,uint32_t off,uint32_t v){
  switch(off){
   case 0x40:{ if(!(ctrl&1))return; pend_byte=v&0xff; pending=1; rx_at=c->cycles+1100; cpu_run_cap(rx_at); } break;
   case 0x48:mode_r=v&0xffff;break;
   case 0x4a:ctrl=v&0xffff;
     if(ctrl&0x40){ ctrl=0; rx_full=0; dsr=0; irqf=0; idx=0; dev=0; pending=0; ack_wait=0; break; }
     if(ctrl&0x10){ irqf=0; ctrl&=~0x10u; }
     if(!(ctrl&2)){ idx=0; dev=0; }
     break;
   case 0x4e:baud=v&0xffff;break; } }
void sio_wr(CPU*c,uint32_t a,uint32_t v,int sz){ uint32_t off=a&0xff;
  if(sz==4){ if(off==0x40){ sio_reg_wr(c,0x40,v); return; } sio_reg_wr(c,off,v&0xffff); sio_reg_wr(c,off+2,v>>16); return; }
  if(sz==2){ sio_reg_wr(c,off&~1u,v&0xffff); return; }
  if(off==0x40){ sio_reg_wr(c,0x40,v); return; }
  { uint32_t cur=sio_reg_rd(off&~1u); if(off==0x44)return; uint32_t nv=(off&1)?((cur&0xff)|((v&0xff)<<8)):((cur&0xff00)|(v&0xff)); sio_reg_wr(c,off&~1u,nv); } }
#define SIO_ACK_DELAY 340   /* ciclos entre o byte pronto (RX) e o ACK/IRQ7: no hardware o RX-ready vem ANTES do ACK */
void sio_tick(CPU*c){
  if(pending&&c->cycles>=rx_at){ pending=0; int ack=0; rx=device_byte(pend_byte,&ack); rx_full=1;
    if(ack){ ack_wait=1; ack_at=c->cycles+SIO_ACK_DELAY; cpu_run_cap(ack_at); } }
  if(ack_wait&&c->cycles>=ack_at){ ack_wait=0; dsr=1; dsr_off=c->cycles+300; cpu_run_cap(dsr_off); if(ctrl&0x1000){ irqf=1; irq_raise(c,7); } }
  if(dsr&&c->cycles>=dsr_off)dsr=0; }
void sio_reset(void){ ctrl=0;mode_r=0;baud=0;rx_full=0;dsr=0;irqf=0;pending=0;ack_wait=0;dev=0;idx=0; ds_reset_state(); }

/* save state: SIO0 + cartao de memoria + estado do DualShock que o JOGO enxerga. O tipo de controle e as preferencias do usuario (botao Analog, analogico real,
   posicao dos sticks) NAO sao restaurados. Se o tipo de controle do estado for diferente do atual, o estado do DualShock volta ao inicial. O cartao do estado
   substitui o atual (o jogo guardou na RAM o que viu nele); o cartao anterior fica em <cartao>.undo para o caso de o usuario carregar sem querer. */
void sio_ss(SS*s){ ss_tag(s,"SIO_");
  SSV(s,ctrl); SSV(s,mode_r); SSV(s,baud); SSV(s,rx); SSV(s,rx_full); SSV(s,dsr); SSV(s,irqf); SSV(s,rx_at); SSV(s,dsr_off); SSV(s,pending); SSV(s,pend_ack); SSV(s,ack_wait); SSV(s,ack_at); SSV(s,pend_byte);
  SSV(s,dev); SSV(s,idx); SSV(s,card_flag); SSV(s,cur_chk); SSV(s,cur_addr); SSV(s,cmdc); SSA(s,sbuf); SSV(s,ok);
  int pt=pad_type, a=ds_analog, lk=ds_lock, cf=ds_cfg, tc=ds_tcfg, sn=ds_seen, pr=ds_par, fb=ds_fb, nn=ds_n; uint8_t cm=ds_cmd, rm[6]; memcpy(rm,ds_rum,6);
  SSV(s,pt); SSV(s,a); SSV(s,lk); SSV(s,cf); SSV(s,tc); SSV(s,sn); SSV(s,pr); SSV(s,fb); SSV(s,nn); SSV(s,cm); SSA(s,rm);
  if(s->rd){ if(pt==pad_type){ ds_analog=a; ds_lock=lk; ds_cfg=cf; ds_tcfg=tc; ds_seen=sn; ds_par=pr; ds_fb=fb; ds_n=nn; ds_cmd=cm; memcpy(ds_rum,rm,6); } else { ds_reset_state(); idx=0; dev=0; }
    if(ds_n!=2&&ds_n!=6)ds_n=2; }
  if(!s->rd){ ss_raw(s,card,sizeof card); }
  else { static uint8_t nc[sizeof card]; ss_raw(s,nc,sizeof nc);
    if(!s->err){ if(memcmp(card,nc,sizeof card)){ if(card_path[0]){ char u[sizeof card_path+8]; snprintf(u,sizeof u,"%s.undo",card_path); FILE*f=fopen(u,"wb"); if(f){ fwrite(card,1,sizeof card,f); fclose(f); } }
        memcpy(card,nc,sizeof card); card_save(); } } } }
/* proximo instante em que sio_tick precisa rodar (para a CPU nao passar direto do byte/ACK) */
uint64_t sio_next_event(void){ uint64_t t=~0ull; if(pending)t=rx_at; if(ack_wait&&ack_at<t)t=ack_at; if(dsr&&dsr_off<t)t=dsr_off; return t; }
