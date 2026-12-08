/* Leitor de CHD v5 (CD: cdlz / cdzl / cdfl, mapa comprimido ou nao) em C. Metadados de faixa CHT2/CHTR; audio em FLAC (cdfl) decodificado aqui (big-endian, como no CHD). */
#include "chd.h"
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include <unistd.h>
long lzma_raw_decode(const uint8_t*in,size_t insz,uint8_t*out,size_t outsz,int lc,int lp,int pb);
typedef struct{uint8_t c;uint32_t len;uint64_t off;}Ent;
struct CHD{FILE*f;uint32_t hunkbytes,unitbytes,hunkcount;uint64_t logical;uint8_t comps[4][4];Ent*map;uint32_t frames;
  uint8_t*cache;int64_t cache_n;uint8_t*tmp; ChdTrk trk[100]; int ntrk;};
static uint32_t be32(const uint8_t*p){return (uint32_t)p[0]<<24|p[1]<<16|p[2]<<8|p[3];}
static uint64_t be64(const uint8_t*p){return (uint64_t)be32(p)<<32|be32(p+4);}
typedef struct{const uint8_t*d;size_t n;size_t p;}BR;
static uint32_t br_read(BR*b,int n){ uint32_t v=0; for(int i=0;i<n;i++){ size_t by=b->p>>3; int bit=0; if(by<b->n)bit=(b->d[by]>>(7-(b->p&7)))&1; v=(v<<1)|bit; b->p++; } return v; }
typedef struct{uint8_t l[16];uint32_t code[16];}Huff;
static void huff_build(BR*b,Huff*h){
  int i=0; memset(h,0,sizeof *h);
  while(i<16){ int nb=br_read(b,4); if(nb!=1){h->l[i++]=nb;} else { nb=br_read(b,4); if(nb==1)h->l[i++]=1; else { int rep=br_read(b,4)+3; while(rep--&&i<16)h->l[i++]=nb; } } }
  uint32_t histo[33]={0}; for(i=0;i<16;i++)histo[h->l[i]]++; histo[0]=0; uint32_t cur=0;
  for(int l=32;l>=1;l--){uint32_t nx=(cur+histo[l])>>1;histo[l]=cur;cur=nx;}
  for(i=0;i<16;i++)if(h->l[i])h->code[i]=histo[h->l[i]]++; }
static int huff_dec(BR*b,Huff*h){ uint32_t code=0; for(int l=1;l<=8;l++){ code=(code<<1)|br_read(b,1); for(int i=0;i<16;i++)if(h->l[i]==l&&h->code[i]==code)return i; } return -1; }
static CHD* chd_open_file(FILE*f);
CHD* chd_open(const char*path){ FILE*f=fopen(path,"rb"); if(!f)return NULL; return chd_open_file(f); }
CHD* chd_open_fd(int fd){ int d=dup(fd); if(d<0)return NULL; FILE*f=fdopen(d,"rb"); if(!f){close(d);return NULL;} return chd_open_file(f); }
static CHD* chd_open_file(FILE*f){ uint8_t h[124]; if(fread(h,1,124,f)!=124||memcmp(h,"MComprHD",8)||be32(h+12)!=5){fclose(f);return NULL;}
  CHD*c=calloc(1,sizeof *c); c->f=f; for(int i=0;i<4;i++)memcpy(c->comps[i],h+16+4*i,4);
  c->logical=be64(h+0x20); uint64_t mapoff=be64(h+0x28),metaoff=be64(h+0x30); c->hunkbytes=be32(h+0x38); c->unitbytes=be32(h+0x3c);
  c->hunkcount=(uint32_t)((c->logical+c->hunkbytes-1)/c->hunkbytes);
  if(!memcmp(c->comps[0],"\0\0\0\0",4)){   /* CHD nao comprimido: mapa = um uint32 (big-endian) por hunk com o deslocamento em unidades de hunk; 0 = hunk de zeros */
    fseeko(f,(off_t)mapoff,SEEK_SET); uint8_t*raw=malloc((size_t)c->hunkcount*4+4); if(!raw||fread(raw,4,c->hunkcount,f)!=c->hunkcount){free(raw);free(c);fclose(f);return NULL;}
    c->map=calloc(c->hunkcount,sizeof(Ent)); for(uint32_t i=0;i<c->hunkcount;i++){ uint32_t v=be32(raw+4*i); Ent e={v?4:7,c->hunkbytes,(uint64_t)v*c->hunkbytes}; c->map[i]=e; } free(raw);
    goto read_meta; }
  fseeko(f,(off_t)mapoff,SEEK_SET); uint8_t mh[16]; if(fread(mh,1,16,f)!=16){free(c);fclose(f);return NULL;}
  uint32_t mapbytes=be32(mh); uint64_t first=((uint64_t)mh[4]<<40)|((uint64_t)mh[5]<<32)|be32(mh+6); int lenbits=mh[12],selfbits=mh[13],parbits=mh[14]; (void)parbits;
  uint8_t*mb=malloc(mapbytes+8); if(fread(mb,1,mapbytes,f)!=mapbytes){free(mb);free(c);fclose(f);return NULL;} memset(mb+mapbytes,0,8);
  BR b={mb,mapbytes,0}; Huff hf; huff_build(&b,&hf);
  uint8_t*comp=malloc(c->hunkcount); uint8_t last=0; int rep=0;
  for(uint32_t i=0;i<c->hunkcount;i++){ if(rep>0){comp[i]=last;rep--;continue;} int v=huff_dec(&b,&hf);
    if(v==7){comp[i]=last;rep=2+huff_dec(&b,&hf);} else if(v==8){comp[i]=last;rep=2+16+(huff_dec(&b,&hf)<<4);rep+=huff_dec(&b,&hf);} else comp[i]=last=v; }
  c->map=calloc(c->hunkcount,sizeof(Ent)); uint64_t cur=first; uint64_t lastself=0;
  for(uint32_t i=0;i<c->hunkcount;i++){ uint8_t t=comp[i]; Ent e={t,0,cur};
    if(t<=3){e.len=br_read(&b,lenbits);cur+=e.len;br_read(&b,16);}
    else if(t==4){e.len=c->hunkbytes;cur+=e.len;br_read(&b,16);}
    else if(t==5){e.off=br_read(&b,selfbits);lastself=e.off;}
    else if(t==9||t==10){ if(t==10)lastself++; e.c=5;e.off=lastself; }
    else { free(mb);free(comp);free(c->map);free(c);fclose(f);return NULL; }
    c->map[i]=e; }
  free(mb);free(comp);
  read_meta:
  /* metadados de faixas (CHT2 atual; CHTR antigo): TRACK:n TYPE:t SUBTYPE:s FRAMES:n [PREGAP:n PGTYPE:t PGSUB:s POSTGAP:n] */
  c->frames=(uint32_t)(c->logical/c->unitbytes); c->ntrk=0; uint32_t fpos=0;
  for(uint64_t off=metaoff;off;){ uint8_t mh2[16]; fseeko(f,(off_t)off,SEEK_SET); if(fread(mh2,1,16,f)!=16)break; uint32_t len=be32(mh2+4)&0xffffff; uint64_t nx=be64(mh2+8);
    if((!memcmp(mh2,"CHT2",4)||!memcmp(mh2,"CHTR",4))&&len<4096&&c->ntrk<99){ char*s=malloc(len+1); if(fread(s,1,len,f)==len){ s[len]=0; ChdTrk*t=&c->trk[c->ntrk]; memset(t,0,sizeof *t);
        char*p=strstr(s,"TRACK:"); if(p)t->num=atoi(p+6);
        p=strstr(s,"TYPE:"); t->audio=(p&&!strncmp(p+5,"AUDIO",5));
        p=strstr(s,"FRAMES:"); if(p)t->frames=(uint32_t)atoi(p+7);
        p=strstr(s,"PREGAP:"); if(p)t->pregap=(uint32_t)atoi(p+7);
        p=strstr(s,"PGTYPE:"); t->pregap_in_file=(p&&p[7]=='V');
        p=strstr(s,"POSTGAP:"); if(p)t->postgap=(uint32_t)atoi(p+8);
        t->fstart=fpos; fpos+=t->frames+((4-t->frames%4)%4);   /* cada faixa e completada ate multiplo de 4 frames */
        if(c->ntrk==0&&t->frames)c->frames=t->frames; c->ntrk++; } free(s); }
    off=nx; }
  c->cache=malloc(c->hunkbytes); c->tmp=malloc(c->hunkbytes*2+1024); c->cache_n=-1; return c; }
void chd_close(CHD*c){ if(!c)return; fclose(c->f); free(c->map); free(c->cache); free(c->tmp); free(c); }
uint32_t chd_frames(CHD*c){return c->frames;}
int chd_track_count(CHD*c){ return c?c->ntrk:0; }
int chd_track_info(CHD*c,int i,ChdTrk*out){ if(!c||i<0||i>=c->ntrk)return -1; *out=c->trk[i]; return 0; }
/* ---- FLAC (cdfl): so o necessario para o audio do CD (16 bits, estereo, 44,1 kHz); quadros crus, sem cabecalho "fLaC" ---- */
typedef struct{const uint8_t*d;size_t n;size_t bp;int err;}FB;
static uint32_t fb_bits(FB*b,int n){ uint32_t v=0; for(int i=0;i<n;i++){ size_t by=b->bp>>3; int bit=0; if(by<b->n)bit=(b->d[by]>>(7-(b->bp&7)))&1; else b->err=1; v=(v<<1)|bit; b->bp++; } return v; }
static int32_t fb_sbits(FB*b,int n){ if(n<=0)return 0; uint32_t v=fb_bits(b,n); if(n<32&&(v&(1u<<(n-1))))v|=~0u<<n; return (int32_t)v; }
static int fb_unary(FB*b){ int q=0; while(!fb_bits(b,1)){ if(b->err||++q>1000000)return q; } return q; }
static int flac_residual(FB*b,int32_t*res,int bs,int order){
  int method=fb_bits(b,2); if(method>1)return -1; int po=fb_bits(b,4); int np=1<<po; int ps=bs>>po; if((ps<order)||(ps<<po)!=bs)return -1;
  int pb=method?5:4, esc=method?31:15, n=0;
  for(int p=0;p<np;p++){ int cnt=p?ps:ps-order; int rice=fb_bits(b,pb);
    if(rice==esc){ int bits=fb_bits(b,5); for(int i=0;i<cnt;i++)res[n++]=bits?fb_sbits(b,bits):0; }
    else for(int i=0;i<cnt;i++){ uint32_t q=fb_unary(b); uint32_t r=rice?fb_bits(b,rice):0; uint32_t v=(q<<rice)|r; res[n++]=(v&1)?-(int32_t)(v>>1)-1:(int32_t)(v>>1); if(b->err)return -1; } }
  return b->err?-1:0; }
static int flac_subframe(FB*b,int32_t*out,int bs,int bps){
  if(fb_bits(b,1))return -1; int type=fb_bits(b,6); int wasted=0; if(fb_bits(b,1)){ wasted=fb_unary(b)+1; } bps-=wasted; if(bps<1||bps>32)return -1;
  if(type==0){ int32_t v=fb_sbits(b,bps); for(int i=0;i<bs;i++)out[i]=v; }
  else if(type==1){ for(int i=0;i<bs;i++)out[i]=fb_sbits(b,bps); }
  else if(type>=8&&type<=15){ int order=type&7; if(order>4||order>bs)return -1; static const int cf[5][4]={{0},{1},{2,-1},{3,-3,1},{4,-6,4,-1}};
    for(int i=0;i<order;i++)out[i]=fb_sbits(b,bps); int32_t*res=malloc(sizeof(int32_t)*(bs+1)); if(flac_residual(b,res,bs,order)){free(res);return -1;}
    for(int i=order;i<bs;i++){ int64_t p=0; for(int k=0;k<order;k++)p+=(int64_t)cf[order][k]*out[i-1-k]; out[i]=(int32_t)(res[i-order]+p); } free(res); }
  else if(type>=32){ int order=(type&31)+1; if(order>bs)return -1; for(int i=0;i<order;i++)out[i]=fb_sbits(b,bps);
    int prec=fb_bits(b,4)+1; if(prec==16)return -1; int shift=fb_sbits(b,5); if(shift<0)return -1; int32_t cf[32]; for(int k=0;k<order;k++)cf[k]=fb_sbits(b,prec);
    int32_t*res=malloc(sizeof(int32_t)*(bs+1)); if(flac_residual(b,res,bs,order)){free(res);return -1;}
    for(int i=order;i<bs;i++){ int64_t p=0; for(int k=0;k<order;k++)p+=(int64_t)cf[k]*out[i-1-k]; out[i]=(int32_t)(res[i-order]+(int32_t)(p>>shift)); } free(res); }
  else return -1;
  if(wasted)for(int i=0;i<bs;i++)out[i]=(int32_t)((uint32_t)out[i]<<wasted);
  return b->err?-1:0; }
/* decodifica quadros FLAC consecutivos ate produzir nsamp amostras estereo; escreve L,R em big-endian (como o CHD guarda o audio). 0 = ok */
int chd_flac_decode_cd(const uint8_t*in,size_t insz,uint8_t*out,uint32_t nsamp){
  FB b={in,insz,0,0}; uint32_t done=0;
  while(done<nsamp){ if(b.bp&7)b.bp=(b.bp+7)&~(size_t)7; if(b.err||(b.bp>>3)+6>insz)return -1;
    if(fb_bits(&b,14)!=0x3ffe)return -1; fb_bits(&b,1); fb_bits(&b,1);   /* sync, reservado, estrategia de bloco */
    int bsc=fb_bits(&b,4), src=fb_bits(&b,4), ca=fb_bits(&b,4), ssc=fb_bits(&b,3); fb_bits(&b,1);
    uint32_t u=fb_bits(&b,8); if(u>=0xc0){ int extra=(u>=0xfc)?5:(u>=0xf8)?4:(u>=0xf0)?3:(u>=0xe0)?2:1; for(int i=0;i<extra;i++)fb_bits(&b,8); }   /* numero do quadro (UTF-8) */
    int bs; if(bsc==1)bs=192; else if(bsc>=2&&bsc<=5)bs=576<<(bsc-2); else if(bsc==6)bs=fb_bits(&b,8)+1; else if(bsc==7)bs=fb_bits(&b,16)+1; else if(bsc>=8)bs=256<<(bsc-8); else return -1;
    if(src==12)fb_bits(&b,8); else if(src==13||src==14)fb_bits(&b,16);
    fb_bits(&b,8);   /* CRC-8 */
    int bps; switch(ssc){case 0:case 4:bps=16;break; case 1:bps=8;break; case 2:bps=12;break; case 5:bps=20;break; case 6:bps=24;break; default:return -1;}
    if(bps!=16||b.err)return -1;
    int32_t*ch0=malloc(sizeof(int32_t)*bs*2); int32_t*ch1=ch0+bs; int ok=0;
    if(ca==1||ca>=8&&ca<=10){ int b0=bps+(ca==9?1:0), b1=bps+((ca==8||ca==10)?1:0);
      ok=!flac_subframe(&b,ch0,bs,b0)&&!flac_subframe(&b,ch1,bs,b1);
      if(ok){ if(ca==8)for(int i=0;i<bs;i++)ch1[i]=ch0[i]-ch1[i];
        else if(ca==9)for(int i=0;i<bs;i++)ch0[i]=ch0[i]+ch1[i];
        else if(ca==10)for(int i=0;i<bs;i++){ int32_t m=ch0[i],sd=ch1[i]; m=(int32_t)(((uint32_t)m<<1)|(sd&1)); ch0[i]=(m+sd)>>1; ch1[i]=(m-sd)>>1; } } }
    if(!ok){ free(ch0); return -1; }
    b.bp=(b.bp+7)&~(size_t)7; fb_bits(&b,16);   /* CRC-16 */
    for(int i=0;i<bs&&done<nsamp;i++,done++){ int l=ch0[i],r=ch1[i]; if(l>32767)l=32767; if(l<-32768)l=-32768; if(r>32767)r=32767; if(r<-32768)r=-32768;
      uint8_t*o=out+(size_t)done*4; o[0]=(uint8_t)((l>>8)&255); o[1]=(uint8_t)(l&255); o[2]=(uint8_t)((r>>8)&255); o[3]=(uint8_t)(r&255); }
    free(ch0); }
  return 0; }
static int hunk_load(CHD*c,uint32_t n,uint8_t*out){
  Ent e=c->map[n]; if(e.c==7){ memset(out,0,c->hunkbytes); return 0; }
  if(e.c==5){ if(e.off>=c->hunkcount||e.off==n)return -1; return hunk_load(c,(uint32_t)e.off,out); }
  fseeko(c->f,(off_t)e.off,SEEK_SET); if(e.c==4){ return fread(out,1,c->hunkbytes,c->f)==c->hunkbytes?0:-1; }
  uint8_t*raw=malloc(e.len); if(fread(raw,1,e.len,c->f)!=e.len){free(raw);return -1;}
  const uint8_t*name=c->comps[e.c]; int frames=c->hunkbytes/2448; int ecc=(frames+7)/8; int rc=-1;
  if(!memcmp(name,"cdlz",4)||!memcmp(name,"cdzl",4)){
    uint32_t cl=(c->hunkbytes<65536)?(raw[ecc]<<8|raw[ecc+1]):((raw[ecc]<<16)|(raw[ecc+1]<<8)|raw[ecc+2]); int hs=ecc+(c->hunkbytes<65536?2:3);
    uint8_t*sec=c->tmp; size_t secsz=frames*2352; int ok=0;
    if(!memcmp(name,"cdlz",4)) ok=lzma_raw_decode(raw+hs,cl,sec,secsz,3,0,2)==(long)secsz;
    else { uLongf o=secsz; z_stream z; memset(&z,0,sizeof z); inflateInit2(&z,-15); z.next_in=raw+hs;z.avail_in=cl;z.next_out=sec;z.avail_out=secsz; int r=inflate(&z,Z_FINISH); inflateEnd(&z); (void)o; ok=(r==Z_STREAM_END||r==Z_OK||r==Z_BUF_ERROR)&&z.total_out==secsz; }
    if(ok){ uint8_t*sub=sec+secsz; z_stream z; memset(&z,0,sizeof z); inflateInit2(&z,-15); z.next_in=raw+hs+cl;z.avail_in=e.len-hs-cl;z.next_out=sub;z.avail_out=frames*96; inflate(&z,Z_FINISH); inflateEnd(&z);
      for(int i=0;i<frames;i++){ memcpy(out+i*2448,sec+i*2352,2352); memcpy(out+i*2448+2352,sub+i*96,96); } rc=0; }
  } else if(!memcmp(name,"cdfl",4)){   /* audio em FLAC: amostras de todos os frames do hunk (big-endian) e, depois, o subcodigo (ignorado) */
    uint8_t*pcm=c->tmp; if(!chd_flac_decode_cd(raw,e.len,pcm,(uint32_t)frames*588)){ for(int i=0;i<frames;i++){ memcpy(out+i*2448,pcm+i*2352,2352); memset(out+i*2448+2352,0,96); } rc=0; }
  } else { memset(out,0,c->hunkbytes); rc=0; } /* codec desconhecido (ex.: cdzs): silencio */
  free(raw); return rc; }
/* le o frame (numero no arquivo CHD, ja contando o preenchimento de faixas); audio=1: devolve os bytes como estao no CHD (big-endian) */
int chd_read_frame(CHD*c,uint32_t lba,uint8_t*out,int audio){
  uint32_t per=c->hunkbytes/2448; uint32_t hn=lba/per; if(hn>=c->hunkcount)return -1;
  if(c->cache_n!=(int64_t)hn){ if(hunk_load(c,hn,c->cache)){c->cache_n=-1;return -1;} c->cache_n=hn; }
  memcpy(out,c->cache+(lba%per)*2448,2352);
  if(audio)return 0;
  /* regenera sync (cdlz zera) */
  static const uint8_t sync[12]={0,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0};
  if(out[0]==0&&out[1]==0&&out[2]==0)memcpy(out,sync,12);
  return 0; }
int chd_read_sector(CHD*c,uint32_t lba,uint8_t*out){ return chd_read_frame(c,lba,out,0); }
