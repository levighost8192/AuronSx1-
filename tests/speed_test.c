/* Teste da velocidade de emulacao (v35): esticador de audio (timestretch.h) e controle do audio no SPU (spu.c).
   Compilar/rodar:  sh tests/speed_test.sh   (nao precisa de BIOS) */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "emu.h"
#include "timestretch.h"
void spu_test_audio_stats(long*under,long*jumps,double*est,int*fill); void spu_test_audio_clear(void);
static int bad=0, nck=0;
static void ck(const char*n,int ok,const char*fmt,double a,double b){ nck++; if(!ok){ bad++; printf("FALHOU: %s ",n); printf(fmt,a,b); printf("\n"); } }

/* ---- fonte sintetica: senoide de F Hz, infinita; conta quadros consumidos ---- */
typedef struct { double ph; double f; double amp; long used; long limit; } Gen;
static int g_avail(void*c){ Gen*g=c; return g->limit<0?100000:(int)(g->limit-g->used>100000?100000:g->limit-g->used); }
static void g_pull(void*c,int16_t*d,int n){ Gen*g=c; for(int i=0;i<n;i++){ int16_t v=(int16_t)(g->amp*sin(g->ph)); g->ph+=2*M_PI*g->f/44100.0; d[i*2]=v; d[i*2+1]=v; } g->used+=n; }

static void test_pitch(double f,double ratio,int dur){
  static TS t; Gen g={0,f,12000,0,-1}; TSrc s={g_avail,g_pull,&g}; ts_reset(&t);
  int N=44100*dur; int16_t*o=malloc((size_t)N*4); int done=0; long used_half=0; while(done<N){ if(done>=N/2&&!used_half)used_half=g.used; int n=512<N-done?512:N-done; int r=ts_read(&t,o+done*2,n,ratio,&s); if(r<n){ ck("subfluxo inesperado",0,"%g %g",ratio,done); break; } done+=n; }
  /* consumo de entrada = ratio * saida */
  double cons=(double)(g.used-used_half)/(N-N/2);   /* 2a metade: sem a reserva inicial de leitura */ char nm[96]; snprintf(nm,sizeof nm,"consumo f=%g ratio=%g",f,ratio); ck(nm,fabs(cons/ratio-1)<0.02,"%g (esperado %g)",cons,ratio);
  /* tom preservado: cruzamentos por zero ascendentes por segundo, ignorando o 1o segundo */
  int cr=0; for(int i=44100+1;i<N;i++) if(o[(i-1)*2]<0&&o[i*2]>=0) cr++; double fe=(double)cr/(dur-1);
  snprintf(nm,sizeof nm,"tom f=%g ratio=%g",f,ratio); ck(nm,fabs(fe/f-1)<0.03,"%g Hz (esperado %g)",fe,f);
  /* sem estalos: maior salto entre amostras vizinhas perto do maximo natural da senoide */
  double natural=2*M_PI*f/44100.0*12000.0; int mx=0; for(int i=1;i<N;i++){ int d=abs(o[i*2]-o[(i-1)*2]); if(d>mx)mx=d; }
  snprintf(nm,sizeof nm,"continuidade f=%g ratio=%g",f,ratio); ck(nm,mx<natural*1.6+40,"salto max %g (natural %g)",mx,natural);
  /* volume preservado (RMS) */
  double e=0; for(int i=44100;i<N;i++){ double v=o[i*2]; e+=v*v; } e=sqrt(e/(N-44100)); snprintf(nm,sizeof nm,"volume f=%g ratio=%g",f,ratio); ck(nm,fabs(e/(12000/sqrt(2.0))-1)<0.08,"RMS %g (esperado %g)",e,12000/sqrt(2.0));
  free(o); }

/* ---- fonte limitada: subfluxo devolve menos e nao quebra ---- */
static void test_underrun(void){
  static TS t; Gen g={0,440,12000,0,3000}; TSrc s={g_avail,g_pull,&g}; ts_reset(&t); int16_t o[512*2]; int total=0,r;
  while((r=ts_read(&t,o,512,1.0,&s))==512) total+=512; total+=r;
  ck("subfluxo devolve parcial", total>0&&total<3000&&r<512, "%g %g",(double)total,(double)r);
  /* depois do reset e com entrada de novo, volta a funcionar */
  g.limit=-1; ts_reset(&t); r=ts_read(&t,o,512,1.0,&s); ck("volta apos reset", r==512,"%g %g",(double)r,0); }

/* ---- razao muda durante a reproducao (controle do SPU): sem estalos ---- */
static void test_varying(void){
  static TS t; Gen g={0,440,12000,0,-1}; TSrc s={g_avail,g_pull,&g}; ts_reset(&t); int mx=0; int16_t o[512*2]; int16_t last=0; int first=1;
  for(int k=0;k<400;k++){ double r=1.5+0.4*sin(k*0.05); if(ts_read(&t,o,512,r,&s)!=512){ ck("varying subfluxo",0,"%g %g",k,0); break; } for(int i=0;i<512;i++){ if(!first){ int d=abs(o[i*2]-last); if(d>mx)mx=d; } last=o[i*2]; first=0; } }
  double natural=2*M_PI*440/44100.0*12000.0; ck("razao variavel sem estalos", mx<natural*2.2+60,"salto %g natural %g",mx,natural); }

/* ---- SPU: produtor (emulacao a S vezes o tempo real) x consumidor (audio a 44,1 kHz real), em tempo virtual.
   Mede faltas de som, saltos por atraso, velocidade estimada e nivel do buffer depois de 3 s de aquecimento. ---- */
static void sim_spu(const char*name,int pct,double dev,double dev2,double secs,double want_est2){
  spu_set_speed(pct); double t=0, next_frame=0, next_audio=0, S=dev; int16_t o[512*2]; long u0=0,j0=0; int armed=0; int fmax=0,fmin=1<<30; double est=0; int fill=0; long u,j;
  while(t<secs){
    if(t>secs/2&&dev2>0) S=dev2;
    if(next_frame<=next_audio){ t=next_frame; spu_run_frame(); next_frame+=1.0/60/S; }
    else { t=next_audio; spu_audio_read(o,512); next_audio+=512.0/44100;
      if(t>3.0&&!armed){ spu_test_audio_clear(); armed=1; }
      if(armed){ spu_test_audio_stats(&u,&j,&est,&fill); if(fill>fmax)fmax=fill; if(fill<fmin)fmin=fill; } } }
  spu_test_audio_stats(&u,&j,&est,&fill); (void)u0;(void)j0;
  char nm[160]; snprintf(nm,sizeof nm,"SPU %s: sem faltas de som (so a troca de velocidade pode ter algumas)",name); ck(nm,u<=(dev2>0?12:1),"faltas=%g saltos=%g",(double)u,(double)j);
  snprintf(nm,sizeof nm,"SPU %s: sem saltos por atraso",name); ck(nm,j==0,"saltos=%g %g",(double)j,0);
  double w=want_est2>0?want_est2:dev; snprintf(nm,sizeof nm,"SPU %s: velocidade medida",name); ck(nm,fabs(est/w-1)<0.06,"medida %g esperada %g",est,w);
  snprintf(nm,sizeof nm,"SPU %s: buffer limitado",name); ck(nm,fmax<9000,"max %g min %g",(double)fmax,(double)fmin); }

int main(void){
  /* esticador */
  double ratios[]={0.25,0.5,0.75,0.9,1.0,1.1,1.5,2.0,2.5,3.0}; double freqs[]={220,440,1000};
  for(unsigned a=0;a<sizeof ratios/sizeof*ratios;a++) for(unsigned b=0;b<sizeof freqs/sizeof*freqs;b++) test_pitch(freqs[b],ratios[a],4);
  test_underrun(); test_varying();
  sim_spu("50%",50,0.5,0,20,0); sim_spu("25%",25,0.25,0,20,0); sim_spu("75%",75,0.75,0,20,0); sim_spu("150%",150,1.5,0,20,0); sim_spu("200%",200,2.0,0,20,0); sim_spu("300%",300,3.0,0,20,0);
  sim_spu("300% pedido, aparelho faz 160%",300,1.6,0,20,0); sim_spu("200% pedido, aparelho faz 70%",200,0.7,0,20,0);
  sim_spu("200% -> aparelho cai para 120%",200,2.0,1.2,30,1.2);
  /* SPU: velocidade 100% = caminho original: ainda produz audio normalmente e retorna silencio/dados sem travar */
  { int16_t o[1024]; spu_set_speed(100); for(int i=0;i<10;i++){ spu_run_frame(); } int r=spu_audio_read(o,512); ck("100% caminho original",r==512&&spu_get_speed()==100,"%g %g",r,spu_get_speed()); }
  ck("limites da velocidade", (spu_set_speed(0),spu_get_speed()==1)&&(spu_set_speed(999),spu_get_speed()==300)&&(spu_set_speed(-5),spu_get_speed()==1),"%g %g",0,0);
  nck++; printf("%s: %d verificacoes, %d falhas\n",bad?"FALHAS":"OK",nck,bad); return bad?1:0; }
