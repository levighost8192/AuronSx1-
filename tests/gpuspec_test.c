/* v22: GPU contra a especificacao (psx-spx) com referencias independentes e simples:
   1) cobertura de triangulo (regra top-left) contra um teste ponto-a-ponto;  2) mistura semitransparente + modulacao de textura em 5 bits;
   3) polilinhas (flat/gouraud, terminador 5x5x);  4) bits de mascara na copia VRAM->VRAM;  5) area de desenho nunca "da a volta" na VRAM;
   6) limite 1023x511 de linhas/triangulos;  7) nativo x espelho em alta resolucao (escala 2x inteira) para retangulos semitransparentes/texturizados.
   uso: gpuspec_test   (linka so gpu.c) */
#include "emu.h"
#include <stdio.h>
#include <stdlib.h>
static uint64_t rs=88172645463325252ull; static uint32_t rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return (uint32_t)(rs>>11); }
static int ri(int a,int b){ return a+(int)(rnd()%(uint32_t)(b-a+1)); }
extern const uint16_t* gpu_vram_ptr(void);
static int fails=0;
#define CHECK(c,...) do{ if(!(c)){ if(fails<30){printf("FALHOU: " __VA_ARGS__); printf("\n");} fails++; } }while(0)
static uint16_t*V(void){ return (uint16_t*)gpu_vram_ptr(); }
static void xy(int x,int y){ gp0_write((uint32_t)(x&0x7ff)|((uint32_t)(y&0x7ff)<<16)); }
static void fill(uint16_t v){ for(int i=0;i<512*1024;i++)V()[i]=v; }
static void env(int tp,int mask){ gp0_write(0xe1000000|tp); gp0_write(0xe2000000); gp0_write(0xe3000000); gp0_write(0xe4000000|1023|(511<<10)); gp0_write(0xe5000000); gp0_write(0xe6000000|mask); }
static uint16_t c555(int r,int g,int b){ return (uint16_t)((r>>3)|((g>>3)<<5)|((b>>3)<<10)); }

/* ---- 1. cobertura ---- */
typedef struct{int x,y;}P;
static long cross(P p,P q,P r){ return (long)(q.x-p.x)*(r.y-p.y)-(long)(q.y-p.y)*(r.x-p.x); }
static int is_top_left(P p,P q,P r){   /* aresta p->q, terceiro vertice r (y para baixo): topo = horizontal com o interior abaixo; esquerda = interior a direita */
  if(p.y==q.y) return r.y>p.y;
  long lhs=(long)(r.x-p.x)*(q.y-p.y), rhs=(long)(q.x-p.x)*(r.y-p.y);
  return (q.y-p.y)>0? lhs>rhs : lhs<rhs; }
static int inside(P a,P b,P c,int px,int py){
  P p={px,py}; long e0=cross(b,c,p),e1=cross(c,a,p),e2=cross(a,b,p); long ar=cross(a,b,c); if(ar<0){ e0=-e0;e1=-e1;e2=-e2; }
  int tl0=is_top_left(b,c,a),tl1=is_top_left(c,a,b),tl2=is_top_left(a,b,c);
  return (e0>0||(e0==0&&tl0))&&(e1>0||(e1==0&&tl1))&&(e2>0||(e2==0&&tl2)); }
static void test_coverage(void){
  int bad=0,total=0;
  for(int n=0;n<3000;n++){
    P a={ri(10,120),ri(10,120)},b={ri(10,120),ri(10,120)},c={ri(10,120),ri(10,120)}; if(n%3==0){ b.y=a.y; } if(n%7==0){ c.x=a.x; }
    if(cross(a,b,c)==0)continue;
    fill(0); env(0,0); gp0_write(0x20ffffff); xy(a.x,a.y); xy(b.x,b.y); xy(c.x,c.y);
    for(int y=0;y<140;y++)for(int x=0;x<140;x++){ int want=inside(a,b,c,x,y), got=(V()[y*1024+x]&0x7fff)!=0; total++; if(want!=got){ bad++; if(bad<4)printf("  tri (%d,%d)(%d,%d)(%d,%d) pixel (%d,%d) esperado=%d obtido=%d\n",a.x,a.y,b.x,b.y,c.x,c.y,x,y,want,got); } } }
  CHECK(bad==0,"cobertura de triangulo: %d de %d pixels divergem da regra top-left",bad,total); }

/* ---- 2. mistura / modulacao ---- */
static uint16_t ref_blend(uint16_t bg,int r8,int g8,int b8,int mode,int semi){
  int f[3]={(r8>255?255:r8<0?0:r8)>>3,(g8>255?255:g8<0?0:g8)>>3,(b8>255?255:b8<0?0:b8)>>3}, B[3]={bg&31,(bg>>5)&31,(bg>>10)&31},o[3];
  for(int i=0;i<3;i++){ if(!semi){o[i]=f[i];continue;} switch(mode){ case 0:o[i]=(B[i]+f[i])/2;break; case 1:o[i]=B[i]+f[i];if(o[i]>31)o[i]=31;break; case 2:o[i]=B[i]-f[i];if(o[i]<0)o[i]=0;break; default:o[i]=B[i]+f[i]/4;if(o[i]>31)o[i]=31; } }
  return (uint16_t)(o[0]|(o[1]<<5)|(o[2]<<10)); }
static void rect_free(uint32_t cmd,int x,int y,int w,int h){ gp0_write(cmd); xy(x,y); gp0_write((uint32_t)w|((uint32_t)h<<16)); }
static void test_blend(void){
  int bad=0;
  for(int n=0;n<4000;n++){
    int mode=n&3, r=ri(0,255),g=ri(0,255),b=ri(0,255); uint16_t bg=(uint16_t)(rnd()&0x7fff);
    fill(bg); env(mode<<5,0); rect_free(0x62000000|r|(g<<8)|(b<<16),20,20,1,1);
    uint16_t got=V()[20*1024+20], want=ref_blend(bg,r,g,b,mode,1);
    if(got!=want){ bad++; if(bad<4)printf("  flat semi modo %d bg=%04x cor=(%d,%d,%d) esperado=%04x obtido=%04x\n",mode,bg,r,g,b,want,got); } }
  CHECK(bad==0,"mistura flat semitransparente: %d divergencias",bad);
  /* sprite 15 bpp modulado com cor brilhante (>80h): o produto satura em 255 ANTES da mistura */
  bad=0;
  for(int n=0;n<6000;n++){
    int mode=n&3, semi=(n>>2)&1, raw=(n>>3)&1; int tr=ri(0,31),tg=ri(0,31),tb=ri(0,31); uint16_t tex=(uint16_t)(tr|(tg<<5)|(tb<<10)|0x8000);
    int cr=ri(0x50,0xff),cg=ri(0x50,0xff),cb=ri(0x50,0xff); uint16_t bg=(uint16_t)(rnd()&0x7fff);
    fill(bg); V()[0]=tex;                                   /* texel (0,0) da pagina em (0,0) */
    env((mode<<5)|(2<<7),0);
    gp0_write(0x64000000|(semi?0x02000000:0)|(raw?1<<24:0)|cr|(cg<<8)|(cb<<16)); xy(40,40); gp0_write(0); gp0_write(1|(1<<16));   /* cmd, xy, u|v|clut, tamanho */
    uint16_t got=V()[40*1024+40];
    int tr8=tr<<3,tg8=tg<<3,tb8=tb<<3; int R=raw?tr8:(tr8*cr)>>7,G=raw?tg8:(tg8*cg)>>7,Bc=raw?tb8:(tb8*cb)>>7;
    uint16_t want=ref_blend(bg,R,G,Bc,mode,semi); /* texel com bit15=1: semitransparente quando o comando e semi */
    if(got!=want){ bad++; if(bad<4)printf("  sprite semi=%d raw=%d modo %d bg=%04x tex=%04x cor=(%d,%d,%d) esperado=%04x obtido=%04x\n",semi,raw,mode,bg,tex,cr,cg,cb,want,got); } }
  CHECK(bad==0,"sprite texturizado modulado/semitransparente: %d divergencias",bad); }
/* texturizado/gouraud em TRIANGULO: interior com texel constante e cor modulada */
static void test_tri_blend(void){
  int bad=0;
  for(int n=0;n<3000;n++){
    int mode=n&3, semi=(n>>2)&1, tex=(n>>3)&1; int cr=ri(0x50,0xff),cg=ri(0x50,0xff),cb=ri(0x50,0xff); uint16_t bg=(uint16_t)(rnd()&0x7fff);
    uint16_t t=(uint16_t)((rnd()&0x7fff)|0x8000); fill(bg); V()[0]=t; env((mode<<5)|(2<<7),0);
    if(tex){ gp0_write(0x24000000|(semi?0x02000000:0)|cr|(cg<<8)|(cb<<16)); xy(10,10); gp0_write(0); xy(90,10); gp0_write(0|((uint32_t)((2<<7)|(mode<<5))<<16)); xy(10,90); gp0_write(0); }
    else { gp0_write(0x20000000|(semi?0x02000000:0)|cr|(cg<<8)|(cb<<16)); xy(10,10); xy(90,10); xy(10,90); }
    uint16_t got=V()[20*1024+20]; int R,G,B2;
    if(tex){ int tr=(t&31)<<3,tg=((t>>5)&31)<<3,tb=((t>>10)&31)<<3; R=(tr*cr)>>7; G=(tg*cg)>>7; B2=(tb*cb)>>7; } else { R=cr;G=cg;B2=cb; }
    uint16_t want=ref_blend(bg,R,G,B2,mode,semi);
    if(got!=want){ bad++; if(bad<4)printf("  tri tex=%d semi=%d modo %d bg=%04x t=%04x esperado=%04x obtido=%04x\n",tex,semi,mode,bg,t,want,got); } }
  CHECK(bad==0,"triangulo texturizado/semitransparente: %d divergencias",bad); }

/* ---- 3. polilinhas ---- */
static int set_px(int x,int y){ return (V()[y*1024+x]&0x7fff)!=0; }
static void test_polyline(void){
  fill(0); env(0,0);
  gp0_write(0x48ffffff); xy(10,10); xy(50,10); xy(50,40); gp0_write(0x55555555);
  int ok=1; for(int x=10;x<=50;x++)ok&=set_px(x,10); for(int y=10;y<=40;y++)ok&=set_px(50,y);
  CHECK(ok,"polilinha flat nao desenhou os segmentos"); CHECK(!set_px(30,25)&&!set_px(10,40),"polilinha flat desenhou pixels fora dos segmentos");
  rect_free(0x60ffffff,100,100,4,4); CHECK(set_px(101,101),"o terminador da polilinha nao foi consumido: o comando seguinte foi perdido");
  /* gouraud: vermelho -> azul na horizontal; cores nas pontas e no meio */
  fill(0); env(0,0);
  gp0_write(0x580000f8); xy(20,100); gp0_write(0x00f80000); xy(100,100); gp0_write(0x0000f800); xy(100,140); gp0_write(0x50005000);
  uint16_t p0=V()[100*1024+20],pm=V()[100*1024+60],p1=V()[100*1024+100];
  CHECK((p0&31)>=29&&((p0>>10)&31)<2,"polilinha gouraud: inicio deveria ser vermelho (%04x)",p0);
  CHECK(((p1>>10)&31)>=29||(p1&31)>=29,"polilinha gouraud: fim da 1a aresta deveria ser azul/verde (%04x)",p1);
  CHECK(((pm&31)>8&&((pm>>10)&31)>8),"polilinha gouraud: meio deveria misturar as cores (%04x)",pm);
  /* semitransparente: polilinha 0x4A com 2 vertices */
  fill(0x4210); env(0,0); gp0_write(0x4affffff); xy(10,200); xy(60,200); gp0_write(0x55555555);
  CHECK(V()[200*1024+30]!=0x4210,"polilinha semitransparente nao desenhou"); }

/* ---- 4. mascara na copia VRAM->VRAM ---- */
static void test_mask_copy(void){
  int bad=0;
  for(int n=0;n<400;n++){
    int setm=rnd()&1, chk=rnd()&1; uint16_t src[16],dst[16]; fill(0);
    for(int i=0;i<16;i++){ src[i]=(uint16_t)(rnd()&0xffff); dst[i]=(uint16_t)(rnd()&0xffff); V()[10*1024+i]=src[i]; V()[50*1024+100+i]=dst[i]; }
    env(0,setm|(chk<<1)); gp0_write(0x80000000); xy(0,10); xy(100,50); gp0_write(16|(1<<16));
    for(int i=0;i<16;i++){ uint16_t want=(chk&&(dst[i]&0x8000))?dst[i]:(uint16_t)(src[i]|(setm?0x8000:0)); uint16_t got=V()[50*1024+100+i]; if(got!=want){ bad++; if(bad<4)printf("  copia mask set=%d chk=%d src=%04x dst=%04x esperado=%04x obtido=%04x\n",setm,chk,src[i],dst[i],want,got); } } }
  CHECK(bad==0,"copia VRAM->VRAM ignora os bits de mascara: %d divergencias",bad); }

/* ---- 5/6. area de desenho e limites ---- */
static void test_limits(void){
  fill(0x1234); gp0_write(0xe1000000); gp0_write(0xe2000000); gp0_write(0xe3000000); gp0_write(0xe4000000|1023|(1000<<10)); gp0_write(0xe5000000); gp0_write(0xe6000000);
  rect_free(0x60ffffff,100,520,10,10); gp0_write(0x20ffffff); xy(200,520); xy(240,520); xy(200,560);
  int leak=0; for(int y=0;y<48;y++)for(int x=0;x<1024;x++)if(V()[y*1024+x]!=0x1234)leak++;
  CHECK(leak==0,"area de desenho com Y2>511: %d pixels reapareceram no topo da VRAM",leak);
  fill(0); env(0,0); gp0_write(0x40ffffff); xy(-100,100); xy(1000,100); /* dx=1100 > 1023: nao desenha */
  int cnt=0; for(int x=0;x<1024;x++)cnt+=set_px(x,100); CHECK(cnt==0,"linha mais larga que 1023 foi desenhada (%d pixels)",cnt);
  gp0_write(0x40ffffff); xy(10,100); xy(1000,100); cnt=0; for(int x=0;x<1024;x++)cnt+=set_px(x,100); CHECK(cnt==991,"linha de 990 de largura: %d pixels (esperado 991)",cnt);
  fill(0); gp0_write(0x40ffffff); xy(100,0); xy(100,511); cnt=0; for(int y=0;y<512;y++)cnt+=set_px(100,y); CHECK(cnt==512,"linha de 511 de altura: %d pixels (esperado 512)",cnt);
  fill(0); gp0_write(0x40ffffff); xy(100,-5); xy(100,510); cnt=0; for(int y=0;y<512;y++)cnt+=set_px(100,y); CHECK(cnt==0,"linha com dy=515 (>511) foi desenhada (%d pixels)",cnt);
  fill(0); gp0_write(0x20ffffff); xy(-600,0); xy(500,0); xy(-600,50); cnt=0; for(int x=0;x<1024;x++)cnt+=set_px(x,5); CHECK(cnt==0,"triangulo com largura 1100 foi desenhado (%d pixels)",cnt);
  fill(0); gp0_write(0x20ffffff); xy(-500,0); xy(500,0); xy(-500,50); cnt=0; for(int x=0;x<1024;x++)cnt+=set_px(x,5); CHECK(cnt>=399,"triangulo com largura 1000 (permitido) nao foi desenhado (%d pixels)",cnt); }
/* offset de desenho + coordenada: soma truncada a 11 bits */
static void test_vertex_wrap(void){
  fill(0); gp0_write(0xe1000000); gp0_write(0xe3000000); gp0_write(0xe4000000|1023|(511<<10)); gp0_write(0xe5000000|(1000&0x7ff)|(((0)&0x7ff)<<11)); gp0_write(0xe6000000);
  rect_free(0x60ffffff,100,50,4,4);   /* 100+1000=1100 -> 11 bits com sinal = 1100-2048 = -948: fora da area, nada aparece */
  int cnt=0; for(int y=0;y<64;y++)for(int x=0;x<1024;x++)cnt+=set_px(x,y); CHECK(cnt==0,"vertice 1100 (apos offset) nao foi truncado a 11 bits (%d pixels)",cnt); }

/* regressao do Bugs Bunny: Lost in Time. O jogo desenha na metade direita da VRAM (area 512..1023 x 256..495) com offset (768,376): o vertice cru 257 vira 1025
   (um pouco alem da area). O offset NAO pode ser truncado a 11 bits de novo no poligono/linha (viraria -1023: triangulo esticado ou descartado). So a coordenada crua tem 11 bits. */
static void test_poly_offset_no_wrap(void){
  fill(0); gp0_write(0xe1000000); gp0_write(0xe3000000|(512)|(256<<10)); gp0_write(0xe4000000|1023|(495<<10)); gp0_write(0xe5000000|(768&0x7ff)|((376&0x7ff)<<11)); gp0_write(0xe6000000);
  gp0_write(0x20ffffff); xy(257,-76); xy(243,-18); xy(142,-75);   /* absolutos: (1025,300) (1011,358) (910,301) */
  int in=0,out=0; for(int y=256;y<=495;y++)for(int x=0;x<1024;x++){ if(set_px(x,y)){ if(x>=910&&x<=1023&&y>=300&&y<=358)in++; else out++; } }
  CHECK(set_px(985,325),"triangulo cujo vertice passa de 1023 apos o offset nao foi desenhado (parte visivel ausente)");
  CHECK(in>1500,"parte visivel do triangulo muito pequena (%d pixels)",in); CHECK(out==0,"pixels fora do triangulo/da area (%d): geometria esticada pelo truncamento do offset",out);
  fill(0); gp0_write(0x40ffffff); xy(257,-50); xy(142,-50);   /* linha de 1025 a 910 em y=326 */
  int cnt=0; for(int x=0;x<1024;x++)cnt+=set_px(x,326); CHECK(cnt>=110&&cnt<=115,"linha que passa de 1023 apos o offset: %d pixels (esperado 114: x 910..1023)",cnt);
  /* retangulo: a origem continua truncada em 11 bits (comportamento ja testado em test_vertex_wrap) */ }

/* ---- 7. nativo x espelho 2x (escala inteira) em retangulos ---- */
static uint32_t rgba(uint16_t p){ uint32_t r=p&31,g=(p>>5)&31,b=(p>>10)&31; r=(r<<3)|(r>>2); g=(g<<3)|(g>>2); b=(b<<3)|(b>>2); return 0xff000000u|(b<<16)|(g<<8)|r; }
static void test_mirror(void){
  if(gpu_set_scale(4)){ puts("(espelho indisponivel: teste 7 pulado)"); return; }
  int bad=0,tot=0; static uint32_t out[2*64*2*64];
  for(int n=0;n<300;n++){
    gp1_write(0); gp0_write(0xe1000000); gp0_write(0xe3000000); gp0_write(0xe4000000|1023|(511<<10)); gp0_write(0xe5000000); gp0_write(0xe6000000);
    gp0_write(0xa0000000); gp0_write(0); gp0_write((8<<16)|64); for(int i=0;i<64*8/2;i++){ gp0_write(rnd()|0x80008000u); }       /* textura 15 bpp com bit15 */
    gp0_write(0xa0000000); gp0_write(0|(100<<16)); gp0_write((64<<16)|64); for(int i=0;i<64*64/2;i++)gp0_write(rnd()&0x7fff7fff);  /* fundo */
    int mode=ri(0,3),semi=ri(0,1),raw=ri(0,1),tex=ri(0,1),chk=ri(0,1),setm=ri(0,1);
    gp0_write(0xe1000000|(mode<<5)|(2<<7)); gp0_write(0xe6000000|setm|(chk<<1));
    int cr=ri(0x40,0xff),cg=ri(0x40,0xff),cb=ri(0x40,0xff),w=ri(2,30),h=ri(2,30),x=ri(0,20),y=100+ri(0,20);
    if(tex){ gp0_write(0x64000000|(semi?0x02000000:0)|(raw?1<<24:0)|cr|(cg<<8)|(cb<<16)); xy(x,y); gp0_write(ri(0,20)|(ri(0,4)<<8)); gp0_write(w|(h<<16)); }
    else { gp0_write(0x60000000|(semi?0x02000000:0)|cr|(cg<<8)|(cb<<16)); xy(x,y); gp0_write(w|(h<<16)); }
    int Ow=64*2,Oh=64*2; if(gpu_hr_convert(0,100,64,64,out,Ow,Oh,1,0,200))continue;
    for(int j=0;j<64;j++)for(int i=0;i<64;i++){ uint32_t want=rgba(V()[(100+j)*1024+i]); for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++){ tot++; if(out[(2*j+dy)*Ow+2*i+dx]!=want){ bad++; if(bad<4)printf("  espelho x nativo (%d,%d) tex=%d semi=%d modo=%d raw=%d chk=%d set=%d: nativo=%08x espelho=%08x\n",i,j,tex,semi,mode,raw,chk,setm,want,out[(2*j+dy)*Ow+2*i+dx]); } } } }
  CHECK(bad==0,"espelho 2x diverge do nativo em retangulos: %d de %d pixels",bad,tot); gpu_set_scale(2); }
int main(void){
  gp1_write(0);
  test_coverage();
  test_blend();
  test_tri_blend();
  test_polyline();
  test_mask_copy();
  test_limits();
  test_vertex_wrap(); test_poly_offset_no_wrap();
  test_mirror();
  printf(fails?"gpuspec: %d falha(s)\n":"gpuspec: tudo OK\n",fails); return fails?1:0; }
