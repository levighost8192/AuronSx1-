/* GPU do PS1: parser GP0/GP1 + rasterizador de software (VRAM 1024x512 RGB555) */
#include "emu.h"
#include <stdlib.h>
#include <time.h>
uint64_t gpu_cmds=0, gpu_prims=0;
static uint16_t vram[512*1024];
static uint32_t gstat_extra=0, gpuread=0;
static int disp_en=0, dma_dir=0, hres=0, vres=0, vmode=0, depth24=0, interlace=0, field=0;
static int disp_x=0, disp_y=0;
static int dr_y1=0x10, dr_y2=0x100;               /* GP1(07h): faixa vertical do display (linhas de TV) */
static uint32_t texpage=0;           /* E1 */
static int tw_mask_x,tw_mask_y,tw_off_x,tw_off_y; /* E2 */
static int da_x1,da_y1,da_x2=1023,da_y2=511;      /* E3/E4 */
static int off_x=0,off_y=0;                       /* E5 */
static int set_mask=0,check_mask=0;               /* E6 */
static uint32_t ring[32];static int rpos=0;static int ringdump=0;
static uint32_t fifo[16]; static int fn=0, fneed=0, polyline=0;
static int xfer_w,xfer_h,xfer_x,xfer_y,xfer_cx,xfer_cy,xfer_mode=0;
void gpu_field_toggle(void){field^=1;}
/* ---- quadro exibido mudou? ----
   Cada comando que escreve na VRAM marca (dmg) o retangulo atingido; se ele cruza a area exibida, dmg_hit=1. Assim o app pula a conversao
   RGB555->RGBA e o envio da textura quando o jogo nao redesenhou a imagem na tela (jogos a 30/20 fps, menus parados). Tudo que nao se sabe
   delimitar (wrap da VRAM, escala/reset) marca como "mudou". A comparacao dos parametros de exibicao (posicao, tamanho, 24 bpp, ligado) e feita em gpu_frame_changed. */
void gpu_get_display(int*x,int*y,int*w,int*h,int*bpp24,int*enabled);
static int dmg_hit=1, ds_ok=0, ds_x,ds_y,ds_wx,ds_hy; static int snap[6]={-1,-1,-1,-1,-1,-1};
static void ds_update(void){ int x,y,w,h,b,e; gpu_get_display(&x,&y,&w,&h,&b,&e); ds_x=x; ds_y=y; ds_wx=b?(w*3+1)/2+2:w+2; ds_hy=h+2; if(ds_wx>1024)ds_wx=1024; if(ds_hy>512)ds_hy=512; ds_ok=1; }
static inline int ov_circ(int a0,int a1,int d0,int len,int size){   /* [a0,a1] (sem wrap) cruza [d0,d0+len) modulo size? */
  int d1=d0+len-1; if(d1<size)return a0<=d1&&a1>=d0; return a1>=d0||a0<=d1-size; }
static inline void dmg(int x0,int y0,int x1,int y1){ if(dmg_hit)return;
  if(x0<0||y0<0||x1>1023||y1>511||x1<x0||y1<y0){ dmg_hit=1; return; }
  if(!ds_ok)ds_update();
  if(ov_circ(x0,x1,ds_x,ds_wx,1024)&&ov_circ(y0,y1,ds_y,ds_hy,512))dmg_hit=1; }

static inline uint16_t* vp(int x,int y){return &vram[(y&511)*1024+(x&1023)];}
static inline int sext11(uint32_t v){return ((int32_t)(v<<21))>>21;}
/* coordenada do vertice: 11 bits com sinal, DEPOIS de somar o offset de desenho (o hardware trunca a soma a 11 bits) */
static inline int vtx(uint32_t raw,int off){ return sext11((uint32_t)(sext11(raw)+off)); }
/* vertice de POLIGONO/LINHA: so a coordenada crua tem 11 bits com sinal; o offset de desenho e somado SEM envolver de novo (como o Mednafen).
   A geometria (arestas, inclinacoes) e a regra de tamanho maximo 1023x511 usam as coordenadas somadas; um vertice que passa de 1023 depois do offset
   (ex.: jogo que desenha na metade direita da VRAM com offset 768) fica fora da area de desenho e e recortado, em vez de virar -1023 e esticar o poligono. */
static inline int vtxp(uint32_t raw,int off){ return sext11(raw)+off; }

typedef struct{int x,y,r,g,b,u,v;}V;
static const int dith[4][4]={{-4,0,-3,1},{2,-2,3,-1},{-3,1,-4,0},{3,-1,2,-2}};

/* Escrita de um pixel. r,g,b chegam em 8 bits e podem estourar (modulacao de textura >80h, dither): saturam em 0..255 ("clamp"), viram 5 bits
   (>>3) e SO ENTAO a mistura semitransparente e feita, em 5 bits por canal (media = piso da media; soma/subtracao saturam em 0..31;
   modo 3 soma f>>2), exatamente como o framebuffer de 15 bits do hardware. O mesmo calculo vale no espelho em alta resolucao (spans vetoriais). */
static inline __attribute__((always_inline)) uint16_t blend5(uint16_t bg,int r,int g,int b,int semi,int mode){
  r=(r<0?0:r>255?255:r)>>3; g=(g<0?0:g>255?255:g)>>3; b=(b<0?0:b>255?255:b)>>3;
  if(semi){ int br=bg&31,bgc=(bg>>5)&31,bb=(bg>>10)&31;
    switch(mode){
      case 0: r=(br+r)>>1; g=(bgc+g)>>1; b=(bb+b)>>1; break;
      case 1: r+=br; g+=bgc; b+=bb; if(r>31)r=31; if(g>31)g=31; if(b>31)b=31; break;
      case 2: r=br-r; g=bgc-g; b=bb-b; if(r<0)r=0; if(g<0)g=0; if(b<0)b=0; break;
      default: r=br+(r>>2); g=bgc+(g>>2); b=bb+(b>>2); if(r>31)r=31; if(g>31)g=31; if(b>31)b=31; } }
  return (uint16_t)(r|(g<<5)|(b<<10)); }
static inline void put_px(int x,int y,int r,int g,int b,int semi,int mode){
  if(x<da_x1||x>da_x2||y<da_y1||y>da_y2)return;
  uint16_t*p=vp(x,y); uint16_t bg=*p;
  if(check_mask&&(bg&0x8000))return;
  *p=blend5(bg,r,g,b,semi,mode)|(set_mask?0x8000:0);
}
/* escrita de um pixel ja dentro da area de desenho (o recorte e feito antes, por primitiva) */
static inline void plot(uint16_t*p,int r,int g,int b,int semi,int mode,int chk,uint16_t setm){
  uint16_t bg=*p;
  if(chk&&(bg&0x8000))return;
  *p=blend5(bg,r,g,b,semi,mode)|setm;
}
/* contexto de textura calculado UMA vez por primitiva (antes: recalculado por pixel) */
typedef struct{int uA,uO,vA,vO,bx,by,depth,clx; const uint16_t*cl;}TC;
static inline void tc_setup(TC*t,uint32_t tp,uint32_t clut){
  t->uA=~(tw_mask_x*8); t->uO=(tw_off_x&tw_mask_x)*8; t->vA=~(tw_mask_y*8); t->vO=(tw_off_y&tw_mask_y)*8;
  t->bx=(tp&0xf)*64; t->by=((tp>>4)&1)*256; t->depth=(tp>>7)&3; t->clx=(clut&0x3f)*16; t->cl=&vram[(((clut>>6)&0x1ff))*1024]; }
static inline __attribute__((always_inline)) uint16_t tc_fetchD(const TC*t,int u,int v,const int D){
  u=((u&t->uA)|t->uO)&255; v=((v&t->vA)|t->vO)&255;
  const uint16_t*row=&vram[((t->by+v)&511)*1024];
  if(D==0){ uint16_t w=row[(t->bx+(u>>2))&1023]; return t->cl[(t->clx+((w>>((u&3)*4))&15))&1023]; }
  if(D==1){ uint16_t w=row[(t->bx+(u>>1))&1023]; return t->cl[(t->clx+((w>>((u&1)*8))&255))&1023]; }
  return row[(t->bx+u)&1023]; }
static inline uint16_t tc_fetch(const TC*t,int u,int v){
  u=((u&t->uA)|t->uO)&255; v=((v&t->vA)|t->vO)&255;
  const uint16_t*row=&vram[((t->by+v)&511)*1024];
  if(t->depth==0){ uint16_t w=row[(t->bx+(u>>2))&1023]; return t->cl[(t->clx+((w>>((u&3)*4))&15))&1023]; }
  if(t->depth==1){ uint16_t w=row[(t->bx+(u>>1))&1023]; return t->cl[(t->clx+((w>>((u&1)*8))&255))&1023]; }
  return row[(t->bx+u)&1023]; }

typedef struct{int textured,gouraud,semi,raw,dither; uint32_t tp,clut;}Fl;
static inline int cdiv_pos(int n,int d){ return n>=0?(n+d-1)/d:-((-n)/d); }   /* teto de n/d, d>0 */
static inline int fdiv_pos(int n,int d){ return n>=0?n/d:-((-n+d-1)/d); }     /* piso de n/d, d>0 */
static inline int clamp255(int64_t v){ return v<0?0:v>255?255:(int)v; }
typedef struct{ V a; uint16_t*buf; int stride,xmask,ymask; int minx,miny,maxx,maxy,area,d0x,d0y,d1x,d1y,d2x,w0,w1,ex0,ex1,ex2,mode,chk,semi,flat_fast; uint16_t setm,flatpx;
  int64_t gr0,gg0,gb0,gu0,gv0,grx,ggx,gbx,gux,gvx,gry,ggy,gby,guy,gvy; TC tc; int G,T,RAW,DITH; }TS;
static inline __attribute__((always_inline)) void tri_loop(const TS*S,const int G,const int T,const int RAW,const int DITH,const int D){
  const int minx=S->minx,miny=S->miny,maxx=S->maxx,maxy=S->maxy,area=S->area,d0x=S->d0x,d0y=S->d0y,d1x=S->d1x,d1y=S->d1y,s2=S->d2x,mode=S->mode,chk=S->chk,semi0=S->semi;
  const uint16_t setm=S->setm; const int xmask=S->xmask; const TC tc=S->tc; const int ar=S->a.r,ag=S->a.g,ab=S->a.b;
  const int64_t grx=S->grx,ggx=S->ggx,gbx=S->gbx,gux=S->gux,gvx=S->gvx;
  int e0=S->w0,e1=S->w1; /* valores no inicio (minx) da linha atual */
  for(int y=miny;y<=maxy;y++,e0+=d0y,e1+=d1y){
    int v0=e0-S->ex0, v1=e1-S->ex1, v2=(area-e0-e1)-S->ex2;
    int tlo=0,thi=maxx-minx;
    if(d0x>0){int t=cdiv_pos(-v0,d0x);if(t>tlo)tlo=t;} else if(d0x<0){int t=fdiv_pos(v0,-d0x);if(t<thi)thi=t;} else if(v0<0)continue;
    if(d1x>0){int t=cdiv_pos(-v1,d1x);if(t>tlo)tlo=t;} else if(d1x<0){int t=fdiv_pos(v1,-d1x);if(t<thi)thi=t;} else if(v1<0)continue;
    if(s2>0){int t=cdiv_pos(-v2,s2);if(t>tlo)tlo=t;} else if(s2<0){int t=fdiv_pos(v2,-s2);if(t<thi)thi=t;} else if(v2<0)continue;
    if(tlo>thi)continue;
    uint16_t*row=&S->buf[(size_t)(y&S->ymask)*S->stride]; int dy=y-miny;
    if(S->flat_fast){ for(int t=tlo,x=minx+tlo;t<=thi;t++,x++)row[x&xmask]=S->flatpx; continue; }
    int64_t rr=S->gr0+S->gry*dy,gg=S->gg0+S->ggy*dy,bb=S->gb0+S->gby*dy,uu=S->gu0+S->guy*dy,vv=S->gv0+S->gvy*dy;
    const int*dr=dith[y&3];
    /* acumuladores incrementais: (base + grad*t) == soma de t parcelas em aritmetica de 64 bits, entao o resultado e identico ao produto por pixel */
    int64_t ra=rr+grx*tlo, ga=gg+ggx*tlo, ba=bb+gbx*tlo, ua=uu+gux*tlo, va=vv+gvx*tlo;
    for(int t=tlo,x=minx+tlo;t<=thi;t++,x++,ra+=grx,ga+=ggx,ba+=gbx,ua+=gux,va+=gvx){
      int r,g,bl;
      if(G){ r=clamp255(ra>>32); g=clamp255(ga>>32); bl=clamp255(ba>>32); } else { r=ar;g=ag;bl=ab; }
      int semi=semi0;
      if(T){
        int u=clamp255(ua>>32), v=clamp255(va>>32);
        uint16_t tx=tc_fetchD(&tc,u,v,D); if(tx==0)continue;
        int tr=(tx&31)<<3,tg=((tx>>5)&31)<<3,tb=((tx>>10)&31)<<3;
        if(RAW){r=tr;g=tg;bl=tb;} else {r=(tr*r)>>7;g=(tg*g)>>7;bl=(tb*bl)>>7;}
        semi=semi0&&(tx>>15);
      }
      if(DITH){int d=dr[x&3];r+=d;g+=d;bl+=d;}
      plot(&row[x&xmask],r,g,bl,semi,mode,chk,setm);
    }
  }
}
/* Triangulo: mesma cobertura (regra top-left) e mesma interpolacao de antes, mas com funcoes de aresta incrementais,
   intervalo [x0,x1] calculado por linha e atributos em ponto fixo 16.16 (sem divisao de 64 bits por pixel). */
typedef struct{ uint16_t*buf; int stride,xmask,ymask,cx1,cy1,cx2,cy2,hr; }TT;   /* alvo de desenho: VRAM nativa ou espelho em alta resolucao */
static int tri_setup(V a,V b,V c,Fl f,const TT*T,TS*S){
  int minx=a.x<b.x?a.x:b.x;minx=minx<c.x?minx:c.x; int maxx=a.x>b.x?a.x:b.x;maxx=maxx>c.x?maxx:c.x;
  int miny=a.y<b.y?a.y:b.y;miny=miny<c.y?miny:c.y; int maxy=a.y>b.y?a.y:b.y;maxy=maxy>c.y?maxy:c.y;
  if(!T->hr&&(maxx-minx>=1024||maxy-miny>=512))return 0;
  int area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
  if(!area)return 0;
  if(area<0){V t=b;b=c;c=t;area=-area;}
  if(minx<T->cx1)minx=T->cx1;if(miny<T->cy1)miny=T->cy1;if(maxx>T->cx2)maxx=T->cx2;if(maxy>T->cy2)maxy=T->cy2;
  if(minx>maxx||miny>maxy)return 0;
  int mode=(f.tp>>5)&3, chk=check_mask; uint16_t setm=set_mask?0x8000:0;
  /* w0=(p,b,c) w1=(p,c,a) w2=area-w0-w1 ; derivadas em x e y */
  int d0x=b.y-c.y,d0y=c.x-b.x, d1x=c.y-a.y,d1y=a.x-c.x, d2x=-d0x-d1x;
  int w0=(b.x-minx)*(c.y-miny)-(b.y-miny)*(c.x-minx), w1=(c.x-minx)*(a.y-miny)-(c.y-miny)*(a.x-minx);
  /* bordas "de baixo/direita" excluem pixels com peso 0 (top-left): pixel vale se w_i >= ex_i */
  /* regra top-left do hardware: um quad (x0,y0)-(x1,y1) cobre x0..x1-1 e y0..y1-1 (igual a um sprite do mesmo tamanho). Com a orientacao normalizada
     (area>0, horario na tela) o interior fica a direita de cada aresta: sobem = arestas da ESQUERDA (incluidas), horizontais para a direita = TOPO (incluidas);
     descem = DIREITA e horizontais para a esquerda = BASE (excluidas quando o pixel cai exatamente sobre elas). (v13-v21 tinham isso invertido: o poligono saia 1 pixel
     deslocado para baixo/direita em relacao a sprites e fills, deixando linha vazia no topo/esquerda e sobra na base/direita.) */
  int ex0=((c.y-b.y)>0||((c.y-b.y)==0&&(c.x-b.x)<0)), ex1=((a.y-c.y)>0||((a.y-c.y)==0&&(a.x-c.x)<0)), ex2=((b.y-a.y)>0||((b.y-a.y)==0&&(b.x-a.x)<0));
  /* gradientes (32.32) dos atributos: valor = (A*w0+B*w1+C*w2)/area. Uma unica divisao (1/area) + multiplicacoes de 128 bits;
     +2^-21 no valor inicial faz valores exatamente inteiros cairem no inteiro certo (o piso original). */
  int64_t gr0=0,gg0=0,gb0=0,gu0=0,gv0=0, grx=0,ggx=0,gbx=0,gux=0,gvx=0, gry=0,ggy=0,gby=0,guy=0,gvy=0;
  #define PLANE(attr,v0,vx,vy) do{ int64_t w2_=area-w0-w1; int64_t N=(int64_t)a.attr*w0+(int64_t)b.attr*w1+(int64_t)c.attr*w2_; \
      v0=MULINV(N,0)+(1LL<<11); \
      int64_t nx=(int64_t)(a.attr-c.attr)*d0x+(int64_t)(b.attr-c.attr)*d1x, ny=(int64_t)(a.attr-c.attr)*d0y+(int64_t)(b.attr-c.attr)*d1y; \
      vx=MULINV(nx,1); vy=MULINV(ny,1); }while(0)
  #ifdef __SIZEOF_INT128__
  __int128 inv=0; if(f.gouraud||f.textured)inv=((__int128)1<<63)/area;
  #define MULINV(n,rnd) ((int64_t)((((__int128)(n))*inv+((rnd)?((__int128)1<<30):0))>>31))
  #else
  #define MULINV(n,rnd) ((int64_t)((((n)*4294967296.0)/(double)area)+((rnd)?0.5:0.0)))
  #endif
  if(f.gouraud){ PLANE(r,gr0,grx,gry); PLANE(g,gg0,ggx,ggy); PLANE(b,gb0,gbx,gby); }
  if(f.textured){ PLANE(u,gu0,gux,guy); PLANE(v,gv0,gvx,gvy); }
  S->a=a; S->buf=T->buf; S->stride=T->stride; S->xmask=T->xmask; S->ymask=T->ymask; S->minx=minx; S->miny=miny; S->maxx=maxx; S->maxy=maxy; S->area=area; S->d0x=d0x;S->d0y=d0y;S->d1x=d1x;S->d1y=d1y;S->d2x=d2x; S->w0=w0;S->w1=w1; S->ex0=ex0;S->ex1=ex1;S->ex2=ex2;
  S->gr0=gr0;S->gg0=gg0;S->gb0=gb0;S->gu0=gu0;S->gv0=gv0;S->grx=grx;S->ggx=ggx;S->gbx=gbx;S->gux=gux;S->gvx=gvx;S->gry=gry;S->ggy=ggy;S->gby=gby;S->guy=guy;S->gvy=gvy;
  S->mode=mode; S->chk=chk; S->setm=setm; S->semi=f.semi; S->flat_fast=!f.gouraud&&!f.textured&&!f.semi&&!f.dither&&!chk;
  S->flatpx=((a.r>>3)&31)|(((a.g>>3)&31)<<5)|(((a.b>>3)&31)<<10)|setm;
  S->G=f.gouraud; S->T=f.textured; S->RAW=f.raw; S->DITH=f.dither;
  if(f.textured)tc_setup(&S->tc,f.tp,f.clut);
  #undef PLANE
  #undef MULINV
  return 1;
}
/* versao nativa (exata): o laco interno e gerado uma vez por combinacao (gouraud, textura, raw, dither): sem testes de flag por pixel */
static void tri_run(V a,V b,V c,Fl f,const TT*T){
  TS S; if(!tri_setup(a,b,c,f,T,&S))return;
  const int dp=f.textured?(S.tc.depth>2?2:S.tc.depth):2;     /* profundidade da textura (4/8/15 bpp) tambem vira variante: sem desvio por pixel */
  switch(((f.gouraud?8:0)|(f.textured?4:0)|(f.raw?2:0)|(f.dither?1:0))*3+dp){
    #define TC_(g,t,r,d) case (((g)<<3|(t)<<2|(r)<<1|(d))*3+2): tri_loop(&S,g,t,r,d,2); break;
    #define TD_(g,r,d) case (((g)<<3|4|(r)<<1|(d))*3+0): tri_loop(&S,g,1,r,d,0); break; case (((g)<<3|4|(r)<<1|(d))*3+1): tri_loop(&S,g,1,r,d,1); break; case (((g)<<3|4|(r)<<1|(d))*3+2): tri_loop(&S,g,1,r,d,2); break;
    TC_(0,0,0,0) TC_(0,0,0,1) TC_(0,0,1,0) TC_(0,0,1,1) TD_(0,0,0) TD_(0,0,1) TD_(0,1,0) TD_(0,1,1)
    TC_(1,0,0,0) TC_(1,0,0,1) TC_(1,0,1,0) TC_(1,0,1,1) TD_(1,0,0) TD_(1,0,1) TD_(1,1,0) TD_(1,1,1)
    #undef TC_
    #undef TD_
  }
}
/* ===================== resolucao interna (renderizacao em alta resolucao) =====================
   A VRAM nativa (1024x512: texturas, CLUTs, transferencias) e sempre mantida e desenhada exatamente como antes. Quando a
   escala e maior que 1x existe tambem um ESPELHO "hr" com (hr_s2/2) vezes a resolucao (escala pode ser fracionaria, ex.: 4,5x).
   Cada primitiva e desenhada nos dois: na nativa como sempre e no espelho com os vertices ampliados (geometria nitida,
   texturas amostradas da VRAM nativa). A saida de video mostra o espelho.
   Conteudo que chega por upload/copia sem detalhe e marcado "stale" por ladrilhos de 16x16 pixels nativos e so e replicado
   (cada pixel vira um bloco) quando alguem precisa: desenhar por cima ou exibir. */
static int hr_s2=2;                       /* 2*escala; 2 = nativo (espelho desligado) */
static uint16_t*hr=NULL; static int HW=1024,HH=512; static uint8_t hr_stale[64*32]; static int hr_prim=0;
#define HP(v) (((v)*hr_s2)>>1)            /* inicio (em pixels hr) do bloco do pixel nativo v */
static void hr_replicate(int x0,int y0,int x1,int y1){        /* pixels nativos [x0,x1) x [y0,y1), sem wrap */
  for(int y=y0;y<y1;y++){
    int hy0=HP(y),hy1=HP(y+1); uint16_t*row=&hr[(size_t)hy0*HW]; const uint16_t*src=&vram[y*1024];
    for(int x=x0;x<x1;x++){ uint16_t v=src[x]; int a=HP(x),b=HP(x+1); for(int k=a;k<b;k++)row[k]=v; }
    int sx=HP(x0),ex=HP(x1); for(int r=hy0+1;r<hy1;r++)memcpy(&hr[(size_t)r*HW+sx],&row[sx],(size_t)(ex-sx)*2); } }
static void hr_flush(void);
static inline void hr_sync_tile(int tx,int ty){ uint8_t*s=&hr_stale[ty*64+tx]; if(*s){ hr_flush(); hr_replicate(tx*16,ty*16,tx*16+16,ty*16+16); *s=0; } }
#define HR_TILES(X0,Y0,W,H,BODY) for(int yy_=(Y0);yy_<(Y0)+(H);yy_=((yy_>>4)+1)<<4) for(int xx_=(X0);xx_<(X0)+(W);xx_=((xx_>>4)+1)<<4){ int tx=(xx_&1023)>>4,ty=(yy_&511)>>4; BODY; }
static void hr_sync_rect(int x,int y,int w,int h){ if(w<=0||h<=0)return; HR_TILES(x,y,w,h,hr_sync_tile(tx,ty)) }
static void hr_mark_stale(int x,int y,int w,int h){ if(hr_s2<=2||w<=0||h<=0)return; HR_TILES(x,y,w,h,hr_stale[ty*64+tx]=1) }
/* operacao que vai SOBRESCREVER o retangulo (sem wrap): so os ladrilhos cobertos parcialmente precisam do conteudo atual */
static inline int tile_full(int tx,int ty,int x,int y,int w,int h){ return tx*16>=x&&tx*16+16<=x+w&&ty*16>=y&&ty*16+16<=y+h; }
static void hr_prep_overwrite(int x,int y,int w,int h){ HR_TILES(x,y,w,h,if(!tile_full(tx,ty,x,y,w,h))hr_sync_tile(tx,ty)) }
static void hr_mark_fresh_full(int x,int y,int w,int h){ HR_TILES(x,y,w,h,if(tile_full(tx,ty,x,y,w,h))hr_stale[ty*64+tx]=0) }
/* prepara o espelho para uma primitiva cujo retangulo (inclusivo, ja recortado pela area de desenho) e x0..x1 / y0..y1.
   Retorna 1 se tambem deve ser desenhada no espelho. */
static int hr_begin(int x0,int y0,int x1,int y1){
  if(hr_s2<=2||x1<x0||y1<y0)return 0;
  int w=x1-x0+1,h=y1-y0+1;
  if(x0<0||y0<0||x1>1023||y1>511){ hr_mark_stale(x0&1023,y0&511,w,h); return 0; }   /* wrap da VRAM: so a versao nativa */
  hr_sync_rect(x0,y0,w,h); return 1; }
static inline V hr_sc(V v){ v.x=HP(v.x); v.y=HP(v.y); return v; }

/* ---- linhas: n passos ao longo do eixo maior; o ponto i arredonda para o pixel mais proximo (+0,5, desempate para baixo quando a linha vai para a
   esquerda/cima), como o hardware, em vez de truncar para zero (isso deslocava a linha ate meio pixel e a deixava assimetrica). ---- */
static inline int fdiv_i(int64_t n,int64_t d){ int64_t q=n/d; if((n%d)&&((n<0)!=(d<0)))q--; return (int)q; }
static inline int line_len(V a,V b){ int dx=abs(b.x-a.x),dy=abs(b.y-a.y); return dx>dy?dx:dy; }
static inline void line_pt(V a,V b,int n,int i,int*x,int*y){
  if(!n){ *x=a.x; *y=a.y; return; }
  int64_t dx=b.x-a.x, dy=b.y-a.y, k2=2LL*n;
  int64_t vx=2LL*a.x*n+2*dx*i+n-(dx<0), vy=2LL*a.y*n+2*dy*i+n-(dy<0);
  *x=fdiv_i(vx,k2); *y=fdiv_i(vy,k2); }
#include "conv.h"
#include "gpu_hr.inc"
static void tri(V a,V b,V c,Fl f){
  { int minx=a.x<b.x?a.x:b.x;minx=minx<c.x?minx:c.x; int maxx=a.x>b.x?a.x:b.x;maxx=maxx>c.x?maxx:c.x;
    int miny=a.y<b.y?a.y:b.y;miny=miny<c.y?miny:c.y; int maxy=a.y>b.y?a.y:b.y;maxy=maxy>c.y?maxy:c.y;
    if(maxx-minx>=1024||maxy-miny>=512)return;
    /* cada triangulo escreve na VRAM nativa: se algum comando ainda na fila le essa area como textura/CLUT, esvazia a fila antes
       (um quad = 2 triangulos; o 2o nao pode sobrescrever a textura que a thread ainda le para o 1o) */
    if(hz_cnt){ int x0=minx<da_x1?da_x1:minx, x1=maxx>da_x2?da_x2:maxx, y0=miny<da_y1?da_y1:miny, y1=maxy>da_y2?da_y2:maxy; if(x0<=x1&&y0<=y1)hz_check(x0,y0,x1,y1); } }
  TT t1={vram,1024,1023,511,da_x1,da_y1,da_x2,da_y2,0}; tri_run(a,b,c,f,&t1);
  if(hr_prim){ TT th={hr,HW,-1,-1,HP(da_x1),HP(da_y1),HP(da_x2+1)-1,HP(da_y2+1)-1,1}; HCmd*q=hq_slot();
    if(tri_setup(hr_sc(a),hr_sc(b),hr_sc(c),f,&th,&q->u.tri)){ q->type=HC_TRI; q->y0=q->u.tri.miny; q->y1=q->u.tri.maxy; if(f.textured)hz_mark_tex(&q->u.tri.tc); hq_publish(q); } } }

static void line(V a,V b,Fl f){
  { int dx=abs(b.x-a.x),dy=abs(b.y-a.y); if(dx>1023||dy>511)return; }   /* distancia maxima entre vertices: 1023 x 511 (o hardware nao desenha acima disso) */
  const int n=line_len(a,b);
  if(hr_prim){ HCmd*q=hq_slot(); HLine*L=&q->u.line; L->a=a; L->b=b; L->f=f; L->dax1=da_x1; L->dax2=da_x2; L->day1=da_y1; L->day2=da_y2; L->mode=(texpage>>5)&3; L->chk=check_mask; L->setm=set_mask?0x8000:0;
    int ymin=a.y<b.y?a.y:b.y, ymax=a.y<b.y?b.y:a.y; if(ymin<da_y1)ymin=da_y1; if(ymax>da_y2)ymax=da_y2;
    q->type=HC_LINE; q->y0=HP(ymin); q->y1=HP(ymax+1)-1; if(q->y0<0)q->y0=0; hq_publish(q); }
  for(int i=0;i<=n;i++){int x,y; line_pt(a,b,n,i,&x,&y);
    int r=a.r,g=a.g,bl=a.b; if(f.gouraud&&n){r=a.r+(b.r-a.r)*i/n;g=a.g+(b.g-a.g)*i/n;bl=a.b+(b.b-a.b)*i/n;}
    if(f.dither){int d=dith[y&3][x&3];r+=d;g+=d;bl+=d;}
    put_px(x,y,r,g,bl,f.semi,(texpage>>5)&3); } }
static void rect1x(int x,int y,int w,int h,int r,int g,int b,Fl f,int u0,int v0){
  int flipx=(texpage>>12)&1, flipy=(texpage>>13)&1; int mode=(texpage>>5)&3; int chk=check_mask; uint16_t setm=set_mask?0x8000:0;
  if(w<=0||h<=0)return;
  int xa=x<da_x1?da_x1:x, xb=(x+w-1)>da_x2?da_x2:(x+w-1), ya=y<da_y1?da_y1:y, yb=(y+h-1)>da_y2?da_y2:(y+h-1);
  if(xa>xb||ya>yb)return;
  TC tc; if(f.textured)tc_setup(&tc,f.tp,f.clut);
  if(!f.textured&&!f.semi&&!chk){ uint16_t px=((r>>3)&31)|(((g>>3)&31)<<5)|(((b>>3)&31)<<10)|setm;
    for(int py=ya;py<=yb;py++){ uint16_t*row=&vram[(py&511)*1024]; if(xb<1024&&xa>=0){ for(int pxx=xa;pxx<=xb;pxx++)row[pxx]=px; } else for(int pxx=xa;pxx<=xb;pxx++)row[pxx&1023]=px; }
    return; }
  for(int py=ya;py<=yb;py++){ uint16_t*row=&vram[(py&511)*1024]; int j=py-y; int v=flipy?v0-j:v0+j;
    for(int pxx=xa;pxx<=xb;pxx++){
      int i=pxx-x; int rr=r,gg=g,bb=b,semi=f.semi;
      if(f.textured){ int u=flipx?u0-i:u0+i; uint16_t tx=tc_fetch(&tc,u,v); if(tx==0)continue;
        int tr=(tx&31)<<3,tg=((tx>>5)&31)<<3,tb=((tx>>10)&31)<<3;
        if(f.raw){rr=tr;gg=tg;bb=tb;}else{rr=(tr*r)>>7;gg=(tg*g)>>7;bb=(tb*b)>>7;} semi=f.semi&&(tx>>15); }
      plot(&row[pxx&1023],rr,gg,bb,semi,mode,chk,setm); } } }

static void rect(int x,int y,int w,int h,int r,int g,int b,Fl f,int u0,int v0){
  if(w>0&&h>0){ int xa=x<da_x1?da_x1:x, xb=(x+w-1)>da_x2?da_x2:(x+w-1), ya=y<da_y1?da_y1:y, yb=(y+h-1)>da_y2?da_y2:(y+h-1); if(xa<=xb&&ya<=yb)dmg(xa,ya,xb,yb); }
  if(hr_s2>2&&w>0&&h>0){ int xa=x<da_x1?da_x1:x, xb=(x+w-1)>da_x2?da_x2:(x+w-1), ya=y<da_y1?da_y1:y, yb=(y+h-1)>da_y2?da_y2:(y+h-1);
    if(xa<=xb&&ya<=yb)hz_check(xa,ya,xb,yb);
    hr_prim=hr_begin(xa,ya,xb,yb); }
  rect1x(x,y,w,h,r,g,b,f,u0,v0);
  if(hr_prim){ hr_prim=0; HCmd*q=hq_slot(); HRect*R=&q->u.rect; R->x=x;R->y=y;R->w=w;R->h=h;R->r=r;R->g=g;R->b=b;R->u0=u0;R->v0=v0;R->f=f;
    R->flipx=(texpage>>12)&1; R->flipy=(texpage>>13)&1; R->mode=(texpage>>5)&3; R->chk=check_mask; R->setm=set_mask?0x8000:0;
    R->cx1=HP(da_x1); R->cy1=HP(da_y1); R->cx2=HP(da_x2+1)-1; R->cy2=HP(da_y2+1)-1; if(f.textured){ tc_setup(&R->tc,f.tp,f.clut); hz_mark_tex(&R->tc); }
    int Ya=HP(y),Yb=HP(y+h)-1; if(Ya<R->cy1)Ya=R->cy1; if(Yb>R->cy2)Yb=R->cy2; if(Ya<0)Ya=0; q->type=HC_RECT; q->y0=Ya; q->y1=Yb; hq_publish(q); } }
static int cmd_words(uint32_t c){
  uint8_t op=c>>24;
  if(op==0x02) return 3;
  if(op>=0x20&&op<0x40){int nv=(op&8)?4:3,tex=(op&4)?1:0,g=(op&0x10)?1:0;return 1+nv*(1+tex)+(g?nv-1:0);}
  if(op>=0x40&&op<0x60){ if(op&8) return -1; return (op&0x10)?4:3; }
  if(op>=0x60&&op<0x80){int sz=(op>>3)&3;return 2+((op&4)?1:0)+(sz==0?1:0);}
  if(op>=0x80&&op<0xa0) return 4;
  if(op>=0xa0&&op<0xe0) return 3;
  return 1; }
static void setc(V*v,uint32_t c){v->r=c&255;v->g=(c>>8)&255;v->b=(c>>16)&255;}
static void poly(void){
  uint32_t op=fifo[0]>>24; int nv=(op&8)?4:3,tex=(op&4)?1:0,g=(op&0x10)?1:0; Fl f={0};
  f.textured=tex;f.gouraud=g;f.semi=(op>>1)&1;f.raw=op&1;f.dither=(texpage>>9)&1&&(g||(tex&&!f.raw));
  V v[4]; int k=1; uint32_t col=fifo[0];
  for(int i=0;i<nv;i++){
    if(i>0&&g)col=fifo[k++];
    setc(&v[i],col); uint32_t xy=fifo[k++]; v[i].x=vtxp(xy,off_x); v[i].y=vtxp(xy>>16,off_y);
    if(tex){uint32_t t=fifo[k++]; v[i].u=t&255;v[i].v=(t>>8)&255; if(i==0)f.clut=t>>16; if(i==1)f.tp=t>>16;}
  }
  if(!tex)f.tp=texpage; 
  else { texpage=(texpage&~0x9ffu)|(f.tp&0x9ff); f.tp=(f.tp&0x1ff)|(texpage&~0x1ffu); }
  { int x0=v[0].x,x1=x0,y0=v[0].y,y1=y0; for(int i=1;i<nv;i++){ if(v[i].x<x0)x0=v[i].x; if(v[i].x>x1)x1=v[i].x; if(v[i].y<y0)y0=v[i].y; if(v[i].y>y1)y1=v[i].y; }
    if(x0<da_x1)x0=da_x1; if(y0<da_y1)y0=da_y1; if(x1>da_x2)x1=da_x2; if(y1>da_y2)y1=da_y2; if(x0<=x1&&y0<=y1)dmg(x0,y0,x1,y1); }
  if(hr_s2>2){ int x0=v[0].x,x1=x0,y0=v[0].y,y1=y0; for(int i=1;i<nv;i++){ if(v[i].x<x0)x0=v[i].x; if(v[i].x>x1)x1=v[i].x; if(v[i].y<y0)y0=v[i].y; if(v[i].y>y1)y1=v[i].y; }
    if(x0<da_x1)x0=da_x1; if(y0<da_y1)y0=da_y1; if(x1>da_x2)x1=da_x2; if(y1>da_y2)y1=da_y2; if(x0<=x1&&y0<=y1)hz_check(x0,y0,x1,y1); hr_prim=hr_begin(x0,y0,x1,y1); }
  tri(v[0],v[1],v[2],f); if(nv==4)tri(v[1],v[2],v[3],f); hr_prim=0; gpu_prims++;}
static void draw_line(V a,V b,Fl f){
  { int x0=a.x<b.x?a.x:b.x,x1=a.x<b.x?b.x:a.x,y0=a.y<b.y?a.y:b.y,y1=a.y<b.y?b.y:a.y; if(x0<da_x1)x0=da_x1; if(y0<da_y1)y0=da_y1; if(x1>da_x2)x1=da_x2; if(y1>da_y2)y1=da_y2; if(x0<=x1&&y0<=y1){ dmg(x0,y0,x1,y1); if(hr_s2>2)hz_check(x0,y0,x1,y1); } if(hr_s2>2)hr_prim=hr_begin(x0,y0,x1,y1); }
  line(a,b,f); hr_prim=0; gpu_prims++; }
/* ---- polilinhas (GP0 48h/4Ah/58h/5Ah): lista de vertices terminada por uma palavra com (w&F000F000)==50005000 (so vale depois de 2 vertices).
   Cada segmento e uma linha comum (cor interpolada no gouraud); o vertice compartilhado e desenhado duas vezes, como no hardware. ---- */
static struct{ int gour,semi,nv,want_color; uint32_t color; V prev; }pl;
static void pl_start(uint32_t cmd){ pl.gour=(cmd>>28)&1; pl.semi=(cmd>>25)&1; pl.nv=0; pl.want_color=0; pl.color=cmd&0xffffff; }
/* devolve 1 quando a lista terminou */
static int pl_word(uint32_t w){
  if(pl.nv>=2&&(w&0xf000f000)==0x50005000)return 1;
  if(pl.want_color){ pl.color=w&0xffffff; pl.want_color=0; return 0; }
  V v; setc(&v,pl.color); v.x=vtxp(w,off_x); v.y=vtxp(w>>16,off_y);
  if(pl.nv>=1){ Fl f={0}; f.gouraud=pl.gour; f.semi=pl.semi; f.dither=(texpage>>9)&1; draw_line(pl.prev,v,f); }
  pl.prev=v; pl.nv++; pl.want_color=pl.gour; return 0; }
static uint64_t opcnt[256]; void gpu_stats(void){for(int i=0;i<256;i++)if(opcnt[i]&&i>=0x20&&i<0xe0)fprintf(stderr,"  op %02x : %llu\n",i,(unsigned long long)opcnt[i]);}
static int dbg=-1;
/* cronometro opcional (estatisticas na tela): soma o tempo gasto nos comandos de desenho/copia/preenchimento (inclui esperar as threads do espelho) */
static int prof_on=0; static uint64_t prof_ns=0;
static inline uint64_t prof_now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000000000ull+(uint64_t)t.tv_nsec; }
void gpu_prof_enable(int on){ prof_on=on; prof_ns=0; }
uint64_t gpu_prof_take(void){ uint64_t v=prof_ns; prof_ns=0; return v; }
static void gp0_exec(void){
  uint8_t op=fifo[0]>>24; gpu_cmds++; opcnt[op]++;
  if(dbg<0)dbg=getenv("GPUDBG")?atoi(getenv("GPUDBG")):0;
  if(dbg>0&&(op>=0xe1&&op<=0xe6||(gpu_cmds<dbg&&op>=0x20&&op<0x80))){fprintf(stderr,"[GP0] %08x %08x %08x %08x (off=%d,%d da=%d,%d-%d,%d)\n",fifo[0],fifo[1],fifo[2],fifo[3],off_x,off_y,da_x1,da_y1,da_x2,da_y2);dbg--;}
  if(op==0x02){int x=fifo[1]&0x3f0,y=(fifo[1]>>16)&0x1ff,w=((fifo[2]&0x3ff)+0xf)&~0xf,h=(fifo[2]>>16)&0x1ff;
    uint32_t c=fifo[0];uint16_t p=((c>>3)&31)|(((c>>11)&31)<<5)|(((c>>19)&31)<<10);
    if(w>0&&h>0){ if(x+w>1024||y+h>512)dmg_hit=1; else dmg(x,y,x+w-1,y+h-1); }
    int hrf=hr_s2>2&&w>0&&h>0&&x+w<=1024&&y+h<=512;
    if(hr_s2>2){ if(hrf){ hz_check(x,y,x+w-1,y+h-1); hr_prep_overwrite(x,y,w,h); } else { hr_flush(); hr_mark_stale(x,y,w,h); } }   /* o fill nativo escreve na VRAM agora: so espera a fila se algum comando ainda le essa area como textura */
    for(int j=0;j<h;j++){ uint16_t*row=&vram[((y+j)&511)*1024]; if(x+w<=1024){ for(int i=0;i<w;i++)row[x+i]=p; } else for(int i=0;i<w;i++)row[(x+i)&1023]=p; }
    if(hrf){ HCmd*q=hq_slot(); q->type=HC_FILL; q->y0=HP(y); q->y1=HP(y+h)-1; q->u.fill.xa=HP(x); q->u.fill.xb=HP(x+w); q->u.fill.p=p; hq_publish(q); hr_mark_fresh_full(x,y,w,h); } }
  else if(op>=0x20&&op<0x40) poly();
  else if(op>=0x40&&op<0x60){ Fl f={0};f.gouraud=(op&0x10)!=0;f.semi=(op>>1)&1;f.dither=(texpage>>9)&1;
    V a,b; setc(&a,fifo[0]);uint32_t c1=fifo[0];int k=1;a.x=vtxp(fifo[k],off_x);a.y=vtxp(fifo[k]>>16,off_y);k++;
    if(f.gouraud)c1=fifo[k++]; setc(&b,c1);b.x=vtxp(fifo[k],off_x);b.y=vtxp(fifo[k]>>16,off_y);
    draw_line(a,b,f); }
  else if(op>=0x60&&op<0x80){ Fl f={0};f.textured=(op&4)!=0;f.semi=(op>>1)&1;f.raw=op&1;f.tp=texpage;
    int k=1; uint32_t xy=fifo[k++]; int x=vtx(xy,off_x),y=vtx(xy>>16,off_y),u=0,v=0;
    if(f.textured){uint32_t t=fifo[k++];u=t&255;v=(t>>8)&255;f.clut=t>>16;}
    int sz=(op>>3)&3,w,h; if(sz==0){w=fifo[k]&0x3ff;h=(fifo[k]>>16)&0x1ff;}else{w=h=sz==1?1:sz==2?8:16;}
    rect(x,y,w,h,fifo[0]&255,(fifo[0]>>8)&255,(fifo[0]>>16)&255,f,u,v);gpu_prims++;}
  else if(op>=0x80&&op<0xa0){int sx=fifo[1]&0x3ff,sy=(fifo[1]>>16)&0x1ff,dx=fifo[2]&0x3ff,dy=(fifo[2]>>16)&0x1ff,w=fifo[3]&0x3ff,h=(fifo[3]>>16)&0x1ff;
    if(!w)w=1024;if(!h)h=512;
    if(dx+w>1024||dy+h>512)dmg_hit=1; else dmg(dx,dy,dx+w-1,dy+h-1);
    if(hr_s2>2)hr_flush();
    int nowrap=(sx+w<=1024&&dx+w<=1024&&sy+h<=512&&dy+h<=512), overlap=!(sx+w<=dx||dx+w<=sx||sy+h<=dy||dy+h<=sy);
    int masked=check_mask||set_mask;   /* a copia obedece aos bits de mascara (E6h): so a VRAM nativa e copiada pixel a pixel; o espelho refaz a area depois */
    int hrc=hr_s2>2&&nowrap&&!overlap&&!masked;
    if(hr_s2>2){ if(hrc){ hr_sync_rect(sx,sy,w,h); hr_prep_overwrite(dx,dy,w,h); } else hr_mark_stale(dx,dy,w,h); }
    if(masked){ const uint16_t sm=set_mask?0x8000:0; for(int j=0;j<h;j++)for(int i=0;i<w;i++){ uint16_t px=*vp(sx+i,sy+j); uint16_t*d=vp(dx+i,dy+j); if(check_mask&&(*d&0x8000))continue; *d=px|sm; } }
    else if(nowrap&&!overlap){ for(int j=0;j<h;j++)memcpy(&vram[(dy+j)*1024+dx],&vram[(sy+j)*1024+sx],(size_t)w*2); }
    else for(int j=0;j<h;j++)for(int i=0;i<w;i++)*vp(dx+i,dy+j)=*vp(sx+i,sy+j);
    if(hrc){ int dw=HP(dx+w)-HP(dx);
      if(!(hr_s2&1)){ for(int j=0;j<HP(dy+h)-HP(dy);j++)memcpy(&hr[(size_t)(HP(dy)+j)*HW+HP(dx)],&hr[(size_t)(HP(sy)+j)*HW+HP(sx)],(size_t)dw*2); }   /* escala inteira: blocos iguais */
      else { static int cm[1024*9+64]; if(dw<=(int)(sizeof cm/sizeof cm[0])){   /* escala fracionaria: blocos de tamanho variavel; mapeia coluna a coluna */
          for(int i=0;i<w;i++){ int d0=HP(dx+i),d1=HP(dx+i+1),s0=HP(sx+i),sc=HP(sx+i+1)-s0; for(int X=d0;X<d1;X++){ int t=X-d0; cm[X-HP(dx)]=s0+(t<sc-1?t:sc-1); } }
          for(int j=0;j<h;j++){ int d0=HP(dy+j),d1=HP(dy+j+1),s0=HP(sy+j),sc=HP(sy+j+1)-s0; for(int R=d0;R<d1;R++){ int t=R-d0; const uint16_t*src=&hr[(size_t)(s0+(t<sc-1?t:sc-1))*HW]; uint16_t*dst=&hr[(size_t)R*HW+HP(dx)]; for(int k=0;k<dw;k++)dst[k]=src[cm[k]]; } } } }
      hr_mark_fresh_full(dx,dy,w,h); } }
  else if(op>=0xa0&&op<0xc0){xfer_x=fifo[1]&0x3ff;xfer_y=(fifo[1]>>16)&0x1ff;xfer_w=fifo[2]&0x3ff;xfer_h=(fifo[2]>>16)&0x1ff;
    if(!xfer_w)xfer_w=1024;if(!xfer_h)xfer_h=512;xfer_cx=xfer_cy=0;xfer_mode=1; if(xfer_x+xfer_w>1024||xfer_y+xfer_h>512)dmg_hit=1; else dmg(xfer_x,xfer_y,xfer_x+xfer_w-1,xfer_y+xfer_h-1); if(hr_s2>2)hz_check(xfer_x,xfer_y,xfer_x+xfer_w-1,xfer_y+xfer_h-1); hr_mark_stale(xfer_x,xfer_y,xfer_w,xfer_h);}
  else if(op>=0xc0&&op<0xe0){xfer_x=fifo[1]&0x3ff;xfer_y=(fifo[1]>>16)&0x1ff;xfer_w=fifo[2]&0x3ff;xfer_h=(fifo[2]>>16)&0x1ff;
    if(!xfer_w)xfer_w=1024;if(!xfer_h)xfer_h=512;xfer_cx=xfer_cy=0;xfer_mode=2;}
  else if(op==0xe1) texpage=(texpage&~0x3fffu)|(fifo[0]&0x3fff);   /* bits 12-13 = espelhar sprites em X/Y */
  else if(op==0xe2){uint32_t v=fifo[0];tw_mask_x=v&31;tw_mask_y=(v>>5)&31;tw_off_x=(v>>10)&31;tw_off_y=(v>>15)&31;}
  else if(op==0xe3){da_x1=fifo[0]&0x3ff;da_y1=(fifo[0]>>10)&0x3ff;}
  else if(op==0xe4){da_x2=fifo[0]&0x3ff;da_y2=(fifo[0]>>10)&0x3ff; if(da_y2>511)da_y2=511;}   /* a VRAM tem 512 linhas: pixels abaixo disso sao recortados, nao reaparecem no topo */
  else if(op==0xe5){off_x=sext11(fifo[0]);off_y=sext11(fifo[0]>>11);}
  else if(op==0xe6){set_mask=fifo[0]&1;check_mask=(fifo[0]>>1)&1;}
}
void gp0_write(uint32_t v){
  ring[rpos++&31]=v;
  if(xfer_mode==1){
    for(int k=0;k<2&&xfer_mode==1;k++){uint16_t px=(v>>(16*k))&0xffff;if(!(check_mask&&(*vp(xfer_x+xfer_cx,xfer_y+xfer_cy)&0x8000)))*vp(xfer_x+xfer_cx,xfer_y+xfer_cy)=px|(set_mask?0x8000:0);
      if(++xfer_cx>=xfer_w){xfer_cx=0;if(++xfer_cy>=xfer_h){xfer_mode=0;if(xfer_x+xfer_w>1024||xfer_y+xfer_h>512)dmg_hit=1; else dmg(xfer_x,xfer_y,xfer_x+xfer_w-1,xfer_y+xfer_h-1);}}}
    return; }
  if(polyline){ if(pl_word(v)){polyline=0;} return; }
  if(fn==0){ fifo[0]=v; int n=cmd_words(v); if(n<0){polyline=1; pl_start(v); return;} fneed=n; fn=1; }
  else fifo[fn++]=v;
  if(fn>=fneed){ fn=0; unsigned op=fifo[0]>>24;
    if(prof_on&&op>=0x02&&op<0xe0){ uint64_t t0=prof_now(); gp0_exec(); prof_ns+=prof_now()-t0; } else gp0_exec(); }
}
void gp1_write(uint32_t v){
  uint32_t a=v&0xffffff;
  switch(v>>24){
    case 0:dmg_hit=1;ds_ok=0;dr_y1=0x10;dr_y2=0x100;disp_en=0;dma_dir=0;fn=0;xfer_mode=0;polyline=0;texpage=0;tw_mask_x=tw_mask_y=tw_off_x=tw_off_y=0;da_x1=da_y1=0;da_x2=1023;da_y2=511;off_x=off_y=0;set_mask=check_mask=0;gstat_extra=0;break;
    case 1:fn=0;break; case 2:gstat_extra&=~(1u<<24);break;
    case 3:disp_en=!(v&1);break; case 4:dma_dir=v&3;break;
    case 5:disp_x=a&0x3ff;disp_y=(a>>10)&0x1ff;ds_ok=0;break;
    case 6: break;                                      /* faixa horizontal: a largura exibida segue o modo (GP1 08) */
    case 7: dr_y1=a&0x3ff; dr_y2=(a>>10)&0x3ff; ds_ok=0; break;
    case 8:hres=(a&3)|((a&0x40)?4:0);vres=(a>>2)&1;vmode=(a>>3)&1;depth24=(a>>4)&1;interlace=(a>>5)&1;ds_ok=0;break;
    case 0x10:{int w=a&0xf;uint32_t r=0;if(w==2)r=(tw_mask_x|(tw_mask_y<<5)|(tw_off_x<<10)|(tw_off_y<<15));else if(w==3)r=da_x1|(da_y1<<10);else if(w==4)r=da_x2|(da_y2<<10);else if(w==5)r=(off_x&0x7ff)|((off_y&0x7ff)<<11);else if(w==7)r=2;gpuread=r;}break;
  }}
uint32_t gpu_stat(void){
  uint32_t s=(texpage&0x7ff)|((uint32_t)set_mask<<11)|((uint32_t)check_mask<<12)|((hres&3)<<17)|(((hres>>2)&1)<<16)|(vres<<19)|(vmode<<20)|(depth24<<21)|(interlace<<22)|((!disp_en)<<23)|gstat_extra
    |(1u<<26)|(1u<<27)|(1u<<28)|((uint32_t)dma_dir<<29)|(1u<<25)|((uint32_t)field<<31);
  return s;}
uint32_t gpu_read(void){
  if(xfer_mode==2){uint32_t v=0;for(int k=0;k<2;k++){v|=(uint32_t)*vp(xfer_x+xfer_cx,xfer_y+xfer_cy)<<(16*k);
      if(++xfer_cx>=xfer_w){xfer_cx=0;if(++xfer_cy>=xfer_h)xfer_mode=0;}}gpuread=v;}
  return gpuread; }
void gpu_dump_ppm(const char*path){
  int w,h,dx_,dy_,b_,e_; gpu_get_display(&dx_,&dy_,&w,&h,&b_,&e_);
  FILE*f=fopen(path,"wb");if(!f)return;fprintf(f,"P6\n%d %d\n255\n",w,h);
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){uint16_t p=*vp(disp_x+x,disp_y+y);
    uint8_t rgb[3]={(p&31)<<3,((p>>5)&31)<<3,((p>>10)&31)<<3};fwrite(rgb,1,3,f);}fclose(f);}
void gpu_dump_vram(const char*path){FILE*f=fopen(path,"wb");if(!f)return;fprintf(f,"P6\n1024 512\n255\n");
  for(int i=0;i<1024*512;i++){uint16_t p=vram[i];uint8_t rgb[3]={(p&31)<<3,((p>>5)&31)<<3,((p>>10)&31)<<3};fwrite(rgb,1,3,f);}fclose(f);}

void gpu_get_display(int*x,int*y,int*w,int*h,int*bpp24,int*enabled){
  int ww=(int[]){256,320,512,640}[hres&3]; if(hres&4)ww=368; *x=disp_x;*y=disp_y;*w=ww;
  /* altura = faixa vertical do display (GP1 07h), dobrada no modo entrelacado de 480 linhas. Jogos que desenham menos linhas
     (ex.: CTR usa 216) nao mostram mais o lixo da VRAM abaixo da imagem. Valores 240-244 viram 240 (a BIOS usa 239 linhas e nao mostra a 240a). */
  int hh=dr_y2-dr_y1, mul=vres?2:1; if(hh>=240&&hh<=244)hh=240; if(hh<32||hh>288)hh=240; hh*=mul; if(hh>512)hh=512;
  *h=hh;*bpp24=depth24;*enabled=disp_en; }
const uint16_t* gpu_vram_ptr(void){return vram;}
/* 1 se a imagem exibida pode ter mudado desde o ultimo gpu_frame_done() */
int gpu_frame_changed(void){
  if(dmg_hit)return 1;
  int x,y,w,h,b,e; gpu_get_display(&x,&y,&w,&h,&b,&e);
  if(snap[0]!=x||snap[1]!=y||snap[2]!=w||snap[3]!=h||snap[4]!=b||snap[5]!=e)return 1;
  if(xfer_mode==1&&e){ if(!ds_ok)ds_update(); int x1=xfer_x+xfer_w-1,y1=xfer_y+xfer_h-1; if(x1>1023||y1>511)return 1;
    if(ov_circ(xfer_x,x1,ds_x,ds_wx,1024)&&ov_circ(xfer_y,y1,ds_y,ds_hy,512))return 1; }
  return 0; }
void gpu_frame_done(void){ int x,y,w,h,b,e; gpu_get_display(&x,&y,&w,&h,&b,&e); snap[0]=x;snap[1]=y;snap[2]=w;snap[3]=h;snap[4]=b;snap[5]=e; dmg_hit=0; }
void gpu_frame_force(void){ dmg_hit=1; }
/* ---- resolucao interna ---- */
int gpu_scale2(void){ return hr_s2; }
int gpu_set_scale(int s2){                 /* s2 = 2*escala (2..18); 2 = nativo. Retorna -1 se faltou memoria (fica nativo) */
  if(s2<2)s2=2; if(s2>18)s2=18; if(s2==hr_s2)return 0;
  dmg_hit=1; hr_pool_stop(); free(hr); hr=NULL; hr_s2=2; HW=1024; HH=512; hr_prim=0;
  if(s2>2){ size_t n=(size_t)(512*s2)*(size_t)(256*s2); hr=(uint16_t*)calloc(n,2); if(!hr)return -1; HW=512*s2; HH=256*s2; hr_s2=s2; memset(hr_stale,1,sizeof hr_stale); hr_pool_start(hr_auto_threads()); }
  return 0; }
int gpu_set_threads(int n){ hr_threads_cfg=n<0?-1:n; if(hr_s2>2){ hr_flush(); hr_pool_start(hr_auto_threads()); } return 0; }
int gpu_get_threads(void){ return hr_nw; }
void gpu_hr_invalidate(void){ if(hr_s2>2)memset(hr_stale,1,sizeof hr_stale); }
/* garante o espelho atualizado sob a area exibida e devolve o buffer (largura/altura em pixels hr) */
/* converte o quadro exibido do espelho direto para RGBA nas threads do espelho. (x,y,w,h) = area nativa exibida; saida Ow x Oh a partir de (hx0,hy0)
   em pixels hr com passo step. Devolve 0, ou -1 se o espelho esta desligado. */
int gpu_hr_convert(int x,int y,int w,int h,uint32_t*out,int Ow,int Oh,int step,int hx0,int hy0){
  if(hr_s2<=2||Ow<=0||Oh<=0)return -1;
  lut_init(); hr_sync_rect(x,y,w+2,h+2);
  HCmd*q=hq_slot(); q->type=HC_CONV; HConv*C=&q->u.conv; C->out=out; C->Ow=Ow; C->Oh=Oh; C->step=step; C->hx0=hx0; C->hy0=hy0;
  if(hy0+(Oh-1)*step<HH){ q->y0=hy0; q->y1=hy0+(Oh-1)*step; } else { q->y0=0; q->y1=HH-1; }
  hq_publish(q); hr_flush(); return 0; }
const uint16_t* gpu_hr_display(int x,int y,int w,int h,int*hw,int*hh){ if(hr_s2<=2)return NULL; hr_sync_rect(x,y,w,h); hr_flush(); *hw=HW; *hh=HH; return hr; }

/* save state: VRAM + registradores + parser de comandos. O espelho em alta resolucao nao e salvo: e refeito (replicando a VRAM nativa) por ladrilhos "stale". */
void gpu_ss(SS*s){ ss_tag(s,"GPU_");
  ss_raw(s,vram,sizeof vram); SSV(s,gstat_extra); SSV(s,gpuread);
  SSV(s,disp_en); SSV(s,dma_dir); SSV(s,hres); SSV(s,vres); SSV(s,vmode); SSV(s,depth24); SSV(s,interlace); SSV(s,field); SSV(s,disp_x); SSV(s,disp_y); SSV(s,dr_y1); SSV(s,dr_y2);
  SSV(s,texpage); SSV(s,tw_mask_x); SSV(s,tw_mask_y); SSV(s,tw_off_x); SSV(s,tw_off_y); SSV(s,da_x1); SSV(s,da_y1); SSV(s,da_x2); SSV(s,da_y2); SSV(s,off_x); SSV(s,off_y); SSV(s,set_mask); SSV(s,check_mask);
  SSA(s,fifo); SSV(s,fn); SSV(s,fneed); SSV(s,polyline);
  SSV(s,xfer_w); SSV(s,xfer_h); SSV(s,xfer_x); SSV(s,xfer_y); SSV(s,xfer_cx); SSV(s,xfer_cy); SSV(s,xfer_mode);
  SSV(s,pl.gour); SSV(s,pl.semi); SSV(s,pl.nv); SSV(s,pl.want_color); SSV(s,pl.color); SSV(s,pl.prev.x); SSV(s,pl.prev.y); SSV(s,pl.prev.r); SSV(s,pl.prev.g); SSV(s,pl.prev.b); SSV(s,pl.prev.u); SSV(s,pl.prev.v);
  if(s->rd){   /* depois de carregar: espera as threads do espelho, marca todo o espelho para ser refeito da VRAM e forca a conversao do proximo quadro */
    hr_flush(); hr_prim=0; if(hr_s2>2)memset(hr_stale,1,sizeof hr_stale); dmg_hit=1; ds_ok=0; for(int i=0;i<6;i++)snap[i]=-1; } }
int gpu_dbg_state(char*o,int n){ return snprintf(o,n,"gpu: xfer_mode=%d fn=%d fneed=%d polyline=%d prims=%llu disp=%d,%d\n",xfer_mode,fn,fneed,polyline,(unsigned long long)gpu_prims,disp_x,disp_y); }
