/* Esticador de tempo do audio (WSOLA) para a velocidade de emulacao diferente de 100%: o som acompanha o jogo SEM mudar o tom.
   So cabecalho (funcoes static), sem alocacao: usado por spu.c e testado direto em tests/speed_test.c.

   Funcionamento: o audio de saida (44,1 kHz estéreo) e montado em "saltos" de TS_HS quadros. Cada salto emenda (crossfade) um trecho de TS_HS quadros da entrada,
   escolhido perto da posicao ideal (que avanca ratio*TS_HS por salto) no ponto em que a forma de onda mais se parece com a continuacao do trecho anterior
   (correlacao). ratio = quadros de entrada consumidos por quadro de saida (1 = normal, 2 = 200%, 0.5 = 50%). A entrada vem de uma fonte (TSrc). */
#ifndef AURON_TIMESTRETCH_H
#define AURON_TIMESTRETCH_H
#include <stdint.h>
#include <string.h>

#define TS_HS 512                 /* salto de saida (quadros) */
#define TS_D 256                  /* busca: +-TS_D quadros em volta da posicao ideal */
#define TS_BUF 8192               /* quadros de entrada retidos (>= TS_D*2 + TS_HS*2 + avanco maximo por salto) */
#define TS_RMIN 0.2               /* abaixo disto (ou acima de TS_RMAX) o chamador deve silenciar */
#define TS_RMAX 3.4

typedef struct { int (*avail)(void*); void (*pull)(void*,int16_t*,int); void*ctx; } TSrc;   /* avail: quadros prontos; pull: copia n quadros estereo */
typedef struct {
  int16_t buf[TS_BUF*2]; int len;          /* entrada retida (quadros) */
  double nom;                              /* posicao ideal do inicio do proximo trecho, em quadros dentro de buf */
  int16_t tail[TS_HS*2]; int started;      /* metade final do trecho anterior (a ser emendada com o proximo) */
  int16_t oq[TS_HS*2]; int oq_pos, oq_len; /* saida pronta e ainda nao entregue */
} TS;

static inline void ts_reset(TS*t){ t->len=0; t->nom=0; t->started=0; t->oq_pos=t->oq_len=0; }

static inline int ts_mono(const int16_t*b,int i){ return ((int)b[i*2]+(int)b[i*2+1])>>1; }

/* pontuacao do candidato c: correlacao com a cauda anterior, normalizada pela energia do candidato (passo 'st' nas amostras) */
static inline double ts_score(const TS*t,int c,int st,const int*tm){
  double dot=0,en=0; for(int i=0;i<TS_HS;i+=st){ int x=ts_mono(t->buf,c+i); dot+=(double)x*tm[i/st]; en+=(double)x*x; }
  return dot*(dot<0?-dot:dot)/(en+1.0); }   /* = dot/sqrt(en) com o sinal, elevado ao quadrado (mesma ordem, sem libm) */

/* produz um salto (TS_HS quadros) em oq. 0 = faltou entrada (nada mudou alem de ter lido o que havia) */
static inline int ts_hop(TS*t,double ratio,const TSrc*s){
  if(ratio<TS_RMIN)ratio=TS_RMIN; if(ratio>TS_RMAX)ratio=TS_RMAX;
  double nom=t->started?t->nom+ratio*TS_HS:0; int ic=(int)(nom+0.5);
  int need=(t->started?ic+TS_D:0)+2*TS_HS;                      /* ate onde precisamos ter entrada */
  if(need>TS_BUF)need=TS_BUF;
  while(t->len<need){ int a=s->avail(s->ctx); if(a<=0)return 0; int n=need-t->len; if(n>a)n=a; if(n>TS_BUF-t->len)n=TS_BUF-t->len; if(n<=0)break; s->pull(s->ctx,t->buf+t->len*2,n); t->len+=n; }
  if(t->len<need)return 0;
  int c=ic;
  if(t->started){
    int lo=ic-TS_D, hi=ic+TS_D; if(lo<0)lo=0; if(hi+2*TS_HS>t->len)hi=t->len-2*TS_HS; if(hi<lo)hi=lo;
    int tm[TS_HS/2]; for(int i=0;i<TS_HS;i+=2)tm[i/2]=ts_mono(t->tail,i);
    double best=-1e300; c=ic<lo?lo:(ic>hi?hi:ic);
    for(int k=lo;k<=hi;k+=2){ double sc=ts_score(t,k,2,tm); if(sc>best){best=sc;c=k;} }        /* busca grossa */
    int c0=c; for(int k=c0-1;k<=c0+1;k++){ if(k<lo||k>hi||k==c0)continue; double sc=ts_score(t,k,2,tm); if(sc>best){best=sc;c=k;} }   /* refino */
  }
  if(t->started){ for(int i=0;i<TS_HS;i++){ int a=i, b=TS_HS-1-i; /* fade-out da cauda + fade-in do inicio novo (soma = 1) */
      for(int ch=0;ch<2;ch++){ int v=(t->tail[i*2+ch]*b+t->buf[(c+i)*2+ch]*a)/(TS_HS-1); if(v>32767)v=32767; if(v<-32768)v=-32768; t->oq[i*2+ch]=(int16_t)v; } } }
  else memcpy(t->oq,t->buf+c*2,sizeof t->oq);
  memcpy(t->tail,t->buf+(c+TS_HS)*2,sizeof t->tail);
  t->oq_pos=0; t->oq_len=TS_HS; t->started=1; t->nom=nom;
  /* descarta o que ja nao sera mais usado */
  int drop=(int)(t->nom+ratio*TS_HS)-TS_D-4; if(drop>t->len)drop=t->len;
  if(drop>0){ memmove(t->buf,t->buf+drop*2,(size_t)(t->len-drop)*4); t->len-=drop; t->nom-=drop; }
  return 1; }

/* entrega 'frames' quadros de saida; devolve quantos conseguiu (menos que frames = faltou entrada: o chamador completa com silencio e chama ts_reset) */
static inline int ts_read(TS*t,int16_t*out,int frames,double ratio,const TSrc*s){
  int done=0;
  while(done<frames){
    if(t->oq_pos>=t->oq_len){ if(!ts_hop(t,ratio,s))break; }
    int n=t->oq_len-t->oq_pos; if(n>frames-done)n=frames-done;
    memcpy(out+done*2,t->oq+t->oq_pos*2,(size_t)n*4); t->oq_pos+=n; done+=n; }
  return done; }
#endif
