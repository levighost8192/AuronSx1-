#pragma once
/* Emulador de PS1 (nucleo geral). A BIOS NAO faz parte do projeto: o usuario fornece o arquivo. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define CPUHZ 33868800ull
#define CPI   2                 /* ciclos por instrucao (calibrado; ver README) */
typedef struct CPU{
  uint32_t r[34],hi,lo,pc,npc;   /* r[32] = "ralo" (destino de escritas em $zero), r[33] = copia do valor antigo de um registrador de carga (uso interno de cpu.c) */
  uint32_t ld_reg,ld_val;       /* carga pendente (load delay slot) */
  int bd,bd_next;               /* instrucao atual esta em delay slot de desvio */
  uint32_t cop0[32];
  int32_t gted[32],gtec[32];    /* GTE */
  uint8_t *ram,*scratch,*bios;
  uint32_t istat,imask;
  uint64_t cycles;              /* tempo global (ciclos de CPU) */
  uint64_t insns;
  uint32_t hook_pc; int hook_hit; /* gancho de execucao: cpu_run para quando pc==hook_pc (0xFFFFFFFF = desligado); usado pelo boot rapido */
} CPU;
/* cpu.c */
void cpu_reset(CPU*c); void cpu_run(CPU*c,uint64_t until);
/* cache de blocos pre-decodificados (cpu.c): qualquer escrita na RAM que NAO venha de uma instrucao da CPU (DMA, carga do jogo, reset) precisa avisar */
void cpu_inval_ram(uint32_t ofs,uint32_t len);   /* ofs = deslocamento na RAM de 2 MB */
void cpu_flush_blocks(void); void cpu_set_ref(int on); int cpu_get_ref(void);   /* ref=1: interpretador simples antigo (referencia dos testes) */
void cpu_block_stats(uint64_t*blocks,uint64_t*bytes,uint64_t*idle);
extern uint64_t g_run_until;   /* fim da fatia atual; dispositivos podem ENCURTAR (evento mais cedo), nunca aumentar */
static inline void cpu_run_cap(uint64_t t){ if(t<g_run_until)g_run_until=t; }
/* bus.c */
uint32_t bus_rd(CPU*c,uint32_t pa,int sz); void bus_wr(CPU*c,uint32_t pa,uint32_t v,int sz);
void bus_init(CPU*c); void bus_reset(CPU*c); void bus_tick(CPU*c); void irq_raise(CPU*c,int bit);
extern uint64_t frames; extern uint16_t g_pad;
/* gte.c */
uint32_t gte_rd_data(CPU*c,int n); uint32_t gte_rd_ctl(CPU*c,int n);
void gte_wr_data(CPU*c,int n,uint32_t v); void gte_wr_ctl(CPU*c,int n,uint32_t v); void gte_cmd(CPU*c,uint32_t cmd);
void gte_set_widescreen(int s16); int gte_get_widescreen(void); void gte_ws_vblank(void); int gte_ws_3d(void); void gte_ws_reset(void);   /* Widescreen Rendering */
/* gpu.c */
void gp0_write(uint32_t v); void gp1_write(uint32_t v); uint32_t gpu_stat(void); uint32_t gpu_read(void); void gpu_field_toggle(void);
void gpu_get_display(int*x,int*y,int*w,int*h,int*bpp24,int*enabled); const uint16_t* gpu_vram_ptr(void);
/* spu.c */
uint32_t spu_read(uint32_t a,int sz); void spu_write(uint32_t a,uint32_t v,int sz); void spu_dma(CPU*c,uint32_t madr,uint32_t words,int fromram);
void spu_run_frame(void); void spu_tick(CPU*c); void spu_sync(uint64_t t); int spu_audio_read(int16_t*out,int frames); void spu_set_speed(int pct); int spu_get_speed(void);
/* cd.c */
int  cd_open_disc(const char*path); int cd_open_disc_fd(int fd); int cd_has_disc(void); void cd_eject(void);
uint32_t cd_rd(CPU*c,uint32_t a); void cd_wr(CPU*c,uint32_t a,uint32_t v); void cd_tick(CPU*c);
uint32_t cd_dma_word(void); int cd_read_sector_raw(uint32_t lba,uint8_t*out);
/* sio.c */
uint32_t sio_rd(CPU*c,uint32_t a,int sz); void sio_wr(CPU*c,uint32_t a,uint32_t v,int sz); void sio_tick(CPU*c);
/* xa.c  (audio CD-XA ADPCM) */
void xa_reset(void); void xa_set_mute(int m); void xa_vol_write(int which,uint8_t v); void xa_vol_apply(void); void xa_set_adpcm_mute(int m);
void xa_decode_sector(const uint8_t*sec); int xa_pop(int16_t*l,int16_t*r); uint32_t xa_available(void); void xa_clear_stream(void);
int cd_probe_serial_fd(int fd,char*out,int n);
int xa_push_cdda(const uint8_t*raw); int cd_open_cue_fds(const char*txt,const int*fds,int n);   /* CD-DA e .cue multi-faixa */

/* fastboot.c: boot rapido (pula a vinheta da BIOS e carrega o executavel do jogo direto do disco) */
int fastboot_apply(CPU*c);
int cd_user_sector(uint32_t lba,uint8_t*u);
/* gpu.c: resolucao interna (escala = s2/2; 2 = nativo) */
void gpu_prof_enable(int on); uint64_t gpu_prof_take(void);   /* cronometro dos comandos de desenho (estatisticas na tela) */
int gpu_set_threads(int n); int gpu_get_threads(void);   /* threads do espelho: -1 auto, 0 desligado (tudo na thread de emulacao), N = N trabalhadoras */
int gpu_hr_convert(int x,int y,int w,int h,uint32_t*out,int Ow,int Oh,int step,int hx0,int hy0);
int gpu_frame_changed(void); void gpu_frame_done(void); void gpu_frame_force(void);
int gpu_set_scale(int s2); int gpu_scale2(void); void gpu_hr_invalidate(void); const uint16_t* gpu_hr_display(int x,int y,int w,int h,int*hw,int*hh);

/* ---- save state (savestate.c) ----
   Cada modulo tem uma funcao <modulo>_ss(SS*) que percorre o seu estado com as MESMAS chamadas para salvar e para carregar
   (ss_raw copia para o buffer ao salvar e do buffer ao carregar), entao os dois lados nunca ficam diferentes. */
typedef struct SS{ int rd; uint8_t*buf; size_t pos,cap; int err; } SS;
void ss_raw(SS*s,void*p,size_t n);
void ss_tag(SS*s,const char*t4);                 /* marcador de secao de 4 bytes (confere ao carregar: acusa estrutura diferente) */
#define SSV(s,x) ss_raw((s),&(x),sizeof(x))
#define SSA(s,a) ss_raw((s),(a),sizeof(a))
void cpu_ss(SS*s,CPU*c); void bus_ss(SS*s,CPU*c); void gpu_ss(SS*s); void spu_ss(SS*s); void cd_ss(SS*s); void sio_ss(SS*s); void mdec_ss(SS*s); void xa_ss(SS*s); void fastboot_ss(SS*s);
