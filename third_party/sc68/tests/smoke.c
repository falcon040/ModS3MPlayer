/* Synthetic SC68/SNDH playback and Atari-only admission regression. */
#include "sc68/sc68.h"
#include "sc68/file68.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <zlib.h>
#include <stdarg.h>
static void logger(int c,void *s,const char *fmt,va_list args){(void)c;(void)s;vfprintf(stderr,fmt,args);}
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s (%s)\n",__LINE__,#x,sc68_error(s)); exit(1); } } while (0)
static sc68_t *s;
static unsigned char code[] = {
  0x60,0,0,10, 0x4e,0x75,0x4e,0x75, 0x4e,0x75,0x4e,0x75,
  /* move.l #register/value,$ffff8800 -- YM tone setup */
  0x23,0xfc,0,0,0x40,0,0xff,0xff,0x88,0,
  0x23,0xfc,1,0,0,0,0xff,0xff,0x88,0,
  0x23,0xfc,7,0,0x3e,0,0xff,0xff,0x88,0,
  0x23,0xfc,8,0,0x0f,0,0xff,0xff,0x88,0,
  0x4e,0x75
};
static unsigned char *le32(unsigned char *p, unsigned n) {
  *p++=n; *p++=n>>8; *p++=n>>16; *p++=n>>24; return p;
}
static unsigned char *chunk(unsigned char *p, const char *tag, const void *b, unsigned n) {
  memcpy(p,tag,4); p=le32(p+4,n); if(n) memcpy(p,b,n); return p+n;
}
static unsigned char *number(unsigned char *p,const char *tag,unsigned n) {
  unsigned char b[4]; le32(b,n); return chunk(p,tag,b,4);
}
static int make_sc68(unsigned char *buf,int version,const unsigned *hw,int tracks) {
  const char *id=version==1?SC68_IDSTR:SC68_IDSTR_V2;
  unsigned char *p=buf+strlen(id)+1,*base=p;
  memcpy(buf,id,strlen(id)+1); p=number(p,"SC68",0)-4; /* placeholder base header only */
  for(int i=0;i<tracks;++i) {
    p=chunk(p,"SCMU",0,0); p=number(p,"SCTY",hw[i]); p=number(p,"SCFR",20);
    p=number(p,"SCLP",1); p=chunk(p,"SCDA",code,sizeof(code));
  }
  p=chunk(p,"SCEF",0,0); le32(base+4,(unsigned)(p-base)); return (int)(p-buf);
}
static int make_sndh(unsigned char *buf) {
  static const unsigned char header[]={0x60,0,0,0x20,0x60,0,0,2,0x4e,0x75,0x4e,0x75,
    'S','N','D','H','T','I','T','L','T','e','s','t',0,'H','D','N','S',0,0,0,0,0};
  memcpy(buf,header,sizeof(header)); memcpy(buf+sizeof(header),code+12,sizeof(code)-12);
  return sizeof(header)+sizeof(code)-12;
}
/* 68K driver starts looped STE stereo DMA using its own sample data. */
static int make_dma_sc68(unsigned char *buf,int combined) {
  unsigned char data[320]={0};
  unsigned char *p=data+12;
  memcpy(data,code,12);
  if(combined) { memcpy(p,code+12,sizeof(code)-14);p+=sizeof(code)-14; }
  unsigned start=SC68_LOADADDR+256,end=start+64;
  const unsigned values[][2]={{3,start>>16},{5,start>>8},{7,start},
    {15,end>>16},{17,end>>8},{19,end},{33,3},{1,3}};
  for(unsigned i=0;i<sizeof(values)/sizeof(*values);++i) {
    unsigned char op[]={0x13,0xfc,0,(unsigned char)values[i][1],0xff,0xff,0x89,(unsigned char)values[i][0]};
    memcpy(p,op,sizeof(op));p+=sizeof(op);
  }
  *p++=0x4e;*p++=0x75;
  for(unsigned i=256;i<320;++i)data[i]=(unsigned char)(i*11);
  const char *id=SC68_IDSTR_V2;
  p=buf+strlen(id)+1;unsigned char *base=p;
  memcpy(buf,id,strlen(id)+1);p=number(p,"SC68",0)-4;
  p=chunk(p,"SCMU",0,0);p=number(p,"SCTY",SC68_DMA|(combined?SC68_PSG:0));
  p=number(p,"SCFR",20);p=number(p,"SCLP",1);p=chunk(p,"SCDA",data,sizeof(data));
  p=chunk(p,"SCEF",0,0);le32(base+4,(unsigned)(p-base));return (int)(p-buf);
}
static void test_dma_track(unsigned char *buf,int rate,int combined) {
  int len=make_dma_sc68(buf,combined);CHECK(!sc68_load_mem(s,buf,len));
  CHECK(!sc68_play(s,1,1));CHECK(sc68_process(s,0,0)!=SC68_ERROR);
  /* A rate change requires stopping/recreating the active track. */
  CHECK(sc68_cntl(s,SC68_SET_SPR,rate)==rate);
  CHECK(sc68_cntl(s,SC68_SET_SPR,48000)<0);CHECK(sc68_cntl(s,SC68_GET_SPR)==rate);
  unsigned frames=0,nonzero=0,different=0;int result=0;
  do {
    int16_t pcm[2*511];int n=511;result=sc68_process(s,pcm,&n);CHECK(result!=SC68_ERROR);
    CHECK(n>=0 && n<=511);frames+=n;
    for(int i=0;i<n;++i) {nonzero+=pcm[2*i]!=0||pcm[2*i+1]!=0;different+=pcm[2*i]!=pcm[2*i+1];}
    CHECK(frames<(unsigned)rate);
  } while(!(result&SC68_END));
  const uint64_t product=(uint64_t)20*160256*rate;
  const unsigned clock=8010612;
  const unsigned expected=(unsigned)((product+(combined?clock-1:0))/clock);
  CHECK(frames==expected);CHECK(nonzero>0 && different>0);
  printf("STE %s %d Hz: %u frames, nonzero stereo DMA\n",combined?"PSG+DMA":"DMA-only",rate,frames);
  sc68_close(s);
}
static uint64_t render(void) {
  int16_t pcm[512*2]; unsigned nonzero=0; uint64_t hash=1469598103934665603ULL;
  CHECK(sc68_process(s,0,0)!=SC68_ERROR);
  for(int j=0;j<20;++j) {
    int n=512, r=sc68_process(s,pcm,&n); CHECK(r!=SC68_ERROR); CHECK(n>=0 && n<=512);
    for(int k=0;k<n*2;++k) { nonzero+=pcm[k]!=0; hash^=(uint16_t)pcm[k]; hash*=1099511628211ULL; }
    if(r&SC68_END) break;
  }
  CHECK(nonzero>0); return hash;
}
int main(void) {
  sc68_init_t init={0}; unsigned char buf[1024],gz[2048];
  unsigned atari[]={SC68_PSG}, amiga[]={SC68_AGA}, mixed[]={SC68_AGA,SC68_PSG,SC68_AGA,SC68_PSG};
  int rates[]={44100,48000,88200,96000,176400,192000,352800,384000};
  init.flags.no_load_config=1;init.flags.no_save_config=1;
  init.msg_handler=(sc68_msg_t)logger;init.debug_set_mask=-1;
  if(sc68_init(&init)) return 1;
  for(int engine=0;engine<2;++engine) {
  const char *name=engine?"pulse":"blep";
  CHECK(sc68_cntl(0,SC68_SET_OPT_STR,"ym-engine",name)>=0);
  for(int k=0;k<(int)(sizeof(rates)/sizeof(*rates));++k) {
    sc68_create_t cfg={0};cfg.sampling_rate=rates[k];s=sc68_create(&cfg);CHECK(s);CHECK(cfg.sampling_rate==rates[k]);CHECK(sc68_cntl(s,SC68_GET_SPR)==rates[k]);
    int len=make_sc68(buf,1,atari,1);CHECK(!sc68_load_mem(s,buf,len));uint64_t v1=render();sc68_close(s);
    len=make_sc68(buf,2,atari,1);CHECK(!sc68_load_mem(s,buf,len));uint64_t v2=render();CHECK(v1==v2);sc68_close(s);
    z_stream z={0}; CHECK(deflateInit2(&z,Z_DEFAULT_COMPRESSION,Z_DEFLATED,31,8,Z_DEFAULT_STRATEGY)==Z_OK);
    z.next_in=buf;z.avail_in=len;z.next_out=gz;z.avail_out=sizeof(gz);CHECK(deflate(&z,Z_FINISH)==Z_STREAM_END);
    int gzlen=(int)z.total_out;deflateEnd(&z);CHECK(!sc68_load_mem(s,gz,gzlen));CHECK(v1==render());sc68_close(s);
    len=make_sndh(buf);CHECK(!sc68_load_mem(s,buf,len));uint64_t sndh=render();sc68_close(s);
    printf("%s %d Hz SC68v1/v2/gzip: %016llx SNDH: %016llx\n",name,rates[k],(unsigned long long)v1,(unsigned long long)sndh);
#ifndef BASELINE
    len=make_sc68(buf,2,amiga,1);CHECK(sc68_load_mem(s,buf,len)<0);
    sc68_disk_t disk=sc68_disk_load_mem(buf,len);CHECK(disk);CHECK(sc68_open(s,disk)<0);sc68_disk_free(disk);
    len=make_sc68(buf,2,mixed,4);CHECK(!sc68_load_mem(s,buf,len));
    CHECK(sc68_play(s,1,1)<0);CHECK(sc68_play(s,3,1)<0);CHECK(sc68_process(s,0,0)!=SC68_ERROR);
    CHECK(sc68_play(s,SC68_CUR_TRACK,0)==2);CHECK(!sc68_play(s,2,1));CHECK(sc68_process(s,0,0)!=SC68_ERROR);
    for(int j=0;j<1000;++j) {int16_t pcm[1024];int n=512;int r=sc68_process(s,pcm,&n);CHECK(r!=SC68_ERROR); if(r&SC68_CHANGE)break;}
    CHECK(sc68_play(s,SC68_CUR_TRACK,0)==4);sc68_close(s);
#endif
    if(rates[k]>125166) {test_dma_track(buf,rates[k],0);test_dma_track(buf,rates[k],1);}
    sc68_destroy(s);s=0;
  }
  }
  sc68_shutdown();return 0;
}
