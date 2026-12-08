#include <stdio.h>
#include "psx.h"
#include "emu.h"
#include <unistd.h>
static CPU C; static int inited=0; static char g_err[256]="";
void sio_set_memcard(const char*path);
const char* psx_last_error(void){return g_err;}
void psx_set_error(const char*m){ snprintf(g_err,sizeof g_err,"%s",m?m:""); }
int cd_current_serial(char*out,int n);
int psx_current_serial(char*out,int n){ return cd_current_serial(out,n); }
static int bios_from(FILE*f){
  if(!f){snprintf(g_err,sizeof g_err,"nao consegui abrir a BIOS");return -1;}
  if(!inited){ C.ram=calloc(1,0x200000); C.scratch=calloc(1,0x400); C.bios=calloc(1,0x80000); inited=1; }
  fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
  if(sz!=0x80000){ fclose(f); snprintf(g_err,sizeof g_err,"BIOS invalida: tamanho %ld (esperado 524288)",sz); return -2; }
  if(fread(C.bios,1,0x80000,f)!=0x80000){ fclose(f); return -1; } fclose(f);
  bus_init(&C); cpu_reset(&C); cpu_flush_blocks(); C.hook_pc=0xffffffffu; C.hook_hit=0; return 0; }
int psx_init(const char*p){ return bios_from(fopen(p,"rb")); }
int psx_init_bios_fd(int fd){ int d=dup(fd); return bios_from(d<0?NULL:fdopen(d,"rb")); }
int psx_load_disc(const char*p){ int r=cd_open_disc(p); if(r)snprintf(g_err,sizeof g_err,"imagem de disco invalida ou nao suportada"); return r; }
int psx_disc_serial_fd(int fd,char*out,int n){ return cd_probe_serial_fd(fd,out,n); }
int psx_load_cue_fds(const char*cue_text,const int*fds,int nfds){ int r=cd_open_cue_fds(cue_text,fds,nfds); if(r)snprintf(g_err,sizeof g_err,"imagem de disco invalida ou nao suportada"); return r; }
void psx_eject_disc(void){ cd_eject(); }
int psx_load_disc_fd(int fd){ int r=cd_open_disc_fd(fd); if(r)snprintf(g_err,sizeof g_err,"imagem de disco invalida ou nao suportada"); return r; }
void psx_set_memcard(const char*p){ sio_set_memcard(p); }
static int g_fastboot=0; void psx_set_fastboot(int on){ g_fastboot=on?1:0; }
/* Widescreen Rendering: s16 = fator do X projetado pelo GTE em 16.16 = (4/3)/proporcao_de_exibicao (65536 desligado; 49152 = 16:9). Vale na hora. */
void psx_set_widescreen(int s16){ gte_set_widescreen(s16); }
/* 1 = o quadro mostrado e 3D (houve projecoes do GTE nos ultimos quadros) e o display nao esta em 24 bpp (video): so ai vale a proporcao larga; menus 2D e FMV ficam em 4:3 */
int psx_widescreen_3d(void){ int x,y,w,h,b24,en; gpu_get_display(&x,&y,&w,&h,&b24,&en); return gte_ws_3d()&&!b24; }
static void arm_fastboot(void){ cpu_flush_blocks(); C.hook_hit=0; C.hook_pc=(g_fastboot&&cd_has_disc())?0x80030000u:0xffffffffu; }
void psx_reset(void){ if(inited){ gte_ws_reset(); gpu_frame_force(); memset(C.ram,0,0x200000); memset(C.scratch,0,0x400); C.istat=C.imask=0; cpu_reset(&C); cpu_flush_blocks(); bus_reset(&C); arm_fastboot(); gpu_hr_invalidate(); } }
void sio_set_pad_type(int t); void sio_set_sticks(int lx,int ly,int rx,int ry); int sio_pad_mode(void);
void sio_set_analog_req(int on); void sio_set_analog_real(int on); int sio_pad_seen(void);
void psx_set_pad_type(int t){ sio_set_pad_type(t); }
void psx_set_analog_req(int on){ sio_set_analog_req(on); }
void psx_set_analog_real(int on){ sio_set_analog_real(on); }
int psx_pad_seen(void){ return sio_pad_seen(); }
void psx_set_sticks(int lx,int ly,int rx,int ry){ sio_set_sticks(lx,ly,rx,ry); }
int psx_pad_mode(void){ return sio_pad_mode(); }
void psx_set_pad(uint16_t m){ g_pad=m; }
uint64_t psx_frame_count(void){ return frames; }
uint64_t sio_next_event(void);
volatile int g_psx_abort=0;
void psx_request_abort(int v){ g_psx_abort=v; }
int gpu_dbg_state(char*,int); int cd_dbg_state(char*,int);
int psx_debug_state(char*o,int n){ int k=snprintf(o,n,"cpu: pc=%08x npc=%08x ra=%08x sp=%08x sr=%08x cause=%08x istat=%x imask=%x cycles=%llu frames=%llu insns=%llu\n",C.pc,C.npc,C.r[31],C.r[29],C.cop0[12],C.cop0[13],C.istat,C.imask,(unsigned long long)C.cycles,(unsigned long long)frames,(unsigned long long)C.insns); if(k<n)k+=gpu_dbg_state(o+k,n-k); if(k<n)k+=cd_dbg_state(o+k,n-k); return k; }
void psx_run_frame(void){ uint64_t f0=frames; while(frames==f0&&!g_psx_abort){ uint64_t u=C.cycles+2000, e=sio_next_event(); if(e<u)u=e>C.cycles?e:C.cycles+1; cpu_run(&C,u); if(C.hook_hit){ C.hook_hit=0; C.hook_pc=0xffffffffu; int fr=fastboot_apply(&C); if(fr==1)C.hook_pc=0x80030000u; if(fr==0&&getenv("FBDBG"))fprintf(stderr,"[FASTBOOT] ok no quadro %llu, pc=%08x\n",(unsigned long long)frames,C.pc); } bus_tick(&C); } }
#include "conv.h"
int psx_frame_rgba(uint32_t*out,int maxw,int maxh,int*ow,int*oh){
  int x,y,w,h,b24,en; gpu_get_display(&x,&y,&w,&h,&b24,&en); const uint16_t*v=gpu_vram_ptr();
  if(w>maxw)w=maxw; if(h>maxh)h=maxh; *ow=w;*oh=h;
  lut_init();
  for(int j=0;j<h;j++){ uint32_t*o=out+(size_t)j*w; const uint16_t*row=v+(size_t)((y+j)&511)*1024;
    if(!en){ for(int i=0;i<w;i++)o[i]=0xff000000u; }
    else if(b24){ const uint8_t*r8=(const uint8_t*)row; for(int i=0;i<w;i++){ int k=(x*2+i*3)&2047; o[i]=0xff000000u|((uint32_t)r8[(k+2)&2047]<<16)|((uint32_t)r8[(k+1)&2047]<<8)|r8[k]; } }
    else if(x+w<=1024){ conv15(o,row+x,w); }
    else { for(int i=0;i<w;i++)o[i]=lut15[row[(x+i)&1023]&0x7fff]; } }
  return 0; }
/* ---- saida em resolucao interna maior ----
   O espelho hr (gpu.c) e convertido para RGBA. 24 bpp (video MDEC) e tela desligada saem no tamanho nativo (o GL amplia).
   Se a imagem passar do limite de textura ou da capacidade do buffer, sai subamostrada por um passo inteiro. */
static int g_maxdim=2048; void psx_set_max_dim(int d){ g_maxdim=d<512?512:d>4096?4096:d; }
static int fe_have=0,fe_s2=-1,fe_md=-1,fe_w=0,fe_h=0; static uint32_t fe_cap=0;   /* ultima conversao (ver psx_frame_rgba_ex) */
int psx_set_scale(int s2){ fe_have=0; return gpu_set_scale(s2); }
int psx_get_scale2(void){ return gpu_scale2(); }
void psx_prof_enable(int on){ gpu_prof_enable(on); }
uint64_t psx_prof_take(void){ return gpu_prof_take(); }
void psx_display_size(int*w,int*h){ int x,y,b,e; gpu_get_display(&x,&y,w,h,&b,&e); }
int psx_set_threads(int n){ return gpu_set_threads(n); }
int psx_get_threads(void){ return gpu_get_threads(); }
uint32_t psx_frame_cap(void){ int s2=gpu_scale2(); if(s2<=2)return 1024*512; uint64_t c=(uint64_t)(640*s2/2)*(uint64_t)(512*s2/2); if(c>8294400u)c=8294400u; return (uint32_t)c; }
static int frame_ex_impl(uint32_t*out,uint32_t cap,int*ow,int*oh){
  int x,y,w,h,b24,en; gpu_get_display(&x,&y,&w,&h,&b24,&en); int s2=gpu_scale2();
  if(s2<=2||b24||!en||w<=0||h<=0) return psx_frame_rgba(out,1024,512,ow,oh);
  int hx0=(x*s2)>>1, hy0=(y*s2)>>1, fw=(w*s2)>>1, fh=(h*s2)>>1, step=1;
  while(fw/step>g_maxdim||fh/step>g_maxdim||(uint64_t)(fw/step)*(uint64_t)(fh/step)>cap)step++;
  int Ow=fw/step,Oh=fh/step; *ow=Ow;*oh=Oh;
  if(gpu_hr_convert(x,y,w,h,out,Ow,Oh,step,hx0,hy0)) return psx_frame_rgba(out,1024,512,ow,oh);   /* a conversao roda nas threads do espelho */
  return 0; }
/* Devolve 0 = quadro novo escrito em out; 1 = a imagem exibida NAO mudou desde a ultima conversao (out nao e tocado; ow/oh seguem valendo).
   Jogos a 30/20 fps e menus parados deixam de pagar a conversao e o envio da textura em metade (ou mais) dos quadros. */
int psx_frame_rgba_ex(uint32_t*out,uint32_t cap,int*ow,int*oh){
  int s2=gpu_scale2();
  if(fe_have&&fe_cap==cap&&fe_s2==s2&&fe_md==g_maxdim&&!gpu_frame_changed()){ *ow=fe_w; *oh=fe_h; return 1; }
  int r=frame_ex_impl(out,cap,ow,oh); gpu_frame_done(); fe_have=1; fe_cap=cap; fe_s2=s2; fe_md=g_maxdim; fe_w=*ow; fe_h=*oh; return r; }
/* a proxima chamada converte de qualquer forma (buffers trocados, reset...) */
void psx_frame_invalidate(void){ fe_have=0; gpu_frame_force(); }
int psx_audio_read(int16_t*s,int n){ return spu_audio_read(s,n); }
void psx_set_speed(int pct){ spu_set_speed(pct); }
int  psx_get_speed(void){ return spu_get_speed(); }
/* ponto de acesso da CPU para depuracao */
CPU* psx_cpu(void){ return &C; }
