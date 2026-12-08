/* GTE (Geometry Transformation Engine) do PS1 */
#include "emu.h"
#include <stdlib.h>
#define D(n) c->gted[n]
#define C(n) c->gtec[(n)-32]
#define FLAG C(63)
static uint8_t unr[0x101]; static int unr_init=0;
/* ---- Widescreen Rendering ----
   O X projetado (OFX + IR1*H/SZ) e multiplicado por g_ws (16.16, 65536 = desligado) em torno do centro de projecao (OFX): um campo de visao mais largo cabe no quadro
   4:3 do jogo, que depois e mostrado esticado na proporcao escolhida. So as projecoes do GTE (3D) sao corrigidas; HUD/menus 2D nao. As FLAGS do GTE continuam
   as da posicao original (a logica do jogo nao muda); so o X de saida usa a posicao escalada (e saturada em -0x400..0x3ff). */
static volatile int32_t g_ws=65536;
static uint32_t g_proj_n=0, g_ws_last=0; static int g_ws_hold=0;
#define WS_MIN_PROJ 6     /* projecoes RTPS num quadro para contar como "3D" */
#define WS_HOLD     30    /* quadros que continuam "3D" depois da ultima projecao (jogos que atualizam o 3D a 30 fps, pausas curtas) */
void gte_set_widescreen(int s16){ if(s16<32768)s16=32768; if(s16>65536)s16=65536; g_ws=s16; }
int  gte_get_widescreen(void){ return g_ws; }
void gte_ws_vblank(void){ uint32_t n=g_proj_n-g_ws_last; g_ws_last=g_proj_n; if(n>=WS_MIN_PROJ)g_ws_hold=WS_HOLD; else if(g_ws_hold>0)g_ws_hold--; }
int  gte_ws_3d(void){ return g_ws_hold>0; }
void gte_ws_reset(void){ g_proj_n=g_ws_last=0; g_ws_hold=0; }
static inline int16_t lo16(int32_t v){return (int16_t)(v&0xffff);}
static inline int16_t hi16(int32_t v){return (int16_t)((uint32_t)v>>16);}
static int64_t chkA(CPU*c,int i,int64_t v){
  if(v>0x7ffffffffffLL) FLAG|=1u<<(31-i); else if(v<-0x80000000000LL) FLAG|=1u<<(28-i);
  return (v<<20)>>20; }
static int32_t chkA0(CPU*c,int64_t v){ if(v>0x7fffffffLL)FLAG|=1u<<16; else if(v<-0x80000000LL)FLAG|=1u<<15; return (int32_t)v; }
static int32_t lmB(CPU*c,int i,int32_t v,int lm){ int mn=lm?0:-0x8000; if(v>0x7fff){FLAG|=1u<<(25-i);return 0x7fff;} if(v<mn){FLAG|=1u<<(25-i);return mn;} return v; }
static int32_t lmC(CPU*c,int i,int32_t v){ if(v>255){FLAG|=1u<<(22-i);return 255;} if(v<0){FLAG|=1u<<(22-i);return 0;} return v; }
static int32_t lmD(CPU*c,int64_t v){ if(v>0xffff){FLAG|=1u<<18;return 0xffff;} if(v<0){FLAG|=1u<<18;return 0;} return (int32_t)v; }
static int32_t lmE(CPU*c,int64_t v){ if(v>0x1000){FLAG|=1u<<12;return 0x1000;} if(v<0){FLAG|=1u<<12;return 0;} return (int32_t)v; }
#define MACn(i) D(24+(i))
#define IRn(i)  D(8+(i))     /* IR1..3 = D9..D11 ; IR0 = D8 */
static void load_mat(CPU*c,int base,int16_t m[3][3]){
  m[0][0]=lo16(C(base));m[0][1]=hi16(C(base));m[0][2]=lo16(C(base+1));
  m[1][0]=hi16(C(base+1));m[1][1]=lo16(C(base+2));m[1][2]=hi16(C(base+2));
  m[2][0]=lo16(C(base+3));m[2][1]=hi16(C(base+3));m[2][2]=lo16(C(base+4)); }
static void get_vec(CPU*c,int v,int32_t o[3]){
  if(v==3){o[0]=lo16(D(9));o[1]=lo16(D(10));o[2]=lo16(D(11));return;}
  o[0]=lo16(D(v*2));o[1]=hi16(D(v*2));o[2]=lo16(D(v*2+1)); }
static void mat_vec(CPU*c,const int16_t m[3][3],const int32_t v[3],const int32_t t[3],int sf,int lm,int fcbug){
  int sh=sf*12;
  for(int i=0;i<3;i++){
    int64_t x;
    if(fcbug){
      x=chkA(c,i+1,((int64_t)t[i]<<12)+(int64_t)m[i][0]*v[0]);
      lmB(c,i+1,(int32_t)(x>>sh),0);               /* so flags */
      x=chkA(c,i+1,(int64_t)m[i][1]*v[1]);
      x=chkA(c,i+1,x+(int64_t)m[i][2]*v[2]);
    } else {
      x=chkA(c,i+1,((int64_t)t[i]<<12)+(int64_t)m[i][0]*v[0]);
      x=chkA(c,i+1,x+(int64_t)m[i][1]*v[1]);
      x=chkA(c,i+1,x+(int64_t)m[i][2]*v[2]);
    }
    MACn(i+1)=(int32_t)(x>>sh); IRn(i+1)=lmB(c,i+1,MACn(i+1),lm);
  }}
static uint32_t udiv(CPU*c,uint32_t lhs,uint32_t rhs){
  if(!unr_init){unr_init=1;for(int i=0;i<=0x100;i++){int v=((0x40000/(i+0x100))+1)/2-0x101;unr[i]=v<0?0:v;}}
  if(rhs*2<=lhs){FLAG|=1u<<17;return 0x1ffff;}
  uint32_t t=rhs&0xffff; int z=t?__builtin_clz(t)-16:16;   /* zeros a esquerda em 16 bits (antes: laco) */
  uint64_t n=(uint64_t)lhs<<z; uint32_t d=rhs<<z;
  uint32_t u=unr[(d-0x7fc0)>>7]+0x101;
  d=(uint32_t)((0x2000080-(int64_t)d*u)>>8);
  d=(uint32_t)((0x0000080+(int64_t)d*u)>>8);
  uint64_t r=((n*d)+0x8000)>>16; return r>0x1ffff?0x1ffff:(uint32_t)r; }
static void push_sxy(CPU*c,int32_t x,int32_t y){ D(12)=D(13);D(13)=D(14);D(14)=((uint32_t)(y&0xffff)<<16)|(x&0xffff); }
static void rtps(CPU*c,int vi,int sf,int lm){
  int16_t rt[3][3]; load_mat(c,32,rt); int32_t v[3]; get_vec(c,vi,v); int sh=sf*12; int64_t a[3];
  int32_t tr[3]={C(37),C(38),C(39)};
  for(int i=0;i<3;i++){ a[i]=chkA(c,i+1,((int64_t)tr[i]<<12)+(int64_t)rt[i][0]*v[0]);
    a[i]=chkA(c,i+1,a[i]+(int64_t)rt[i][1]*v[1]); a[i]=chkA(c,i+1,a[i]+(int64_t)rt[i][2]*v[2]); MACn(i+1)=(int32_t)(a[i]>>sh); }
  IRn(1)=lmB(c,1,MACn(1),lm); IRn(2)=lmB(c,2,MACn(2),lm);
  { int64_t z=a[2]>>12; if(z>0x7fff||z<-0x8000)FLAG|=1u<<22; int mn=lm?0:-0x8000; int32_t m3=MACn(3); IRn(3)=m3>0x7fff?0x7fff:(m3<mn?mn:m3); }
  D(16)=D(17);D(17)=D(18);D(18)=D(19); D(19)=lmD(c,a[2]>>12);
  uint32_t sz3=(uint32_t)D(19)&0xffff; uint32_t div=udiv(c,(uint32_t)C(58)&0xffff,sz3);
  g_proj_n++;
  int64_t mx=(int64_t)C(56)+(int64_t)IRn(1)*div; chkA0(c,mx); int32_t sx=(int32_t)(mx>>16);
  int64_t my=(int64_t)C(57)+(int64_t)IRn(2)*div; chkA0(c,my); int32_t sy=(int32_t)(my>>16);
  if(sx>0x3ff||sx<-0x400)FLAG|=1u<<14;                       /* flag da posicao original */
  if(g_ws!=65536){ int64_t mw=(int64_t)C(56)+(((int64_t)IRn(1)*div*g_ws)>>16); sx=(int32_t)(mw>>16); }   /* Widescreen: escala o X em torno de OFX */
  if(sx>0x3ff)sx=0x3ff; else if(sx<-0x400)sx=-0x400;
  if(sy>0x3ff){FLAG|=1u<<13;sy=0x3ff;} else if(sy<-0x400){FLAG|=1u<<13;sy=-0x400;}
  push_sxy(c,sx,sy);
  int64_t m0=(int64_t)C(60)+(int64_t)(int16_t)C(59)*div; D(24)=chkA0(c,m0); D(8)=lmE(c,m0>>12); }
static void push_color(CPU*c){
  int32_t r=lmC(c,1,MACn(1)>>4),g=lmC(c,2,MACn(2)>>4),b=lmC(c,3,MACn(3)>>4);
  D(20)=D(21);D(21)=D(22);D(22)=(r)|(g<<8)|(b<<16)|((D(6)>>24)<<24); }
static void light(CPU*c,int vi,int sf,int lm,int step1){
  int16_t llm[3][3],lcm[3][3]; load_mat(c,40,llm); load_mat(c,48,lcm); int32_t v[3],z[3]={0,0,0},bk[3]={C(45),C(46),C(47)};
  if(step1){ get_vec(c,vi,v); mat_vec(c,llm,v,z,sf,lm,0); }
  int32_t ir[3]={IRn(1),IRn(2),IRn(3)}; mat_vec(c,lcm,ir,bk,sf,lm,0); }
static void color_mul(CPU*c,int sf,int lm){
  int sh=sf*12; int32_t rgb[3]={D(6)&0xff,(D(6)>>8)&0xff,(D(6)>>16)&0xff};
  for(int i=0;i<3;i++){ int64_t x=chkA(c,i+1,(int64_t)(rgb[i]<<4)*IRn(i+1)); MACn(i+1)=(int32_t)(x>>sh); IRn(i+1)=lmB(c,i+1,MACn(i+1),lm);} }
static void color_dc(CPU*c,int sf,int lm){
  int sh=sf*12; int32_t rgb[3]={D(6)&0xff,(D(6)>>8)&0xff,(D(6)>>16)&0xff}; int32_t fc[3]={C(53),C(54),C(55)};
  for(int i=0;i<3;i++){ int64_t tmp=(int64_t)(rgb[i]<<4)*IRn(i+1);
    int64_t x=chkA(c,i+1,((int64_t)fc[i]<<12)-tmp); int32_t t=lmB(c,i+1,(int32_t)(x>>sh),0);
    x=chkA(c,i+1,tmp+(int64_t)D(8)*t); MACn(i+1)=(int32_t)(x>>sh); IRn(i+1)=lmB(c,i+1,MACn(i+1),lm);} }
static void interp(CPU*c,const int64_t in[3],int sf,int lm){
  int sh=sf*12; int32_t fc[3]={C(53),C(54),C(55)};
  for(int i=0;i<3;i++){ int64_t x=chkA(c,i+1,((int64_t)fc[i]<<12)-in[i]); int32_t t=lmB(c,i+1,(int32_t)(x>>sh),0);
    x=chkA(c,i+1,in[i]+(int64_t)D(8)*t); MACn(i+1)=(int32_t)(x>>sh); IRn(i+1)=lmB(c,i+1,MACn(i+1),lm);} }
void gte_report(void){}
void gte_cmd(CPU*c,uint32_t cmd){
  FLAG=0;
  int op=cmd&0x3f,sf=(cmd>>19)&1,mx=(cmd>>17)&3,vv=(cmd>>15)&3,cv=(cmd>>13)&3,lm=(cmd>>10)&1,sh=sf*12;
  switch(op){
   case 0x01: rtps(c,0,sf,lm); break;
   case 0x30: rtps(c,0,sf,lm);rtps(c,1,sf,lm);rtps(c,2,sf,lm); break;
   case 0x06:{ int32_t x0=lo16(D(12)),y0=hi16(D(12)),x1=lo16(D(13)),y1=hi16(D(13)),x2=lo16(D(14)),y2=hi16(D(14));
      int64_t m=(int64_t)x0*y1+(int64_t)x1*y2+(int64_t)x2*y0-(int64_t)x0*y2-(int64_t)x1*y0-(int64_t)x2*y1; D(24)=chkA0(c,m);} break;
   case 0x0c:{ int16_t rt[3][3];load_mat(c,32,rt); int32_t d1=rt[0][0],d2=rt[1][1],d3=rt[2][2],i1=IRn(1),i2=IRn(2),i3=IRn(3);
      int64_t a1=chkA(c,1,(int64_t)d2*i3-(int64_t)d3*i2),a2=chkA(c,2,(int64_t)d3*i1-(int64_t)d1*i3),a3=chkA(c,3,(int64_t)d1*i2-(int64_t)d2*i1);
      MACn(1)=(int32_t)(a1>>sh);MACn(2)=(int32_t)(a2>>sh);MACn(3)=(int32_t)(a3>>sh);
      for(int i=1;i<=3;i++)IRn(i)=lmB(c,i,MACn(i),lm);} break;
   case 0x10:{ int64_t in[3]={(int64_t)(D(6)&0xff)<<16,(int64_t)((D(6)>>8)&0xff)<<16,(int64_t)((D(6)>>16)&0xff)<<16}; interp(c,in,sf,lm); push_color(c);} break;
   case 0x2a:{ for(int k=0;k<3;k++){ int64_t in[3]={(int64_t)(D(20)&0xff)<<16,(int64_t)((D(20)>>8)&0xff)<<16,(int64_t)((D(20)>>16)&0xff)<<16}; interp(c,in,sf,lm); push_color(c);} } break;
   case 0x11:{ int64_t in[3]={(int64_t)IRn(1)<<12,(int64_t)IRn(2)<<12,(int64_t)IRn(3)<<12}; interp(c,in,sf,lm); push_color(c);} break;
   case 0x12:{ int16_t m[3][3]; if(mx==0)load_mat(c,32,m); else if(mx==1)load_mat(c,40,m); else if(mx==2)load_mat(c,48,m);
      else{int16_t r=(D(6)&0xff)<<4; int16_t rt[3][3];load_mat(c,32,rt); int16_t g[3][3]={{-r,r,(int16_t)D(8)},{rt[0][2],rt[0][2],rt[0][2]},{rt[1][1],rt[1][1],rt[1][1]}}; memcpy(m,g,sizeof m);}
      int32_t v[3];get_vec(c,vv,v); int32_t t[3]={0,0,0}; if(cv==0){t[0]=C(37);t[1]=C(38);t[2]=C(39);} else if(cv==1){t[0]=C(45);t[1]=C(46);t[2]=C(47);} else if(cv==2){t[0]=C(53);t[1]=C(54);t[2]=C(55);}
      mat_vec(c,m,v,t,sf,lm,cv==2);} break;
   case 0x13: light(c,0,sf,lm,1); color_dc(c,sf,lm); push_color(c); break;               /* NCDS */
   case 0x16: for(int k=0;k<3;k++){light(c,k,sf,lm,1);color_dc(c,sf,lm);push_color(c);} break; /* NCDT */
   case 0x14: light(c,0,sf,lm,0); color_dc(c,sf,lm); push_color(c); break;               /* CDP */
   case 0x1b: light(c,0,sf,lm,1); color_mul(c,sf,lm); push_color(c); break;              /* NCCS */
   case 0x3f: for(int k=0;k<3;k++){light(c,k,sf,lm,1);color_mul(c,sf,lm);push_color(c);} break; /* NCCT */
   case 0x1c: light(c,0,sf,lm,0); color_mul(c,sf,lm); push_color(c); break;              /* CC */
   case 0x1e: light(c,0,sf,lm,1); push_color(c); break;                                   /* NCS */
   case 0x20: for(int k=0;k<3;k++){light(c,k,sf,lm,1);push_color(c);} break;              /* NCT */
   case 0x28: for(int i=1;i<=3;i++){int64_t x=chkA(c,i,(int64_t)IRn(i)*IRn(i));MACn(i)=(int32_t)(x>>sh);IRn(i)=lmB(c,i,MACn(i),lm);} break; /* SQR */
   case 0x29: color_dc(c,sf,lm); push_color(c); break;                                    /* DCPL */
   case 0x2d:{ int64_t m=(int64_t)(int16_t)C(61)*((D(17)&0xffff)+(D(18)&0xffff)+(D(19)&0xffff)); D(24)=chkA0(c,m); D(7)=lmD(c,m>>12);} break;
   case 0x2e:{ int64_t m=(int64_t)(int16_t)C(62)*((D(16)&0xffff)+(D(17)&0xffff)+(D(18)&0xffff)+(D(19)&0xffff)); D(24)=chkA0(c,m); D(7)=lmD(c,m>>12);} break;
   case 0x3d: for(int i=1;i<=3;i++){int64_t x=chkA(c,i,(int64_t)IRn(i)*D(8));MACn(i)=(int32_t)(x>>sh);IRn(i)=lmB(c,i,MACn(i),lm);} push_color(c); break; /* GPF */
   case 0x3e: for(int i=1;i<=3;i++){int64_t x=chkA(c,i,((int64_t)MACn(i)<<sh)+(int64_t)IRn(i)*D(8));MACn(i)=(int32_t)(x>>sh);IRn(i)=lmB(c,i,MACn(i),lm);} push_color(c); break; /* GPL */
   default: break; }
  if(FLAG&0x7f87e000u)FLAG|=0x80000000u;
  }
/* ---- acesso a registradores ---- */
uint32_t gte_rd_data(CPU*c,int n){
  switch(n){
   case 1: case 3: case 5: case 8: case 9: case 10: case 11: return (uint32_t)(int32_t)(int16_t)D(n);
   case 7: case 16: case 17: case 18: case 19: return (uint32_t)D(n)&0xffff;
   case 15: return (uint32_t)D(14);
   case 29:{ int r=D(9)>>7,g=D(10)>>7,b=D(11)>>7; r=r<0?0:r>31?31:r;g=g<0?0:g>31?31:g;b=b<0?0:b>31?31:b; return r|(g<<5)|(b<<10);}
   default: return (uint32_t)D(n);} }
void gte_wr_data(CPU*c,int n,uint32_t v){
  switch(n){
   case 15: D(12)=D(13);D(13)=D(14);D(14)=v;D(15)=v; break;
   /* VZ0-2, IR0-IR3: 16 bits COM SINAL (o hardware trunca); SZ/OTZ: 16 bits SEM sinal */
   case 1: case 3: case 5: case 8: case 9: case 10: case 11: D(n)=(int32_t)(int16_t)v; break;
   case 7: case 16: case 17: case 18: case 19: D(n)=v&0xffff; break;
   case 28:{ D(28)=v; D(9)=(v&0x1f)*0x80;D(10)=((v>>5)&0x1f)*0x80;D(11)=((v>>10)&0x1f)*0x80;} break;
   case 29: break;
   case 30:{ D(30)=v; int32_t s=(int32_t)v; uint32_t t=s<0?~v:v; int n2=0; if(t==0)n2=32; else while(!(t&0x80000000u)){t<<=1;n2++;} D(31)=n2;} break;
   case 31: break;
   default: D(n)=v; } }
uint32_t gte_rd_ctl(CPU*c,int n){
  switch(n){ case 4: case 12: case 20: case 26: case 27: case 29: case 30: return (uint32_t)(int32_t)(int16_t)C(32+n);
   default: return (uint32_t)C(32+n);} }
void gte_wr_ctl(CPU*c,int n,uint32_t v){
  if(n==31){ C(63)=v&0x7ffff000u; if(C(63)&0x7f87e000u)C(63)|=0x80000000u; return; }
  C(32+n)=v; }
