/* Decodificador FLAC do CHD contra vetores do ffmpeg:  python3 tests/flac_vectors.py && gcc -O1 -w -I emu tests/flac_test.c emu/chd.c emu/lzma_raw.c -o flactest -lz && ./flactest */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "chd.h"
int main(void){ FILE*m=fopen("/tmp/flactest/manifest.txt","r"); if(!m){puts("sem manifest");return 2;} char line[256]; int total=0,bad=0;
  while(fgets(line,sizeof line,m)){ int k,n; sscanf(line,"%d %d",&k,&n); char p[128]; snprintf(p,sizeof p,"/tmp/flactest/%d.flac",k); FILE*f=fopen(p,"rb"); fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET); uint8_t*in=malloc(sz); fread(in,1,sz,f); fclose(f);
    snprintf(p,sizeof p,"/tmp/flactest/%d.be",k); f=fopen(p,"rb"); uint8_t*ex=malloc((size_t)n*4); fread(ex,1,(size_t)n*4,f); fclose(f);
    uint8_t*out=calloc((size_t)n*4,1); int r=chd_flac_decode_cd(in,sz,out,n); total++;
    if(r||memcmp(out,ex,(size_t)n*4)){ bad++; if(bad<=10){ size_t d=0; while(d<(size_t)n*4&&out[d]==ex[d])d++; printf("FALHA: %s (ret %d, primeiro byte diferente %zu)\n",strtok(line,"\n"),r,d); } }
    free(in);free(ex);free(out); }
  printf("%s: %d vetores, %d falhas\n",bad?"FALHOU":"flac: tudo OK",total,bad); return bad?1:0; }
