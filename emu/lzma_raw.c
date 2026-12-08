/* Decodificador LZMA1 "raw" (sem cabecalho) - implementacao compacta, dominio proprio */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef uint16_t P;
typedef struct{const uint8_t*in,*end;uint32_t range,code;int err;}RC;
static uint32_t rc_byte(RC*r){ if(r->in<r->end)return *r->in++; r->err=1; return 0; }
static void rc_norm(RC*r){ if(r->range<(1u<<24)){r->range<<=8;r->code=(r->code<<8)|rc_byte(r);} }
static int bit(RC*r,P*p){ uint32_t b=(r->range>>11)*(*p); int v;
  if(r->code<b){r->range=b;*p+=(2048-*p)>>5;v=0;} else {r->range-=b;r->code-=b;*p-=*p>>5;v=1;}
  rc_norm(r); return v; }
static uint32_t tree(RC*r,P*p,int n){ uint32_t m=1; for(int i=0;i<n;i++)m=(m<<1)|bit(r,p+m); return m-(1u<<n); }
static uint32_t rtree(RC*r,P*p,int n){ uint32_t m=1,s=0; for(int i=0;i<n;i++){int b=bit(r,p+m);m=(m<<1)|b;s|=(uint32_t)b<<i;} return s; }
static uint32_t direct(RC*r,int n){ uint32_t res=0; while(n--){ r->range>>=1; r->code-=r->range; uint32_t t=0-(r->code>>31); r->code+=r->range&t; rc_norm(r); res=(res<<1)+t+1; } return res; }
typedef struct{P choice,choice2,low[16][8],mid[16][8],high[256];}LenD;
static void lend_init(LenD*l){ P*p=(P*)l; for(size_t i=0;i<sizeof(LenD)/sizeof(P);i++)p[i]=1024; }
static uint32_t lend(RC*r,LenD*l,int ps){ if(!bit(r,&l->choice))return tree(r,l->low[ps],3); if(!bit(r,&l->choice2))return 8+tree(r,l->mid[ps],3); return 16+tree(r,l->high,8); }
/* retorna numero de bytes produzidos (ate outsz), -1 em erro */
long lzma_raw_decode(const uint8_t*in,size_t insz,uint8_t*out,size_t outsz,int lc,int lp,int pb){
  RC r={in,in+insz,0xFFFFFFFFu,0,0}; if(insz<5)return -1; r.in++; /* primeiro byte = 0 */
  r.code=0; for(int i=0;i<4;i++)r.code=(r.code<<8)|rc_byte(&r);
  size_t nlit=0x300u<<(lc+lp); P*lit=malloc(nlit*sizeof(P)); for(size_t i=0;i<nlit;i++)lit[i]=1024;
  P isMatch[12][16],isRep[12],g0[12],g1[12],g2[12],rep0l[12][16],slot[4][64],posd[115],align[16];
  #define INIT(a) do{P*q=(P*)(a);for(size_t i=0;i<sizeof(a)/sizeof(P);i++)q[i]=1024;}while(0)
  INIT(isMatch);INIT(isRep);INIT(g0);INIT(g1);INIT(g2);INIT(rep0l);INIT(slot);INIT(posd);INIT(align);
  LenD ld,rl; lend_init(&ld);lend_init(&rl);
  uint32_t rep0=0,rep1=0,rep2=0,rep3=0; int state=0; size_t pos=0;
  while(pos<outsz&&!r.err){
    int ps=pos&((1<<pb)-1);
    if(!bit(&r,&isMatch[state][ps])){
      int prev=pos?out[pos-1]:0; size_t ls=((pos&((1<<lp)-1))<<lc)+(prev>>(8-lc)); P*pr=lit+0x300*ls; uint32_t sym=1;
      if(state>=7){ uint32_t mb=out[pos-rep0-1]; do{ uint32_t mbit=(mb>>7)&1; mb<<=1; int b=bit(&r,&pr[((1+mbit)<<8)+sym]); sym=(sym<<1)|b; if(mbit!=(uint32_t)b)break; }while(sym<0x100); }
      while(sym<0x100)sym=(sym<<1)|bit(&r,&pr[sym]);
      out[pos++]=(uint8_t)sym; state=state<4?0:(state<10?state-3:state-6); continue; }
    uint32_t len;
    if(bit(&r,&isRep[state])){
      if(!pos){free(lit);return -1;}
      if(!bit(&r,&g0[state])){ if(!bit(&r,&rep0l[state][ps])){ state=state<7?9:11; out[pos]=out[pos-rep0-1]; pos++; continue; } }
      else { uint32_t d; if(!bit(&r,&g1[state]))d=rep1; else { if(!bit(&r,&g2[state]))d=rep2; else {d=rep3;rep3=rep2;} rep2=rep1; } rep1=rep0; rep0=d; }
      len=lend(&r,&rl,ps); state=state<7?8:11;
    } else {
      rep3=rep2;rep2=rep1;rep1=rep0; len=lend(&r,&ld,ps); state=state<7?7:10;
      int ls=len<3?len:3; uint32_t sl=tree(&r,slot[ls],6);
      if(sl<4)rep0=sl; else { int nb=(sl>>1)-1; uint32_t d=(2|(sl&1))<<nb;
        if(sl<14)d+=rtree(&r,posd+d-sl,nb); else { d+=direct(&r,nb-4)<<4; d+=rtree(&r,align,4);} rep0=d; }
      if(rep0==0xFFFFFFFFu)break;
    }
    len+=2; if(rep0>=pos){free(lit);return -1;}
    for(uint32_t i=0;i<len&&pos<outsz;i++){out[pos]=out[pos-rep0-1];pos++;}
  }
  free(lit); return r.err?-1:(long)pos; }
