/* Native-rate timing, guard words, block continuity and DMA regression. */
#include "config.h"
#include <stdint.h>
#include "sc68/sc68.h"
#include "ymemul.h"
#include "mwemul.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
static void wr(ym_t *ym,int reg,int val,cycle68_t at) { ym->ctrl=reg; ym_writereg(ym,val,at); }
static void tone(ym_t *ym) {
  wr(ym,0,64,0);wr(ym,1,0,0);wr(ym,7,0x3e,0);wr(ym,8,15,0);
}
static int render(ym_t *ym,s32 *out,cycle68_t cycles) {
  int cap=(int)ym_buffersize(ym,cycles);
  s32 *b=(s32*)malloc((cap+2)*sizeof(*b)); CHECK(b);
  b[0]=0x12345678; b[cap+1]=0x76543210;
  int n=ym_run(ym,b+1,cycles); CHECK(n>0 && n<=cap);
  CHECK(b[0]==0x12345678 && b[cap+1]==0x76543210);
  memcpy(out,b+1,n*sizeof(*b));free(b);return n;
}
static void test_ym(int engine, int rate, const char *filter) {
  ym_t a={0}, b={0}; ym_parms_t p={0};
  p.engine=engine;p.hz=rate;p.clock=YM_CLOCK_ATARIST;
  if(filter) CHECK(sc68_cntl(0,SC68_SET_OPT_STR,"ym-filter",filter)>=0);
  CHECK(!ym_setup(&a,&p));CHECK(!ym_setup(&b,&p));CHECK(a.hz==rate && b.hz==rate);
  tone(&a);tone(&b);
  const unsigned total=2003200; /* divisible by 32, about 1 s */
  const unsigned expected=(unsigned)(((u64)total*rate+a.clock-1)/a.clock);
  s32 *x=malloc((expected+16)*sizeof(*x)), *y=malloc((expected+16)*sizeof(*y));CHECK(x&&y);
  unsigned done=0,na=0,nb=0,part=0;
  /* Different partitions cover 25/50/60/200 Hz-like replay passes. */
  while(done<total) {
    unsigned c=80128; if(c>total-done)c=total-done;
    na+=render(&a,x+na,c);done+=c;
  }
  done=0;
  while(done<total) {
    static const unsigned sizes[]={40064,33376,10016,64000,32};
    unsigned c=sizes[part++%5];if(c>total-done)c=total-done;
    nb+=render(&b,y+nb,c);done+=c;
  }
  CHECK(na==expected && nb==expected);CHECK(!memcmp(x,y,na*sizeof(*x)));
  unsigned crossings=0;int was_positive=x[rate/10]>0;
  for(unsigned i=rate/10+1;i<na;++i) {
    int positive=x[i]>0;crossings+=positive&&!was_positive;was_positive=positive;
  }
  double f=(double)crossings*rate/(na-rate/10-1), target=(double)a.clock/1024;
  CHECK(fabs(f-target)<3.0);
  printf("YM %s/%s %d Hz: %u frames, pitch %.2f Hz, partitions identical\n",engine==YM_ENGINE_BLEP?"BLEP":"PULS",filter?filter:"native",rate,na,f);
  free(x);free(y);ym_cleanup(&a);ym_cleanup(&b);
}
static void test_dma(int rate,int mono,int mode) {
  static u8 mem[1<<16];mw_t a={0},b={0};mw_setup_t p={0};
  p.parms.hz=rate;p.mem=mem;p.log2mem=16;
  for(int i=0;i<(int)sizeof(mem);++i)mem[i]=(u8)(i*13);
  CHECK(!mw_setup(&a,&p));CHECK(!mw_setup(&b,&p));CHECK(a.hz==rate);
  a.map[MW_MODE]=b.map[MW_MODE]=(mono?128:0)|mode;
  a.map[MW_ACTI]=b.map[MW_ACTI]=3;
  mw_counter_write(&a,MW_BASH,(mwct_t)0x100<<a.ct_fix);mw_counter_write(&b,MW_BASH,(mwct_t)0x100<<b.ct_fix);
  mw_counter_write(&a,MW_ENDH,(mwct_t)0xf000<<a.ct_fix);mw_counter_write(&b,MW_ENDH,(mwct_t)0xf000<<b.ct_fix);
  a.ct=b.ct=mw_counter_read(&a,MW_BASH);a.end=b.end=mw_counter_read(&a,MW_ENDH);
  const unsigned n=rate/3;
  s32 *x=calloc(n,sizeof(*x));CHECK(x);
  mw_mix(&a,x,n);
  mw_mix(&b,0,n/2);mw_mix(&b,0,n-n/2);
  CHECK(a.ct==b.ct && a.rate_phase==b.rate_phase);
  const unsigned frq=50066u>>((mode&3)^3);
  long double moved=(long double)frq*n*(mono?1:2)/rate;
  long double actual=ldexpl((long double)a.ct,-a.ct_fix)-0x100;
  CHECK(fabsl(actual-moved)<ldexpl(1.0L,-a.ct_fix)+1e-8L);
  unsigned nonzero=0;for(unsigned i=0;i<n;++i)nonzero+=x[i]!=0;CHECK(nonzero>0);
  free(x);mw_cleanup(&a);mw_cleanup(&b);
}
int main(void) {
  sc68_init_t init={0};init.flags.no_load_config=1;init.flags.no_save_config=1;
  CHECK(!sc68_init(&init));
  const int rates[]={125167,176400,192000,352800,384000};
  const char *filters[]={"2-poles","mixed","1-pole","boxcar","none"};
  for(unsigned r=0;r<sizeof(rates)/sizeof(*rates);++r) {
    test_ym(YM_ENGINE_BLEP,rates[r],0);
    for(unsigned f=0;f<sizeof(filters)/sizeof(*filters);++f)test_ym(YM_ENGINE_PULS,rates[r],filters[f]);
    for(int mono=0;mono<=1;++mono)for(int mode=0;mode<4;++mode)test_dma(rates[r],mono,mode);
  }
  printf("DMA: 40 rate/mode combinations, output/discard phase and exact counter progression OK\n");
  sc68_shutdown();return 0;
}
