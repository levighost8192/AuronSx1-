/* Decodificador de audio CD-XA ADPCM (vozes/musica de jogos em Mode 2 Form 2) + matriz de volume do CD.
   O audio decodificado e reamostrado para 44,1 kHz estereo e guardado num buffer circular;
   o SPU consome 1 amostra por amostra de saida e mistura (ver spu.c). Tudo roda na thread de emulacao. */
#include "emu.h"
#define XA_RING 16384u            /* quadros estereo (potencia de 2): ~370 ms */
#define XA_PRIME 1200u            /* so comeca a tocar depois de acumular isso (evita estalos por jitter) */
static int16_t ring[XA_RING*2];
static uint32_t rw=0,rr=0; static int started=0;
static int old_[2],older_[2];
static uint32_t phase=0; static int cur[2],prev[2];
static uint8_t vol[4]={0x80,0x00,0x80,0x00};       /* aplicado: LL, LR, RR, RL (CD esquerdo->SPU esquerdo, etc.) */
static uint8_t pend[4]={0x80,0x00,0x80,0x00};      /* escrito pelo jogo; vale apos "apply" (bit 5 do reg 0x1f801803.3) */
static int mute=0, cd_mute=0;
static const int f0[4]={0,60,115,98}, f1[4]={0,0,-52,-55};

void xa_reset(void){ rw=rr=0; started=0; old_[0]=old_[1]=older_[0]=older_[1]=0; phase=0; cur[0]=cur[1]=prev[0]=prev[1]=0;
  vol[0]=pend[0]=0x80; vol[1]=pend[1]=0; vol[2]=pend[2]=0x80; vol[3]=pend[3]=0; mute=cd_mute=0; }
/* save state: fluxo de audio XA/CD-DA ja decodificado (a thread de emulacao e a unica que mexe nele) + volumes */
void xa_ss(SS*s){ ss_tag(s,"XA__");
  SSA(s,ring); SSV(s,rw); SSV(s,rr); SSV(s,started); SSA(s,old_); SSA(s,older_); SSV(s,phase); SSA(s,cur); SSA(s,prev); SSA(s,vol); SSA(s,pend); SSV(s,mute); SSV(s,cd_mute); }
void xa_set_mute(int m){ cd_mute=m; }                        /* comandos Mute (0x0b) / Demute (0x0c) */
void xa_vol_write(int which,uint8_t v){ pend[which&3]=v; }   /* 0=LL 1=LR 2=RR 3=RL */
void xa_set_adpcm_mute(int m){ mute=m; }
void xa_vol_apply(void){ memcpy(vol,pend,4); }
uint32_t xa_available(void){ return rw-rr; }
void xa_clear_stream(void){ rw=rr=0; started=0; }            /* usado quando a leitura recomeca */

static inline void emit_pair(int l,int r,uint32_t inc){
  prev[0]=cur[0]; prev[1]=cur[1]; cur[0]=l; cur[1]=r;
  while(phase<65536u){
    int ol=prev[0]+(int)(((int64_t)(cur[0]-prev[0])*(int)phase)>>16), orr=prev[1]+(int)(((int64_t)(cur[1]-prev[1])*(int)phase)>>16);
    if(((rw+1)&(XA_RING-1))==(rr&(XA_RING-1)))rr++;          /* cheio: descarta o mais antigo */
    ring[(rw&(XA_RING-1))*2]=(int16_t)ol; ring[(rw&(XA_RING-1))*2+1]=(int16_t)orr; rw++;
    phase+=inc; }
  phase-=65536u; }
static inline int dec_one(int ch,int s,int ft){
  int v=s+((old_[ch]*f0[ft]+older_[ch]*f1[ft]+32)>>6); if(v>32767)v=32767; if(v<-32768)v=-32768;
  older_[ch]=old_[ch]; old_[ch]=v; return v; }
/* setor bruto de 2352 bytes (Mode 2 Form 2 de audio): 18 grupos de 128 bytes a partir do byte 24 */
void xa_decode_sector(const uint8_t*sec){
  uint8_t ci=sec[19]; int stereo=ci&1, b8=(ci>>4)&1; uint32_t inc=(((ci>>2)&1?18900u:37800u)<<16)/44100u;
  int nb=b8?4:8;
  for(int g=0;g<18;g++){
    const uint8_t*grp=sec+24+g*128,*hdr=grp+4,*wd=grp+16; int16_t blk[8][28];
    for(int b=0;b<nb;b++){
      int ch=stereo?(b&1):0, sh=hdr[b]&15, ft=(hdr[b]>>4)&3;
      if(b8){ if(sh>8)sh=8; for(int i=0;i<28;i++){ int s=(int16_t)((uint16_t)wd[i*4+b]<<8)>>sh; blk[b][i]=(int16_t)dec_one(ch,s,ft); } }
      else { if(sh>12)sh=9; for(int i=0;i<28;i++){ uint32_t word=wd[i*4]|(wd[i*4+1]<<8)|(wd[i*4+2]<<16)|((uint32_t)wd[i*4+3]<<24);
          int s=(int16_t)(((word>>(b*4))&15)<<12)>>sh; blk[b][i]=(int16_t)dec_one(ch,s,ft); } }
    }
    if(stereo){ for(int p=0;p<nb/2;p++)for(int i=0;i<28;i++)emit_pair(blk[p*2][i],blk[p*2+1][i],inc); }
    else { for(int b=0;b<nb;b++)for(int i=0;i<28;i++)emit_pair(blk[b][i],blk[b][i],inc); }
  } }
/* consome 1 amostra (estereo) ja com a matriz de volume do CD; devolve 0 e silencio se nao ha dados */
int xa_pop(int16_t*ol,int16_t*orr){
  uint32_t avail=rw-rr;
  if(!started){ if(avail<XA_PRIME){*ol=*orr=0;return 0;} started=1; }
  if(!avail){ started=0; *ol=*orr=0; return 0; }
  int xl=ring[(rr&(XA_RING-1))*2], xr=ring[(rr&(XA_RING-1))*2+1]; rr++;
  if(mute||cd_mute){*ol=*orr=0;return 1;}
  int l=(xl*vol[0]+xr*vol[3])>>7, r=(xl*vol[1]+xr*vol[2])>>7;
  if(l>32767)l=32767; if(l<-32768)l=-32768; if(r>32767)r=32767; if(r<-32768)r=-32768;
  *ol=(int16_t)l; *orr=(int16_t)r; return 1; }

/* CD-DA: setor bruto de 2352 bytes = 588 amostras estereo de 16 bits (little endian) a 44,1 kHz; vai direto ao mesmo buffer do XA
   (sem reamostrar), entao a matriz de volume do CD, Mute/Demute e o bit 0 do controle do SPU valem igual. Devolve o pico absoluto (para o Report). */
int xa_push_cdda(const uint8_t*raw){ int peak=0;
  for(int i=0;i<588;i++){ int l=(int16_t)(raw[i*4]|(raw[i*4+1]<<8)), r=(int16_t)(raw[i*4+2]|(raw[i*4+3]<<8));
    int al=l<0?-l:l, ar=r<0?-r:r; if(al>peak)peak=al; if(ar>peak)peak=ar;
    if(((rw+1)&(XA_RING-1))==(rr&(XA_RING-1)))rr++;
    ring[(rw&(XA_RING-1))*2]=(int16_t)l; ring[(rw&(XA_RING-1))*2+1]=(int16_t)r; rw++; }
  return peak; }
