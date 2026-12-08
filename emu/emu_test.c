/* ./emu_test bios.bin disco.chd quadros [prefixo] [roteiro "quadro:mascaraHex:dur,..."] [a_cada_N]  (WAV=arq.wav grava o audio; PCTRACE=1 amostra PCs) */
#include "psx.h"
#include "emu.h"
#include <time.h>
CPU* psx_cpu(void);
static double now_s(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static void dump(const char*nm){ static uint32_t fb[1024*512]; int w,h; psx_frame_rgba(fb,1024,512,&w,&h); FILE*f=fopen(nm,"wb"); fprintf(f,"P6\n%d %d\n255\n",w,h); for(int p=0;p<w*h;p++){uint8_t c[3]={fb[p]&255,(fb[p]>>8)&255,(fb[p]>>16)&255};fwrite(c,1,3,f);} fclose(f); }
int main(int argc,char**argv){
  if(argc<4){fprintf(stderr,"uso: %s bios.bin disco quadros [prefixo] [roteiro] [a_cada]\n",argv[0]);return 1;}
  if(psx_init(argv[1])){fprintf(stderr,"BIOS: %s\n",psx_last_error());return 2;}
  if(strcmp(argv[2],"-")&&psx_load_disc(argv[2])){fprintf(stderr,"disco: %s\n",psx_last_error());return 3;}
  if(getenv("MEMCARD"))psx_set_memcard(getenv("MEMCARD"));
  if(getenv("PADTYPE"))psx_set_pad_type(atoi(getenv("PADTYPE")));   /* PADTYPE=1: DualShock (como o app; comeca em modo digital); omitido/0: controle digital puro */
  if(getenv("ANALOG"))psx_set_analog_req(atoi(getenv("ANALOG")));   /* ANALOG=1: "botao Analog" ligado */
  if(getenv("ANALOGREAL"))psx_set_analog_real(atoi(getenv("ANALOGREAL")));
  if(getenv("WIDESCREEN"))psx_set_widescreen((int)(atof(getenv("WIDESCREEN"))*65536.0+0.5));   /* ex.: WIDESCREEN=0.75 (16:9) */
  if(getenv("CPUREF"))cpu_set_ref(atoi(getenv("CPUREF")));   /* CPUREF=1: interpretador simples antigo (referencia); omitido ou 0: nucleo em blocos */
  /* PS1_SCALE=s2 (2=240p, 4=480p, 6=720p, 9=1080p, 12=1440p, 18=4K): resolucao interna; PS1_HR_THREADS=n: threads do espelho. Converte o quadro todo a cada VBlank, como o app */
  uint32_t*hrfb=NULL; uint32_t hrcap=0; if(getenv("PS1_SCALE")){ psx_set_max_dim(4096); psx_set_scale(atoi(getenv("PS1_SCALE"))); hrcap=psx_frame_cap(); hrfb=(uint32_t*)malloc((size_t)hrcap*4); }
  if(getenv("FASTBOOT")){ psx_set_fastboot(1); psx_reset(); }   /* FASTBOOT=1: pula a vinheta da BIOS */
  int n=atoi(argv[3]); const char*pre=argc>4?argv[4]:NULL; int every=argc>6?atoi(argv[6]):0;
  struct{int f,d;unsigned m;}ev[256];int ne=0; if(argc>5){const char*e=argv[5];while(*e&&ne<256){int f,d;unsigned m;if(sscanf(e,"%d:%x:%d",&f,&m,&d)==3){ev[ne].f=f;ev[ne].m=m;ev[ne].d=d;ne++;}const char*q=strchr(e,',');if(!q)break;e=q+1;}}
  FILE*wav=getenv("WAV")?fopen(getenv("WAV"),"wb"):NULL; if(wav){uint8_t h[44]={0};fwrite(h,1,44,wav);} long ws=0; static int16_t ab[2*2048];
    double t0=now_s(), t_run=0, t_conv=0;
  if(getenv("PS1_PROF"))psx_prof_enable(1);   /* PS1_PROF=1: separa o tempo de desenho do resto (como as estatisticas na tela) */
  for(int i=0;i<n;i++){ uint16_t pad=0xffff; for(int k=0;k<ne;k++)if(i>=ev[k].f&&i<ev[k].f+ev[k].d)pad&=ev[k].m; if(getenv("RESETAT")&&i==atoi(getenv("RESETAT")))psx_reset(); psx_set_pad(pad); { double a0=now_s(); psx_run_frame(); t_run+=now_s()-a0; }
    if(hrfb){ int w_,h_; double a1=now_s(); psx_frame_rgba_ex(hrfb,hrcap,&w_,&h_); t_conv+=now_s()-a1; }
    if(getenv("WSLOG")){ static int last=-1; int w3=psx_widescreen_3d(); if(w3!=last){ fprintf(stderr,"[WS3D] quadro %d: %s\n",i,w3?"3D (proporcao larga)":"2D/video (4:3)"); last=w3; } }   /* WSLOG=1: mostra quando o detector de 3D muda */
    if(wav){int g=psx_audio_read(ab,735);fwrite(ab,4,g,wav);ws+=g;}
    if(getenv("PCTRACE")&&i%atoi(getenv("PCTRACE"))==0){ CPU*c=psx_cpu(); fprintf(stderr,"[PC] frame %d pc=%08x ra=%08x sr=%08x istat=%x imask=%x\n",i,c->pc,c->r[31],c->cop0[12],c->istat,c->imask); { extern void cd_dbg(void); cd_dbg(); } }
    if(pre&&every&&i%every==0){ char nm[200]; snprintf(nm,200,"%s_%05d.ppm",pre,i); dump(nm); } }
  if(pre&&!every&&hrfb){ int w_,h_; psx_frame_rgba_ex(hrfb,hrcap,&w_,&h_); char nm[200]; snprintf(nm,200,"%s.ppm",pre); FILE*f=fopen(nm,"wb"); fprintf(f,"P6\n%d %d\n255\n",w_,h_); for(int p=0;p<w_*h_;p++){ uint8_t c[3]={hrfb[p]&255,(hrfb[p]>>8)&255,(hrfb[p]>>16)&255}; fwrite(c,1,3,f);} fclose(f); }   /* com PS1_SCALE: grava o quadro em alta resolucao */
  else   if(pre&&!every){ char nm[200]; snprintf(nm,200,"%s.ppm",pre); dump(nm); }
  if(wav){ uint32_t db=ws*4; uint8_t h[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,'d','a','t','a'}; uint32_t rl=db+36; memcpy(h+4,&rl,4); memcpy(h+40,&db,4); fseek(wav,0,SEEK_SET); fwrite(h,1,44,wav); fclose(wav); }
  if(getenv("MDECDBG")){ extern void mdec_stats(void); mdec_stats(); }
  if(getenv("GTESTAT")){ extern void gte_report(void); gte_report(); extern void gpu_stats(void); gpu_stats(); }
  if(getenv("VRAMDUMP")){ extern void gpu_dump_vram(const char*); gpu_dump_vram(getenv("VRAMDUMP")); }
  if(getenv("RAMDUMP")){ CPU*c=psx_cpu(); FILE*f=fopen(getenv("RAMDUMP"),"wb"); fwrite(c->ram,1,0x200000,f); fclose(f); fprintf(stderr,"[CPU] pc=%08x npc=%08x sr=%08x cause=%08x epc=%08x istat=%x imask=%x\n",c->pc,c->npc,c->cop0[12],c->cop0[13],c->cop0[14],c->istat,c->imask); for(int i=0;i<32;i+=4)fprintf(stderr,"  r%02d=%08x r%02d=%08x r%02d=%08x r%02d=%08x\n",i,c->r[i],i+1,c->r[i+1],i+2,c->r[i+2],i+3,c->r[i+3]); }
  if(getenv("PS1_PROF")){ int dw,dh; psx_display_size(&dw,&dh); double g=psx_prof_take()/1e9; fprintf(stderr,"[PROF] desenho=%.2f ms/quadro de %.2f ms de run_frame (%.0f%%), jogo %dx%d\n",g*1e3/n,t_run*1e3/n,t_run>0?100.0*g/t_run:0.0,dw,dh); }
  if(hrfb)fprintf(stderr,"[TEMPO] run_frame=%.2f ms/quadro, conversao do quadro=%.2f ms/quadro\n",t_run*1e3/n,t_conv*1e3/n);
  double t=now_s(); fprintf(stderr,"[FPS] %d quadros em %.1fs = %.1f fps (%.2fx tempo real)\n",n,t-t0,n/(t-t0),n/(t-t0)/59.94);
  return 0; }
