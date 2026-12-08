#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* API do emulador de PS1. A BIOS (512 KB) e fornecida pelo usuario; NAO acompanha o projeto. */
int  psx_init(const char*bios_path);              /* 0 ok; -1 nao abriu; -2 tamanho != 512 KB */
int  psx_init_bios_fd(int fd);                    /* idem, por descritor (Android) */
int  psx_load_disc(const char*path);              /* .chd / .bin / .iso / .cue ; 0 ok */
int  psx_load_disc_fd(int fd);
int  psx_load_cue_fds(const char*cue_text,const int*fds,int nfds);   /* .cue multi-faixa (Android): texto do .cue + um descritor por FILE, na ordem; -1 = arquivo ausente (a faixa fica muda) */
int  psx_disc_serial_fd(int fd,char*out,int n);     /* serial (SCUS-94426) sem alterar o disco carregado; 0 ok */
void psx_set_widescreen(int s16);                 /* Widescreen Rendering: fator X do GTE em 16.16 (65536 = desligado, 49152 = 16:9). Vale na hora. */
int  psx_widescreen_3d(void);                      /* 1 = o quadro atual e 3D (nao e menu 2D/FMV): so ai a proporcao larga deve ser usada na exibicao */
/* ---- save state (savestate.c) ----
   Arquivo unico por estado (cabecalho + miniatura 192x144 ARGB + estado comprimido). Tudo so com a emulacao PARADA ou na thread de emulacao entre quadros.
   game_id: identificador do jogo (serial, ex. "SCUS-94154", ou nome); gravado no arquivo e conferido ao carregar (NULL/"" = nao confere). */
#define PSX_STATE_THUMB_W 192
#define PSX_STATE_THUMB_H 144
int  psx_state_save(const char*path,const char*game_id);   /* 0 ok; <0 erro (psx_last_error) */
int  psx_state_load(const char*path,const char*game_id);   /* 0 ok; -5 jogo diferente, -6 BIOS diferente, -4 versao, -7 corrompido, -9 incompativel (nada muda) */
int  psx_state_info(const char*path,uint64_t*info4,char*game_id,int n);   /* info4 = {data unix, quadros, larg. miniatura, alt. miniatura}; 0 ok */
int  psx_state_thumb(const char*path,uint32_t*argb,int cap_pixels);       /* copia a miniatura (ARGB); devolve a quantidade de pixels ou <0 */
int  psx_current_serial(char*out,int n);
uint32_t psx_state_crc(void);                              /* so testes: CRC32 do estado serializado */                   /* serial do disco carregado (ex. "SCUS-94154"); 0 ok, -1 sem disco/sem serial */
void psx_set_fastboot(int on);                    /* 1 = pula a vinheta da BIOS e carrega o jogo direto (vale a partir do proximo psx_reset) */
void psx_set_memcard(const char*path);            /* arquivo de 128 KB do cartao de memoria (criado/atualizado) */
void psx_reset(void);
void psx_run_frame(void);                         /* ate o proximo VBlank */
void psx_set_pad_type(int dualshock);                /* 0 = controle digital, 1 = DualShock (comeca em modo DIGITAL, como o hardware; o tipo nao deve ser trocado durante o jogo) */
void psx_eject_disc(void);                             /* tira o disco; com psx_reset() a BIOS inicia no menu (Memory Card / CD Player) */
void psx_set_analog_req(int on);                       /* "botao Analog": 1 = o usuario quer o modo analogico (vale se o jogo nao travou o botao; so age quando muda) */
void psx_set_analog_real(int on);                      /* 1 = mesmo em jogo que nunca configurou o DualShock, o botao Analog troca o ID para 0x73 (jogos antigos de Dual Analog) */
int  psx_pad_seen(void);                               /* 1 = o jogo ja falou com o DualShock (modo de configuracao) */
void psx_set_sticks(int lx,int ly,int rx,int ry);      /* 0..255, 128 = centro; so tem efeito com o DualShock */
int  psx_pad_mode(void);                               /* 0 digital, 1 DualShock em modo digital, 2 DualShock em modo analogico */
void psx_set_pad(uint16_t mask);                  /* ativo-baixo, formato PS1 */
int  psx_frame_rgba(uint32_t*out,int maxw,int maxh,int*w,int*h);
/* resolucao interna: escala = s2/2 (2 = nativa, 4 = 2x, 9 = 4,5x, 18 = 9x). psx_set_scale so na thread de emulacao (ou parada). */
/* threads de renderizacao do espelho (so valem com escala > 1x): -1 = automatico (nucleos-2, ate 4), 0 = desligado, N = N threads. So na thread de emulacao (ou parada). */
int  psx_set_threads(int n); int psx_get_threads(void);
void psx_prof_enable(int on); uint64_t psx_prof_take(void);   /* ns gastos desenhando desde a ultima chamada */
void psx_display_size(int*w,int*h);                         /* tamanho da imagem do jogo em pixels do PS1 (ex. 320x240) */
int  psx_set_scale(int s2); int psx_get_scale2(void); void psx_set_max_dim(int d);
uint32_t psx_frame_cap(void);                          /* capacidade (em pixels) do buffer de quadro para a escala atual */
/* 0 = quadro novo em out; 1 = imagem exibida igual a da ultima conversao (out nao e tocado) */
int  psx_frame_rgba_ex(uint32_t*out,uint32_t cap,int*w,int*h);
void psx_frame_invalidate(void);
int  psx_audio_read(int16_t*stereo,int frames);   /* 44100 Hz estereo */
void psx_set_speed(int pct);                      /* velocidade de emulacao 1..300 (%): so ajusta o som (esticado, mesmo tom); o ritmo dos quadros e de quem chama psx_run_frame */
int  psx_get_speed(void);
uint64_t psx_frame_count(void);
const char* psx_last_error(void);
int  psx_debug_state(char*out,int n);                /* texto com PC/IRQ/GPU/CD para diagnostico de travamento */
void psx_request_abort(int v);                       /* faz psx_run_frame retornar logo (1) / volta ao normal (0) */
enum{PSX_SELECT=1<<0,PSX_START=1<<3,PSX_UP=1<<4,PSX_RIGHT=1<<5,PSX_DOWN=1<<6,PSX_LEFT=1<<7,PSX_L2=1<<8,PSX_R2=1<<9,
     PSX_L1=1<<10,PSX_R1=1<<11,PSX_TRIANGLE=1<<12,PSX_CIRCLE=1<<13,PSX_CROSS=1<<14,PSX_SQUARE=1<<15};
#ifdef __cplusplus
}
#endif
