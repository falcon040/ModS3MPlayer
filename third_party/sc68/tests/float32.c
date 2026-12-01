/* Native float API regression: reuse the existing synthetic YM/DMA fixtures. */
#define main sc68_legacy_smoke_main
#include "smoke.c"
#undef main
#include <math.h>
static unsigned count=0;
static uint64_t previous_hash;static unsigned previous_frames;
static void check_float(const unsigned char *buf,int len,int rate,int split,int stereo,int expectFraction) {
  sc68_create_t cfg={0};cfg.sampling_rate=rate;s=sc68_create(&cfg);CHECK(s);
  CHECK(sc68_cntl(s,SC68_GET_PCM)==SC68_PCM_S16);
  CHECK(sc68_cntl(s,SC68_SET_PCM,SC68_PCM_F32)==0);
  CHECK(sc68_cntl(s,SC68_GET_PCM)==SC68_PCM_F32);
  CHECK(!sc68_load_mem(s,buf,len));CHECK(!sc68_cntl(s,SC68_SET_SINGLE_TRACK,1));
  CHECK(!sc68_play(s,1,1));CHECK(sc68_process(s,0,0)!=SC68_ERROR);
  CHECK(sc68_cntl(s,SC68_SET_PCM,SC68_PCM_S16)<0);
  unsigned frames=0,nonzero=0,fractional=0,different=0;uint64_t hash=1469598103934665603ULL;
  int result;
  do {
    float pcm[2*1024+2];int n=split;pcm[2*split]=pcm[2*split+1]=123.0f;
    result=sc68_process(s,pcm,&n);CHECK(result!=SC68_ERROR);CHECK(n>=0 && n<=split);
    CHECK(pcm[2*split]==123.0f&&pcm[2*split+1]==123.0f);
    frames+=n;
    for(int k=0;k<2*n;++k){float v=pcm[k];uint32_t bits;CHECK(isfinite(v));CHECK(fabsf(v)<2.0f);nonzero+=v!=0;fractional+=v*32768.f!=truncf(v*32768.f);memcpy(&bits,&v,4);hash^=bits;hash*=1099511628211ULL;}
    for(int i=0;i<n;++i)different+=pcm[2*i]!=pcm[2*i+1];
    CHECK(frames<(unsigned)rate);
  }while(!(result&SC68_END));
  CHECK(nonzero);if(expectFraction)CHECK(fractional);CHECK((different!=0)==stereo);CHECK(frames>rate/4);
  printf("%d %d %u %u %016llx\n",rate,stereo,frames,fractional,(unsigned long long)hash);
  if(split==127){previous_hash=hash;previous_frames=frames;}else {CHECK(previous_hash==hash);CHECK(previous_frames==frames);}
  sc68_destroy(s);s=0;++count;
}
int main(void){
  sc68_init_t init={0};init.flags.no_load_config=1;init.flags.no_save_config=1;CHECK(!sc68_init(&init));
  unsigned char buf[1024];unsigned psg[]={SC68_PSG};int rates[]={44100,48000,88200,96000,176400,192000,352800,384000};
  for(int engine=0;engine<2;++engine){CHECK(sc68_cntl(0,SC68_SET_OPT_STR,"ym-engine",engine?"pulse":"blep")>=0);
    for(int i=0;i<8;++i){int len=make_sc68(buf,2,psg,1);check_float(buf,len,rates[i],127,0,1);check_float(buf,len,rates[i],1024,0,1);
      len=make_dma_sc68(buf,0);check_float(buf,len,rates[i],127,1,0);check_float(buf,len,rates[i],1024,1,0);
      len=make_dma_sc68(buf,1);check_float(buf,len,rates[i],127,1,1);check_float(buf,len,rates[i],1024,1,1);
    }}
  sc68_shutdown();printf("%u native float render cases\n",count);return 0;
}
