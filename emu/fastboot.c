/* Boot rapido: a BIOS inicia o kernel e entrega o controle ao shell em 0x80030000 (e o shell que mostra o logo, toca a vinheta e confere
   a licenca do disco antes de carregar o jogo). Aqui paramos nesse ponto, lemos o SYSTEM.CNF do disco (ISO9660), carregamos o PS-EXE do
   jogo direto na RAM e saltamos para ele, como o shell faria com Exec(). Se algo nao bater (disco sem SYSTEM.CNF, EXE invalido...),
   retorna -1 sem alterar nada e a BIOS segue o boot normal. */
#include "emu.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
static int ieq(const char*a,const char*b,int n){ for(int i=0;i<n;i++){ if(tolower((unsigned char)a[i])!=tolower((unsigned char)b[i]))return 0; } return 1; }
static uint32_t le32(const uint8_t*p){ return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24; }
/* procura 'name' (n chars, sem ';versao') no diretorio que comeca em dl com ds bytes */
static int dir_find(uint32_t dl,uint32_t ds,const char*name,int n,uint32_t*lba,uint32_t*size,int*isdir){
  uint8_t u[2048]; if(ds>1<<20)ds=1<<20;
  for(uint32_t off=0;off<ds;off+=2048){ if(cd_user_sector(dl+off/2048,u))return -1; int p=0;
    while(p<2048&&u[p]){ int l=u[p],nl=u[p+32]; if(p+l>2048||l<34)break; const char*nm=(const char*)u+p+33; int el=nl; for(int i=0;i<nl;i++)if(nm[i]==';'){el=i;break;}
      if(el==n&&ieq(nm,name,n)){ *lba=le32(u+p+2); *size=le32(u+p+10); *isdir=(u[p+25]&2)!=0; return 0; }
      p+=l; } }
  return -1; }
/* caminho "DIR\ARQ;1" a partir da raiz */
static int iso_find(const char*path,uint32_t*lba,uint32_t*size){
  uint8_t u[2048]; if(cd_user_sector(16,u)||memcmp(u+1,"CD001",5))return -1;
  uint32_t dl=le32(u+158), ds=le32(u+166); const char*p=path;
  for(;;){ while(*p=='\\'||*p=='/')p++; const char*e=p; while(*e&&*e!='\\'&&*e!='/'&&*e!=';')e++; int n=(int)(e-p); if(n<=0)return -1;
    int isdir=0; uint32_t l2,s2; if(dir_find(dl,ds,p,n,&l2,&s2,&isdir))return -1;
    if(*e=='\\'||*e=='/'){ if(!isdir)return -1; dl=l2; ds=s2; p=e+1; continue; }
    if(isdir)return -1; *lba=l2; *size=s2; return 0; } }
/* le "BOOT = cdrom:\SLUS_006.26;1" do SYSTEM.CNF; devolve o caminho do executavel */
static uint32_t cnf_hex(const char*t,const char*key){ for(const char*q=t;*q;q++){ if(ieq(q,key,(int)strlen(key))&&!isalnum((unsigned char)q[strlen(key)])&&(q==t||!isalnum((unsigned char)q[-1]))){ const char*c=strchr(q,'='); if(!c)return 0; c++; while(*c==' '||*c=='\t')c++; return (uint32_t)strtoul(c,NULL,16); } } return 0; }
static uint32_t g_ev,g_tcb,g_stk;   /* EVENT/TCB/STACK do SYSTEM.CNF (0 = nao informado) */
static int boot_path(char*out,int n){ g_ev=g_tcb=g_stk=0;
  uint32_t l,s; if(iso_find("SYSTEM.CNF",&l,&s)){ snprintf(out,n,"PSX.EXE"); return 0; }   /* sem SYSTEM.CNF: o BIOS tenta PSX.EXE */
  uint8_t t[2048]; if(cd_user_sector(l,t))return -1; t[2047]=0; char*b=NULL; for(char*q=(char*)t;*q;q++){ if(ieq(q,"BOOT",4)&&!isalnum((unsigned char)q[4])){ b=q; break; } }
  g_ev=cnf_hex((char*)t,"EVENT"); g_tcb=cnf_hex((char*)t,"TCB"); g_stk=cnf_hex((char*)t,"STACK");
  if(!b)return -1; char*c=strchr(b,'='); if(!c)return -1; c++; while(*c==' '||*c=='\t')c++; if(ieq(c,"cdrom:",6))c+=6; while(*c=='\\'||*c=='/'||*c==' ')c++;
  int k=0; while(*c&&*c!='\r'&&*c!='\n'&&*c!=' '&&*c!='\t'&&k<n-1)out[k++]=*c++; out[k]=0; return k?0:-1; }
/* Retorna 0 = jogo carregado, -1 = nao aplicado (BIOS segue o boot normal), 1 = SetConf da BIOS em andamento (rearmar o gancho em 0x80030000).
   O boot de verdade chama SetConf(EVENT,TCB,STACK) com os valores do SYSTEM.CNF (hexadecimais); sem isso o kernel fica com 16 eventos e 4 threads
   e jogos que pedem mais (OpenEvent devolve erro) param em tela preta. Por isso o boot rapido chama o SetConf (A0:9C) da propria BIOS e so depois carrega o EXE. */
int fastboot_load(CPU*c);
static int g_phase=0; static uint32_t g_saved_sr;
int fastboot_apply(CPU*c){
  if(g_phase==1){ g_phase=0; c->cop0[12]=g_saved_sr; return fastboot_load(c); }
  if(!cd_has_disc())return -1;
  char path[128]; if(boot_path(path,sizeof path))return -1;
  uint32_t lba,size; if(iso_find(path,&lba,&size))return -1;
  uint8_t h[2048]; if(cd_user_sector(lba,h)||memcmp(h,"PS-X EXE",8))return -1;
  if(g_ev||g_tcb){ g_phase=1; g_saved_sr=c->cop0[12]; c->cop0[12]&=~1u;   /* sem interrupcoes durante o SetConf */
    c->r[4]=g_ev?g_ev:0x10; c->r[5]=g_tcb?g_tcb:4; c->r[6]=g_stk?g_stk:0x801fff00u; c->r[9]=0x9c; c->r[31]=0x80030000u; c->pc=0xa0; c->npc=0xa4; c->bd=c->bd_next=0; c->ld_reg=0; return 1; }
  return fastboot_load(c); }
int fastboot_load(CPU*c){
  if(!cd_has_disc())return -1;
  char path[128]; if(boot_path(path,sizeof path))return -1;
  uint32_t lba,size; if(iso_find(path,&lba,&size))return -1;
  uint8_t h[2048]; if(cd_user_sector(lba,h)||memcmp(h,"PS-X EXE",8))return -1;
  uint32_t pc=le32(h+0x10),gp=le32(h+0x14),ta=le32(h+0x18),ts=le32(h+0x1c),sa=le32(h+0x30),ss=le32(h+0x34);
  uint32_t pa=ta&0x1fffff; if(ts==0||ts>0x200000||pa+ts>0x200000||(ta&0x1fffffff)>=0x200000)return -1;
  uint32_t got=0; for(uint32_t s=1;got<ts;s++){ uint8_t u[2048]; if(cd_user_sector(lba+s,u))return -1; uint32_t n=ts-got>2048?2048:ts-got; memcpy(c->ram+pa+got,u,n); got+=n; }
  cpu_inval_ram(pa,ts);
  uint32_t sp=sa?sa+ss:(g_stk?g_stk:0x801fff00u);
  c->r[28]=gp; c->r[29]=c->r[30]=sp; c->r[4]=1; c->r[5]=0; c->pc=pc; c->npc=pc+4; c->bd=c->bd_next=0; c->ld_reg=0;
  return 0; }
/* save state: o boot rapido tem uma fase intermediaria (SetConf da BIOS) e parametros do SYSTEM.CNF */
void fastboot_ss(SS*s){ ss_tag(s,"FAST"); SSV(s,g_ev); SSV(s,g_tcb); SSV(s,g_stk); SSV(s,g_phase); SSV(s,g_saved_sr); }
