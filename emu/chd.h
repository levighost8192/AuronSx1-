#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
typedef struct CHD CHD;
CHD* chd_open(const char*path);
CHD* chd_open_fd(int fd);                  /* usa dup(fd): nao reabre por caminho (Android SAF) */            /* NULL se invalido */
void chd_close(CHD*c);
uint32_t chd_frames(CHD*c);                /* setores (frames) da trilha de dados */
int  chd_read_sector(CHD*c,uint32_t lba,uint8_t*out2352); /* 0 ok (dados: regenera o sync) */
/* faixas (metadados CHT2/CHTR). fstart = primeiro frame da faixa no arquivo (as faixas sao completadas ate multiplo de 4 frames). */
typedef struct{ int num,audio; uint32_t frames,pregap,postgap,fstart; int pregap_in_file; } ChdTrk;
int  chd_track_count(CHD*c); int chd_track_info(CHD*c,int i,ChdTrk*out);
int  chd_flac_decode_cd(const uint8_t*in,size_t insz,uint8_t*out,uint32_t nsamp);   /* FLAC cru -> L,R big-endian (teste) */
int  chd_read_frame(CHD*c,uint32_t frame,uint8_t*out2352,int audio);   /* audio=1: bytes do jeito que estao no CHD (big-endian) */
