#if defined(__GNUC__)&&!defined(__clang__)
#pragma GCC diagnostic ignored "-Wpsabi"
#endif
/* gpu_hr.inc -- renderizador do ESPELHO em alta resolucao (incluido por gpu.c, depois das definicoes de V/TS/TC/HP/hr).
   O que ha aqui:
     1. spans vetoriais: 8 pixels por iteracao com vetores GCC/Clang (viram NEON no ARM64 e SSE/AVX no x86), um laco gerado por
        combinacao (gouraud, textura, raw, dither, profundidade do CLUT, precisa-ler-fundo) => sem testes de flag por pixel;
     2. executores de retangulo e linha do espelho;
     3. fila de comandos + threads: cada primitiva do espelho e executada por faixas horizontais de HSH linhas, intercaladas
        entre as threads. A VRAM nativa continua sendo desenhada na thread de emulacao, exatamente como antes.
   O resultado e IDENTICO com 0 ou N threads (cada pixel e escrito por uma unica thread, na ordem dos comandos).
   Hazard de textura: as threads leem texturas/CLUTs da VRAM nativa; antes de qualquer escrita nativa que toque um ladrilho 16x16
   lido por comandos ainda na fila, a fila e esvaziada (hz_check). */
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <unistd.h>

typedef int32_t  v8i __attribute__((vector_size(32)));
typedef uint32_t v8u __attribute__((vector_size(32)));
typedef uint16_t v8h __attribute__((vector_size(16)));
static inline v8i vs(int32_t x){ return (v8i){x,x,x,x,x,x,x,x}; }
static inline v8u vsu(uint32_t x){ return (v8u){x,x,x,x,x,x,x,x}; }
static inline v8i vclamp(v8i v){ v&=~(v>>31); v8i hi=v>vs(255); return (v&~hi)|(vs(255)&hi); }
static inline v8i vmin31(v8i v){ v8i hi=v>vs(31); return (v&~hi)|(vs(31)&hi); }
static inline v8i vmax0(v8i v){ return v&~(v>>31); }

/* ---------- 1. spans ---------- */
#define HR_UVBIAS 8                              /* +8*2^-22 de texel: absorve o erro do passo truncado dentro de um grupo de 8 pixels (valores exatamente inteiros caem no inteiro certo) */
typedef struct{ uint32_t c0[5], ci[5]; int64_t u64,v64,su,sv; }SpanIn;   /* r,g,b: inicio e passo (ponto fixo, 22 bits fracionarios). u,v: valor exato 32.32 no pixel 0 e passo, reancorados a cada 8 pixels */
typedef void (*SpanFn)(const TS*,uint16_t*,int,const SpanIn*,const int32_t*);
static inline __attribute__((always_inline)) uint16_t fetch_t(const TC*t,int u,int v,const int DEP){
  u=((u&t->uA)|t->uO)&255; v=((v&t->vA)|t->vO)&255;
  const uint16_t*row=&vram[((t->by+v)&511)*1024];
  if(DEP==0){ uint16_t w=row[(t->bx+(u>>2))&1023]; return t->cl[(t->clx+((w>>((u&3)*4))&15))&1023]; }
  if(DEP==1){ uint16_t w=row[(t->bx+(u>>1))&1023]; return t->cl[(t->clx+((w>>((u&1)*8))&255))&1023]; }
  return row[(t->bx+u)&1023]; }
static inline __attribute__((always_inline)) void span_impl(const TS*S,uint16_t*dst,int n,const SpanIn*in,const int32_t*dth,
    const int G,const int T,const int RAW,const int DITH,const int DEP,const int BG){
  const v8u lane={0,1,2,3,4,5,6,7};
  v8u R=vsu(in->c0[0])+lane*vsu(in->ci[0]), Gc=vsu(in->c0[1])+lane*vsu(in->ci[1]), B=vsu(in->c0[2])+lane*vsu(in->ci[2]);
  const v8u lu=lane*vsu(in->ci[3]), lv=lane*vsu(in->ci[4]);
  const v8u sR=vsu(in->ci[0]*8u), sG=vsu(in->ci[1]*8u), sB=vsu(in->ci[2]*8u);
  v8i dv=vs(0); if(DITH)memcpy(&dv,dth,32);
  const v8i vsetm=vs(S->setm), cr=vs(S->a.r), cg=vs(S->a.g), cb=vs(S->a.b);
  const int semi=S->semi, chk=S->chk, mode=S->mode;
  const TC tcl=S->tc;                 /* copia local: os campos ficam em registradores em vez de serem relidos a cada texel */
  for(int i=0;i<n;i+=8){
    const int m=n-i;
    v8i r,g,b,t=vs(0); int anyz=0;
    if(G){ r=vclamp((v8i)R>>22); g=vclamp((v8i)Gc>>22); b=vclamp((v8i)B>>22); R+=sR; Gc+=sG; B+=sB; } else { r=cr; g=cg; b=cb; }
    if(T){
      const uint32_t ub=(uint32_t)(((in->u64+in->su*i)>>10)+HR_UVBIAS), vb=(uint32_t)(((in->v64+in->sv*i)>>10)+HR_UVBIAS);
      v8i u=vclamp((v8i)(vsu(ub)+lu)>>22), vv=vclamp((v8i)(vsu(vb)+lv)>>22);
      int32_t ua[8],va[8]; memcpy(ua,&u,32); memcpy(va,&vv,32);
      uint16_t tx[8];
      for(int k=0;k<8;k++){ tx[k]=fetch_t(&tcl,ua[k],va[k],DEP); anyz|=(tx[k]==0); }
      v8h th; memcpy(&th,tx,16); t=__builtin_convertvector(th,v8i);
      v8i tr=(t&31)<<3, tg=((t>>5)&31)<<3, tb=((t>>10)&31)<<3;
      if(RAW){ r=tr; g=tg; b=tb; } else { r=(tr*r)>>7; g=(tg*g)>>7; b=(tb*b)>>7; }
    }
    if(DITH){ r+=dv; g+=dv; b+=dv; }
    v8i bgv=vs(0), keep=vs(0);
    if(BG||(T&&anyz)){ v8h bh; if(m>=8)memcpy(&bh,dst+i,16); else { uint16_t tmp[8]={0,0,0,0,0,0,0,0}; memcpy(tmp,dst+i,(size_t)m*2); memcpy(&bh,tmp,16); } bgv=__builtin_convertvector(bh,v8i); }
    v8i r5,g5,b5; if((T&&!RAW)||DITH){ r5=vclamp(r)>>3; g5=vclamp(g)>>3; b5=vclamp(b)>>3; } else { r5=r>>3; g5=g>>3; b5=b>>3; }        /* satura em 0..255 e passa a 5 bits ANTES de misturar (hardware) */
    if(BG){
      if(semi){
        v8i sel=T?-((t>>15)&vs(1)):vs(-1);
        v8i br=bgv&31, bgg=(bgv>>5)&31, bb=(bgv>>10)&31, nr,ng,nb;
        switch(mode){
          case 0: nr=(br+r5)>>1; ng=(bgg+g5)>>1; nb=(bb+b5)>>1; break;
          case 1: nr=vmin31(br+r5); ng=vmin31(bgg+g5); nb=vmin31(bb+b5); break;
          case 2: nr=vmax0(br-r5); ng=vmax0(bgg-g5); nb=vmax0(bb-b5); break;
          default: nr=vmin31(br+(r5>>2)); ng=vmin31(bgg+(g5>>2)); nb=vmin31(bb+(b5>>2)); }
        r5=(nr&sel)|(r5&~sel); g5=(ng&sel)|(g5&~sel); b5=(nb&sel)|(b5&~sel);
      }
      if(chk)keep|=((bgv&vs(0x8000))!=vs(0));
    }
    if(T&&anyz)keep|=(t==vs(0));
    v8i px=r5|(g5<<5)|(b5<<10)|vsetm;
    if(BG||(T&&anyz))px=(px&~keep)|(bgv&keep);
    v8h oh=__builtin_convertvector(px,v8h);
    if(m>=8)memcpy(dst+i,&oh,16); else memcpy(dst+i,&oh,(size_t)m*2);
  } }
#define DEFSPAN(G,T,RAW,D,DEP,BG) static void sp_##G##T##RAW##D##DEP##BG(const TS*S,uint16_t*dst,int n,const SpanIn*in,const int32_t*dth){ span_impl(S,dst,n,in,dth,G,T,RAW,D,DEP,BG); }
#define SPIT(G,T,RAW,D,DEP,BG) hr_spans[G][T][RAW][D][DEP][BG]=sp_##G##T##RAW##D##DEP##BG;
#define FOR_NT(M) M(0,0,0,0,0,0) M(0,0,0,0,0,1) M(0,0,0,1,0,0) M(0,0,0,1,0,1) M(1,0,0,0,0,0) M(1,0,0,0,0,1) M(1,0,0,1,0,0) M(1,0,0,1,0,1)
#define FOR_T_DEP(M,G,R,D,P) M(G,1,R,D,P,0) M(G,1,R,D,P,1)
#define FOR_T_D(M,G,R,D) FOR_T_DEP(M,G,R,D,0) FOR_T_DEP(M,G,R,D,1) FOR_T_DEP(M,G,R,D,2)
#define FOR_T_R(M,G,R) FOR_T_D(M,G,R,0) FOR_T_D(M,G,R,1)
#define FOR_T_G(M,G) FOR_T_R(M,G,0) FOR_T_R(M,G,1)
#define FOR_ALL(M) FOR_NT(M) FOR_T_G(M,0) FOR_T_G(M,1)
FOR_ALL(DEFSPAN)
static SpanFn hr_spans[2][2][2][2][3][2]; static int hr_spans_ok=0;
static void hr_spans_init(void){ if(hr_spans_ok)return; FOR_ALL(SPIT) hr_spans_ok=1; }

#define HSH 16                                   /* altura (linhas hr) de uma faixa; faixas sao distribuidas em rodizio entre as threads */
#define HR_BIAS (1<<10)                          /* cores: +2^-12 de nivel (o desvio acumulado do passo truncado e invisivel) */
static void hr_tri_exec(const TS*S,int ya,int yb){
  int y0=S->miny>ya?S->miny:ya, y1=S->maxy<yb?S->maxy:yb; if(y0>y1)return;
  const int minx=S->minx,maxx=S->maxx,area=S->area,d0x=S->d0x,d0y=S->d0y,d1x=S->d1x,d1y=S->d1y,s2=S->d2x;
  SpanFn fn=NULL;
  if(!S->flat_fast){ int T=S->T, dep=S->tc.depth>2?2:S->tc.depth; fn=hr_spans[S->G][T][T?S->RAW:0][S->DITH][T?dep:0][(S->semi||S->chk)?1:0]; if(!fn)return; }
  SpanIn in; memset(&in,0,sizeof in);
  if(S->G){ in.ci[0]=(uint32_t)(S->grx>>10); in.ci[1]=(uint32_t)(S->ggx>>10); in.ci[2]=(uint32_t)(S->gbx>>10); }
  if(S->T){ in.ci[3]=(uint32_t)(S->gux>>10); in.ci[4]=(uint32_t)(S->gvx>>10); }
  for(int y=y0;y<=y1;y++){
    const int dy=y-S->miny, e0=S->w0+d0y*dy, e1=S->w1+d1y*dy;
    int v0=e0-S->ex0, v1=e1-S->ex1, v2=(area-e0-e1)-S->ex2;
    int tlo=0,thi=maxx-minx;
    if(d0x>0){int t=cdiv_pos(-v0,d0x);if(t>tlo)tlo=t;} else if(d0x<0){int t=fdiv_pos(v0,-d0x);if(t<thi)thi=t;} else if(v0<0)continue;
    if(d1x>0){int t=cdiv_pos(-v1,d1x);if(t>tlo)tlo=t;} else if(d1x<0){int t=fdiv_pos(v1,-d1x);if(t<thi)thi=t;} else if(v1<0)continue;
    if(s2>0){int t=cdiv_pos(-v2,s2);if(t>tlo)tlo=t;} else if(s2<0){int t=fdiv_pos(v2,-s2);if(t<thi)thi=t;} else if(v2<0)continue;
    if(tlo>thi)continue;
    uint16_t*row=&S->buf[(size_t)y*S->stride]+minx+tlo; const int n=thi-tlo+1;
    if(S->flat_fast){ const uint16_t px=S->flatpx; for(int i=0;i<n;i++)row[i]=px; continue; }
    if(S->G){ in.c0[0]=(uint32_t)(((S->gr0+S->gry*dy+S->grx*tlo)>>10)+HR_BIAS); in.c0[1]=(uint32_t)(((S->gg0+S->ggy*dy+S->ggx*tlo)>>10)+HR_BIAS); in.c0[2]=(uint32_t)(((S->gb0+S->gby*dy+S->gbx*tlo)>>10)+HR_BIAS); }
    if(S->T){ in.u64=S->gu0+S->guy*dy+S->gux*tlo; in.v64=S->gv0+S->gvy*dy+S->gvx*tlo; in.su=S->gux; in.sv=S->gvx; }
    int32_t dth[8]; if(S->DITH){ const int*dr=dith[y&3]; for(int k=0;k<8;k++)dth[k]=dr[(minx+tlo+k)&3]; }
    fn(S,row,n,&in,dth);
  } }

/* ---------- 2. retangulo e linha ---------- */
typedef struct{ int x,y,w,h,r,g,b,u0,v0; Fl f; int flipx,flipy,mode,chk; uint16_t setm; int cx1,cy1,cx2,cy2; TC tc; }HRect;
typedef struct{ V a,b; Fl f; int dax1,day1,dax2,day2,mode,chk; uint16_t setm; }HLine;
typedef struct{ uint16_t px; uint8_t r,g,b,fl; }NatPx;       /* fl: 1 = texel transparente, 2 = pixel semitransparente */
static void hr_rect_exec(const HRect*R,int ya,int yb){
  const Fl f=R->f; const int s2=hr_s2;
  int xa=HP(R->x), xb=HP(R->x+R->w)-1, Ya=HP(R->y), Yb=HP(R->y+R->h)-1;
  if(xa<R->cx1)xa=R->cx1; if(xb>R->cx2)xb=R->cx2; if(Ya<R->cy1)Ya=R->cy1; if(Yb>R->cy2)Yb=R->cy2; if(Ya<ya)Ya=ya; if(Yb>yb)Yb=yb;
  if(xa>xb||Ya>Yb)return;
  if(!f.textured&&!f.semi&&!R->chk){ const uint16_t px=((R->r>>3)&31)|(((R->g>>3)&31)<<5)|(((R->b>>3)&31)<<10)|R->setm;
    for(int Y=Ya;Y<=Yb;Y++){ uint16_t*row=&hr[(size_t)Y*HW]; for(int X=xa;X<=xb;X++)row[X]=px; } return; }
  const int nw=xb-xa+1; uint16_t cm[9216+64]; if(nw>(int)(sizeof cm/sizeof cm[0]))return;
  for(int X=xa;X<=xb;X++)cm[X-xa]=(uint16_t)((2*X+1)/s2-R->x);      /* coluna hr -> deslocamento nativo (inverso exato de HP) */
  NatPx nat[1024+8]; int last_py=-1; const int ilo=cm[0];
  const uint16_t cpx=((R->r>>3)&31)|(((R->g>>3)&31)<<5)|(((R->b>>3)&31)<<10)|R->setm;
  for(int Y=Ya;Y<=Yb;Y++){
    const int py=(2*Y+1)/s2, j=py-R->y, v=R->flipy?R->v0-j:R->v0+j; uint16_t*row=&hr[(size_t)Y*HW];
    if(f.textured){
      if(py!=last_py){ last_py=py; const int ihi=cm[nw-1];
        for(int i=ilo;i<=ihi;i++){ int u=R->flipx?R->u0-i:R->u0+i; uint16_t tx=tc_fetch(&R->tc,u,v); NatPx*q=&nat[i];
          if(tx==0){ q->fl=1; q->px=0; continue; }
          int tr=(tx&31)<<3,tg=((tx>>5)&31)<<3,tb=((tx>>10)&31)<<3, rr,gg,bb;
          if(f.raw){rr=tr;gg=tg;bb=tb;}else{rr=(tr*R->r)>>7;gg=(tg*R->g)>>7;bb=(tb*R->b)>>7; if(rr>255)rr=255; if(gg>255)gg=255; if(bb>255)bb=255;}
          q->r=(uint8_t)rr; q->g=(uint8_t)gg; q->b=(uint8_t)bb; q->fl=(f.semi&&(tx>>15))?2:0; q->px=(uint16_t)(((rr>>3)&31)|(((gg>>3)&31)<<5)|(((bb>>3)&31)<<10)|R->setm); } }
      if(!f.semi&&!R->chk){ for(int X=xa;X<=xb;X++){ const NatPx*q=&nat[cm[X-xa]]; if(!(q->fl&1))row[X]=q->px; } }
      else for(int X=xa;X<=xb;X++){ const NatPx*q=&nat[cm[X-xa]]; if(q->fl&1)continue; plot(&row[X],q->r,q->g,q->b,(q->fl&2)!=0,R->mode,R->chk,R->setm); }
    } else { for(int X=xa;X<=xb;X++)plot(&row[X],R->r,R->g,R->b,f.semi,R->mode,R->chk,R->setm); (void)cpx; } } }
static void hr_line_exec(const HLine*L,int ya,int yb){
  const V a=L->a,b=L->b; const Fl f=L->f; const int n=line_len(a,b);
  for(int i=0;i<=n;i++){ int x,y; line_pt(a,b,n,i,&x,&y);
    if(x<L->dax1||x>L->dax2||y<L->day1||y>L->day2)continue;
    int Y0=HP(y),Y1=HP(y+1); if(Y1-1<ya||Y0>yb)continue;
    int r=a.r,g=a.g,bl=a.b; if(f.gouraud&&n){r=a.r+(b.r-a.r)*i/n;g=a.g+(b.g-a.g)*i/n;bl=a.b+(b.b-a.b)*i/n;}
    if(f.dither){int d=dith[y&3][x&3];r+=d;g+=d;bl+=d;}
    for(int Y=Y0<ya?ya:Y0;Y<Y1&&Y<=yb;Y++)for(int X=HP(x);X<HP(x+1);X++)plot(&hr[(size_t)Y*HW+X],r,g,bl,f.semi,L->mode,L->chk,L->setm); } }

/* ---------- 3. fila de comandos + threads ---------- */
/* A tela hr e dividida em faixas de HSH linhas. Cada faixa tem um cursor (proximo comando a aplicar) e uma trava: QUALQUER thread pode pegar
   uma faixa livre e aplicar, em ordem, todos os comandos publicados que a tocam. Como so um executor por vez mexe numa faixa e a ordem dos
   comandos e mantida, o resultado e identico ao serial -- mas a carga se balanceia sozinha (nucleos rapidos/lentos do big.LITTLE, thread
   desagendada pelo sistema, etc.). A thread de emulacao tambem ajuda enquanto espera em hr_flush. */
enum{ HC_TRI=1, HC_RECT, HC_LINE, HC_CONV, HC_FILL };
/* preenchimento (GP0 02h) na fila: ordenado com os desenhos anteriores sem esvaziar a fila (antes: cada Clear de quadro parava a emulacao ate as threads terminarem) */
typedef struct{ int xa,xb; uint16_t p; }HFill;
/* conversao do quadro exibido (espelho RGB555 -> RGBA8888) feita pelas mesmas faixas/threads: cada faixa converte as linhas de saida cujo
   pixel de origem cai nela, logo depois de aplicar os desenhos anteriores, sem esvaziar a fila antes e sem uma passada serial no fim */
typedef struct{ uint32_t*out; int Ow,Oh,step,hx0,hy0; }HConv;
typedef struct{ int type,y0,y1; union{ TS tri; HRect rect; HLine line; HConv conv; HFill fill; }u; }HCmd;
#define HQN 2048                                 /* potencia de 2 */
#define HR_MAXW 8
#define HR_MAXS 320                              /* faixas: 4608 linhas (maior escala) / HSH = 288 */
static HCmd*hq=NULL; static HCmd hq_inl;
static atomic_uint hq_head;
static atomic_uint st_cur[HR_MAXS]; static atomic_int st_lock[HR_MAXS]; static int hr_nst=0;
static atomic_int hq_stop, hq_sleep;
static pthread_t hq_th[HR_MAXW]; static int hr_nw=0; static unsigned hq_flushed=0, hq_mincache=0;
static pthread_mutex_t hq_mu=PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t hq_cv=PTHREAD_COND_INITIALIZER;
static int hr_threads_cfg=-1;                    /* -1 = automatico */

static void hr_conv_row(const HConv*C,int j){
  const uint16_t*row=hr+(size_t)((C->hy0+j*C->step)%HH)*HW; uint32_t*o=C->out+(size_t)j*C->Ow; const int Ow=C->Ow,step=C->step,hx0=C->hx0;
  if(hx0+(Ow-1)*step<HW){ const uint16_t*p=row+hx0; if(step==1){ conv15(o,p,Ow); } else for(int i=0;i<Ow;i++)o[i]=lut15[p[i*step]&0x7fff]; }
  else for(int i=0;i<Ow;i++)o[i]=lut15[row[(hx0+i*step)%HW]&0x7fff]; }
static void hr_conv_exec(const HConv*C,int ya,int yb){
  if(C->hy0+(C->Oh-1)*C->step<HH){      /* sem wrap vertical: so as linhas de saida cuja origem cai em [ya,yb] */
    int jlo=ya<=C->hy0?0:(ya-C->hy0+C->step-1)/C->step, jhi=(yb-C->hy0)/C->step; if(yb<C->hy0)return; if(jhi>C->Oh-1)jhi=C->Oh-1;
    for(int j=jlo;j<=jhi;j++)hr_conv_row(C,j); }
  else for(int j=0;j<C->Oh;j++){ int sr=(C->hy0+j*C->step)%HH; if(sr>=ya&&sr<=yb)hr_conv_row(C,j); } }
static void hr_fill_exec(const HCmd*c,int ya,int yb){ int y0=c->y0>ya?c->y0:ya, y1=c->y1<yb?c->y1:yb; const HFill*F=&c->u.fill;
  for(int Y=y0;Y<=y1;Y++){ uint16_t*row=&hr[(size_t)Y*HW]; for(int X=F->xa;X<F->xb;X++)row[X]=F->p; } }
static void hr_cmd_run(const HCmd*c,int ya,int yb){
  switch(c->type){ case HC_FILL: hr_fill_exec(c,ya,yb); break; case HC_CONV: hr_conv_exec(&c->u.conv,ya,yb); break; case HC_TRI: hr_tri_exec(&c->u.tri,ya,yb); break; case HC_RECT: hr_rect_exec(&c->u.rect,ya,yb); break; case HC_LINE: hr_line_exec(&c->u.line,ya,yb); break; } }
static inline void cpu_relax(void){
#if defined(__aarch64__)||defined(__arm__)
  __asm__ __volatile__("yield");
#elif defined(__x86_64__)||defined(__i386__)
  __asm__ __volatile__("pause");
#endif
}
/* aplica na faixa s tudo o que foi publicado e ainda nao foi aplicado a ela; devolve 1 se executou algum comando, 0 se a faixa estava ocupada/em dia */
static int hr_try_stripe(int s){
  if(atomic_exchange_explicit(&st_lock[s],1,memory_order_acquire))return 0;
  const int ya=s*HSH, yb=ya+HSH-1; unsigned c=atomic_load_explicit(&st_cur[s],memory_order_relaxed); int did=0;
  for(;;){
    unsigned h=atomic_load_explicit(&hq_head,memory_order_acquire); if(c==h)break;
    for(;c!=h;c++){ const HCmd*k=&hq[c&(HQN-1)]; if(k->y1>=ya&&k->y0<=yb){ hr_cmd_run(k,ya,yb); did=1; } }
    atomic_store_explicit(&st_cur[s],c,memory_order_release); }     /* so avanca o cursor depois de aplicar: o slot nao e reaproveitado antes */
  atomic_store_explicit(&st_lock[s],0,memory_order_release);
  return did; }
static void*hr_worker(void*arg){
  const int id=(int)(intptr_t)arg; unsigned wait=0;
  for(;;){
    unsigned h=atomic_load(&hq_head); int pending=0, did=0;
    for(int k=0;k<hr_nst;k++){ int s=(k+id*hr_nst/hr_nw)%hr_nst;            /* cada thread comeca em um ponto diferente: menos disputa */
      if(atomic_load_explicit(&st_cur[s],memory_order_acquire)!=h){ pending=1; if(hr_try_stripe(s))did=1; } }
    if(did){ wait=0; continue; }
    if(atomic_load(&hq_stop))break;
    if(pending){ if(++wait>64){ sched_yield(); } else cpu_relax(); continue; }      /* o que falta esta com outra thread: nao queima CPU se ela foi desagendada */
    wait=0;                                  /* o que falta esta nas maos de outra thread */
    for(int spin=0;spin<4000&&atomic_load(&hq_head)==h&&!atomic_load(&hq_stop);spin++)cpu_relax();
    if(atomic_load(&hq_head)==h&&!atomic_load(&hq_stop)){
      pthread_mutex_lock(&hq_mu); atomic_fetch_add(&hq_sleep,1);
      while(atomic_load(&hq_head)==h&&!atomic_load(&hq_stop))pthread_cond_wait(&hq_cv,&hq_mu);
      atomic_fetch_sub(&hq_sleep,1); pthread_mutex_unlock(&hq_mu); } }
  return NULL; }

/* hazard de textura: ladrilhos 16x16 (da VRAM nativa) lidos por comandos que ainda estao na fila */
static uint8_t hz_pend[64*32]; static int hz_cnt=0; static uint64_t hz_lastkey=~0ull;
static void hr_flush(void){
  if(!hr_nw)return;
  unsigned h=atomic_load(&hq_head);
  if(h!=hq_flushed){
    for(unsigned spins=0;;spins++){ int pend=0;
      for(int s=0;s<hr_nst;s++) if(atomic_load_explicit(&st_cur[s],memory_order_acquire)!=h){ pend=1; hr_try_stripe(s); }   /* ajuda em vez de so esperar */
      if(!pend)break;
      if(spins>200)sched_yield(); if(spins>5000)usleep(20); }
    hq_flushed=h; }
  if(hz_cnt){ memset(hz_pend,0,sizeof hz_pend); hz_cnt=0; }
  hz_lastkey=~0ull; }
static void hz_mark_tex(const TC*t){
  if(!hr_nw)return;
  int row=(int)((t->cl-vram)>>10);
  uint64_t key=(uint64_t)t->bx|((uint64_t)t->by<<10)|((uint64_t)t->depth<<19)|((uint64_t)t->clx<<21)|((uint64_t)row<<31);
  if(key==hz_lastkey)return; hz_lastkey=key;
  int ncol=t->depth==0?4:t->depth==1?8:16, tx0=t->bx>>4, ty0=t->by>>4;
  for(int j=0;j<16;j++)for(int i=0;i<ncol;i++)hz_pend[(((ty0+j)&31)<<6)|((tx0+i)&63)]=1;
  if(t->depth<2){ int ncl=t->depth==0?1:16, ty=(row>>4)&31, cx0=t->clx>>4; for(int i=0;i<ncl;i++)hz_pend[(ty<<6)|((cx0+i)&63)]=1; }
  hz_cnt=1; }
static void hz_check(int x0,int y0,int x1,int y1){        /* retangulo nativo (inclusivo) que sera ESCRITO na VRAM */
  if(!hz_cnt)return;
  if(x0<0||y0<0||x1>1023||y1>511){ hr_flush(); return; }
  for(int ty=y0>>4;ty<=(y1>>4);ty++)for(int tx=x0>>4;tx<=(x1>>4);tx++)if(hz_pend[(ty<<6)|tx]){ hr_flush(); return; } }

static HCmd* hq_slot(void){                      /* reserva um comando (espera haver espaco). Sem threads: slot unico, executado na hora */
  if(!hr_nw)return &hq_inl;
  for(unsigned spins=0;;spins++){
    unsigned h=atomic_load(&hq_head);
    if(h-hq_mincache<HQN-1)return &hq[h&(HQN-1)];
    unsigned lag=0; for(int s=0;s<hr_nst;s++){ unsigned c=atomic_load_explicit(&st_cur[s],memory_order_acquire); if(h-c>lag)lag=h-c; }   /* fila cheia: recalcula o cursor mais atrasado */
    hq_mincache=h-lag; if(lag<HQN-1)return &hq[h&(HQN-1)];
    for(int s=0;s<hr_nst;s++) if(atomic_load_explicit(&st_cur[s],memory_order_acquire)!=h) hr_try_stripe(s);                  /* e ajuda a esvaziar */
    if(spins>200)sched_yield(); if(spins>5000)usleep(20); } }
static void hq_publish(HCmd*c){
  if(!hr_nw){ hr_cmd_run(c,c->y0,c->y1); return; }
  atomic_fetch_add(&hq_head,1);
  if(atomic_load(&hq_sleep)>0){ pthread_mutex_lock(&hq_mu); pthread_cond_broadcast(&hq_cv); pthread_mutex_unlock(&hq_mu); } }

static void hr_pool_stop(void){
  if(!hr_nw)return;
  hr_flush();
  atomic_store(&hq_stop,1); pthread_mutex_lock(&hq_mu); pthread_cond_broadcast(&hq_cv); pthread_mutex_unlock(&hq_mu);
  for(int w=0;w<hr_nw;w++)pthread_join(hq_th[w],NULL);
  free(hq); hq=NULL; hr_nw=0; }
static void hr_pool_start(int n){
  hr_pool_stop(); hr_spans_init();
  if(n<=0)return; if(n>HR_MAXW)n=HR_MAXW;
  hq=(HCmd*)calloc(HQN,sizeof(HCmd)); if(!hq)return;
  hr_nst=(HH+HSH-1)/HSH; if(hr_nst>HR_MAXS)hr_nst=HR_MAXS; for(int s=0;s<HR_MAXS;s++){ atomic_store(&st_cur[s],0); atomic_store(&st_lock[s],0); }
  atomic_store(&hq_head,0); atomic_store(&hq_stop,0); atomic_store(&hq_sleep,0); hq_flushed=0; hq_mincache=0; hz_cnt=0; hz_lastkey=~0ull; memset(hz_pend,0,sizeof hz_pend);
  int ok=0; hr_nw=n;                              /* hr_nw ja vale n: o rodizio de faixas depende dele */
  for(int w=0;w<n;w++){ if(pthread_create(&hq_th[w],NULL,hr_worker,(void*)(intptr_t)w)!=0)break; ok++; }
  if(ok<n){                                       /* nao conseguiu criar todas: desfaz e roda sem threads (sempre correto) */
    atomic_store(&hq_stop,1); pthread_mutex_lock(&hq_mu); pthread_cond_broadcast(&hq_cv); pthread_mutex_unlock(&hq_mu);
    for(int w=0;w<ok;w++)pthread_join(hq_th[w],NULL);
    free(hq); hq=NULL; hr_nw=0; } }
static int hr_auto_threads(void){
  const char*e=getenv("PS1_HR_THREADS"); if(e)return atoi(e);
  if(hr_threads_cfg>=0)return hr_threads_cfg;
  long n=sysconf(_SC_NPROCESSORS_ONLN); int t=(int)n-2;     /* deixa um nucleo para a emulacao e outro para audio/interface */
  return t<0?0:t>4?4:t; }
