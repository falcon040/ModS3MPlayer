/* Verify the opt-in BLEP A/B/C stereo extension without changing mono or DMA. */
#define main sc68_legacy_smoke_main
#include "smoke.c"
#undef main
#include <math.h>
static unsigned count;
static void render_track(unsigned char *buf,int len,int rate,int enabled,int split,float *dst,int *frames){
  sc68_create_t cfg={0};cfg.sampling_rate=rate;s=sc68_create(&cfg);CHECK(s);
  CHECK(!sc68_cntl(s,SC68_SET_PCM,SC68_PCM_F32));CHECK(!sc68_cntl(s,SC68_SET_PSG_STEREO,enabled));
  CHECK(!sc68_cntl(s,SC68_SET_SINGLE_TRACK,1));CHECK(!sc68_load_mem(s,buf,len));
  CHECK(!sc68_play(s,1,1));CHECK(sc68_process(s,0,0)!=SC68_ERROR);
  CHECK(sc68_cntl(s,SC68_SET_PSG_STEREO,!enabled)<0);
  *frames=0;
  for(;;){float pcm[2050];int n=split;pcm[2*split]=pcm[2*split+1]=123.0f;
    int r=sc68_process(s,pcm,&n);CHECK(r!=SC68_ERROR);CHECK(n>=0&&n<=split);
    CHECK(pcm[2*split]==123.0f&&pcm[2*split+1]==123.0f);CHECK(*frames+n<rate);
    memcpy(dst+2*(*frames),pcm,2*(size_t)n*sizeof(float));*frames+=n;
    if(r&(SC68_END|SC68_CHANGE))break;
    CHECK(n>0);
  }
  sc68_destroy(s);s=0;
}
int main(void){
  sc68_init_t init={0};init.flags.no_load_config=1;init.flags.no_save_config=1;CHECK(!sc68_init(&init));
  int rates[]={44100,48000,88200,96000,176400,192000,352800,384000};
  float *a=malloc(2*384000*sizeof(float)),*b=malloc(2*384000*sizeof(float)),*c=malloc(2*384000*sizeof(float));CHECK(a&&b&&c);
  unsigned char buf[1024];unsigned psg[]={SC68_PSG};
  for(int e=0;e<2;++e){CHECK(sc68_cntl(0,SC68_SET_OPT_STR,"ym-engine",e?"pulse":"blep")>=0);
  for(int k=0;k<8;++k){int rate=rates[k];
    for(int fixture=0;fixture<5;++fixture){
      int len;
      if(fixture<3){ /* single voice A, B or C, using the original fixture */
        code[12+2]=2*fixture;code[22+2]=2*fixture+1;
        code[32+4]=(unsigned char)(0x3f^(1<<fixture));code[42+2]=8+fixture;
        len=make_sc68(buf,2,psg,1);
        code[12+2]=0;code[22+2]=1;code[32+4]=0x3e;code[42+2]=8;
      }else len=make_dma_sc68(buf,fixture==4);
      int n,m,z;render_track(buf,len,rate,0,127,a,&n);render_track(buf,len,rate,1,127,b,&m);render_track(buf,len,rate,1,1024,c,&z);
      CHECK(n==m&&m==z&&n>rate/4);CHECK(!memcmp(b,c,2*(size_t)n*sizeof(float)));
      double el=0,er=0,side=0;
      for(int i=0;i<n;++i){double l=b[2*i],r=b[2*i+1];CHECK(isfinite(l)&&isfinite(r));
        CHECK(fabs((l+r)*0.5-((double)a[2*i]+a[2*i+1])*0.5)<2e-7);
        el+=l*l;er+=r*r;side+=(l-r)*(l-r);}
      if(e||fixture==1||fixture==3)CHECK(!memcmp(a,b,2*(size_t)n*sizeof(float)));
      else {CHECK(side>0);if(fixture==0)CHECK(el>er*1.1);if(fixture==2)CHECK(er>el*1.1);}
      ++count;
    }
  }}
  free(a);free(b);free(c);sc68_shutdown();printf("%u stereo regression configurations\n",count);return 0;
}
