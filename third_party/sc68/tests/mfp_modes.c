/* Unsupported guest MFP modes must not abort the host (even with asserts on). */
#include "config.h"
#include "mfpemul.h"
#include "sc68/sc68.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static void timer_modes(void) {
  mfp_t m;
  for (int t=0;t<2;++t) for (int mode=8;mode<16;++mode) {
    CHECK(mfp_setup(&m)==0);
    mfp_put_tdr(&m,t,10,0);
    mfp_put_tcr(&m,t,1,0);
    CHECK(m.timers[t].tcr==1);
    mfp_put_tcr(&m,TIMER_C,0x71,0);
    const bogoc68_t c=m.timers[TIMER_C].cti, d=m.timers[TIMER_D].cti;
    mfp_put_tcr(&m,t,mode,1);
    CHECK(m.map[TACR+2*t]==mode);
    CHECK(m.timers[t].tcr==0);
    CHECK(m.timers[TIMER_C].cti==c && m.timers[TIMER_D].cti==d);
    CHECK(mfp_nextinterrupt(&m)==(c<d?c:d));
    const int count=mfp_get_tdr(&m,t,2);
    CHECK(count>0 && count<=10);
    mfp_put_tcr(&m,t,mode,2); /* repeated unsupported mode */
    CHECK(mfp_get_tdr(&m,t,3)==count);
    mfp_put_tcr(&m,t,2,3); /* back to delay mode */
    CHECK(m.timers[t].tcr==2);
    CHECK(m.timers[t].cti==3+count*10*MFP_BOGO_DIV);
    mfp_put_tcr(&m,t,0,4);
    CHECK(m.timers[t].tcr==0);
    mfp_put_tcr(&m,TIMER_C,0,4);
    CHECK(mfp_nextinterrupt(&m)==IO68_NO_INT);
    mfp_cleanup(&m);
  }
}

/* A real 68K instruction stream in a minimal synthetic SNDH, not just
   a direct register test. Same writes with stopped or unsupported mode,
   then restore normal stopped state and play a simple YM tone. */
static int make_sndh(unsigned char *buf,int unsupported) {
  static const unsigned char header[]={0x60,0,0,0x20,0x60,0,0,2,0x4e,0x75,0x4e,0x75,
    'S','N','D','H','T','I','T','L','T','e','s','t',0,'H','D','N','S',0,0,0,0,0};
  static const unsigned char tone[]={
    0x23,0xfc,0,0,0x40,0,0xff,0xff,0x88,0,
    0x23,0xfc,1,0,0,0,0xff,0xff,0x88,0,
    0x23,0xfc,7,0,0x3e,0,0xff,0xff,0x88,0,
    0x23,0xfc,8,0,0x0f,0,0xff,0xff,0x88,0,0x4e,0x75};
  unsigned char *p=buf+sizeof(header);
  memcpy(buf,header,sizeof(header));
  for(int t=0;t<2;++t) for(int mode=8;mode<16;++mode) {
    unsigned char op[]={0x13,0xfc,0,(unsigned char)(unsupported?mode:0),0xff,0xff,0xfa,(unsigned char)(0x19+2*t)};
    memcpy(p,op,sizeof(op));p+=sizeof(op);
    op[3]=0;memcpy(p,op,sizeof(op));p+=sizeof(op);
  }
  memcpy(p,tone,sizeof(tone));p+=sizeof(tone);
  return (int)(p-buf);
}
static uint64_t render(int rate,int unsupported) {
  unsigned char buf[512];
  sc68_create_t cfg={0};cfg.sampling_rate=rate;
  sc68_t *s=sc68_create(&cfg);CHECK(s);CHECK(cfg.sampling_rate==rate);
  CHECK(sc68_cntl(s,SC68_SET_PCM,SC68_PCM_F32)==0);
  CHECK(sc68_load_mem(s,buf,make_sndh(buf,unsupported))==0);
  CHECK(sc68_play(s,1,1)==0);
  CHECK(sc68_process(s,0,0)!=SC68_ERROR);
  uint64_t hash=1469598103934665603ULL;unsigned nonzero=0;
  for(int j=0;j<20;++j) {
    float pcm[1024];int n=512;
    int r=sc68_process(s,pcm,&n);CHECK(r!=SC68_ERROR);CHECK(n>=0 && n<=512);
    for(int k=0;k<2*n;++k){uint32_t bits;memcpy(&bits,&pcm[k],4);hash^=bits;hash*=1099511628211ULL;nonzero+=pcm[k]!=0;}
  }
  CHECK(nonzero);sc68_destroy(s);return hash;
}
int main(void) {
  sc68_init_t init={0};init.flags.no_load_config=1;init.flags.no_save_config=1;
  CHECK(sc68_init(&init)==0);timer_modes();
  const int rates[]={44100,48000,88200,96000,176400,192000,352800,384000};
  for(int e=0;e<2;++e) {
    CHECK(sc68_cntl(0,SC68_SET_OPT_STR,"ym-engine",e?"pulse":"blep")>=0);
    for(int i=0;i<8;++i) {
      uint64_t a=render(rates[i],0),b=render(rates[i],1);CHECK(a==b);
      printf("%s %d Hz: %016llx\n",e?"pulse":"blep",rates[i],(unsigned long long)b);
    }
  }
  sc68_shutdown();return 0;
}
