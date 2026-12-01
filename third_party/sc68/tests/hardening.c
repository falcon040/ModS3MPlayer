/* Deterministic malformed input regression; no external music required. */
#include "sc68/sc68.h"
#include "sc68/file68.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned rng=0x5198acdu;
static unsigned rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void be32(unsigned char*p,unsigned v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static void le32(unsigned char*p,unsigned v){p[3]=v>>24;p[2]=v>>16;p[1]=v>>8;p[0]=v;}
static void probe(unsigned char*b,int n){sc68_disk_t d=sc68_disk_load_mem(b,n);if(d)sc68_disk_free(d);}
static int guest_test(void){
 sc68_create_t cfg={0};cfg.sampling_rate=44100;sc68_t *s=sc68_create(&cfg);if(!s)return 1;
 int16_t pcm[32];int n=16;
 if(sc68_process(s,pcm,&n)!=SC68_ERROR||n!=0){sc68_destroy(s);return 1;}
 /* valid SC68 container; guest init routine branches to itself. */
 unsigned char b[128]={0};memcpy(b,SC68_IDSTR_V2,8);memcpy(b+8,"SC68",4);memcpy(b+16,"SCMU",4);memcpy(b+24,"SCTY",4);le32(b+28,4);le32(b+32,SC68_PSG);memcpy(b+36,"SCDA",4);le32(b+40,20);
 b[44]=0x60;b[45]=0xfe; /* BRA.S to itself */
 b[48]=b[52]=0x4e;b[49]=b[53]=0x75;
 memcpy(b+64,"SCEF",4);le32(b+12,64);
 int ok=!sc68_load_mem(s,b,72)&&!sc68_play(s,1,1)&&sc68_process(s,0,0)==SC68_ERROR;
 sc68_destroy(s);return !ok;
}
int main(void){sc68_init_t init={0};init.flags.no_load_config=1;init.flags.no_save_config=1;if(sc68_init(&init))return 1;
 unsigned char b[512];
 for(int i=0;i<10000;++i){int n=32+rnd()%480;for(int j=0;j<n;++j)b[j]=(unsigned char)rnd();memcpy(b,"ICE!",4);be32(b+4,n);be32(b+8,1+rnd()%4096);probe(b,n);}
 for(int i=0;i<10000;++i){int n=128;memset(b,0,n);unsigned char h[]={0x60,0,0,94,0x4e,0x75,0x4e,0x75,0x4e,0x75,0x4e,0x75,'S','N','D','H'};memcpy(b,h,sizeof(h));for(int j=16;j<96;++j)b[j]=(unsigned char)rnd();memcpy(b+16,"##99",4);const char* tags[]={"TIME","FLAG","!#SN","COMM","TA99","TITL"};memcpy(b+20,tags[i%6],4);b[96]=0x4e;b[97]=0x75;probe(b,n);}
 for(int i=0;i<10000;++i){int n=64+rnd()%448;for(int j=0;j<n;++j)b[j]=(unsigned char)rnd();memcpy(b,SC68_IDSTR_V2,8);memcpy(b+8,"SC68",4);le32(b+12,n-8);memcpy(b+16,"SCMU",4);le32(b+20,0);const char* tags[]={"SCFR","SCTY","SCFQ","SCAT","SCTG","SCDA","SCMN"};memcpy(b+24,tags[i%7],4);le32(b+28,rnd()%(n-31));probe(b,n);}
 if(guest_test()){sc68_shutdown();return 1;}
 sc68_shutdown();puts("30000 malformed input probes and guest instruction budget completed");return 0;}
