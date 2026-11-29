// Portable reference tests. BS2B comparison requires libbs2b only for this test.
#include "audio_dsp.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>
#ifdef TEST_REFERENCE_BS2B
extern "C" {void* bs2b_open();void bs2b_close(void*);void bs2b_set_srate(void*,unsigned);void bs2b_set_level_feed(void*,int);void bs2b_set_level_fcut(void*,int);void bs2b_cross_feed_f(void*,float*,int);}
#endif
int main(){unsigned cases=0;for(unsigned rate:{44100u,48000u}) {
    std::vector<float> src(8192);for(size_t i=0;i<src.size()/2;++i){src[2*i]=float(.12*sin(i*.1)+.04*cos(i*.9));src[2*i+1]=float(.17*cos(i*.17));}
    audio_dsp::Settings s;audio_dsp::Processor p;auto x=src;p.Apply(x.data(),4096,rate,s);assert(x==src);++cases;
    for(int intensity:{1,10,25,30}) {p.Reset();x=src;s.crystal=intensity;p.Apply(x.data(),4096,rate,s);for(size_t i=0;i<x.size();++i){double expected=src[i]+intensity/10.*(double(src[i])-(i<2?0.:src[i-2]));assert(std::abs(x[i]-expected)<3e-7);}++cases;}s.crystal=0;
    // Clamp both direct settings and the actual processing path.
    for(int invalid:{-1,31,100}) {
        audio_dsp::Settings raw;raw.crystal=invalid;auto bounded=raw;bounded.Validate();
        assert(bounded.crystal==(invalid<0?0:30));
        p.Reset();x=src;p.Apply(x.data(),4096,rate,raw);
        audio_dsp::Processor reference;auto y=src;reference.Apply(y.data(),4096,rate,bounded);
        assert(x==y);++cases;
    }
    for(int band=0;band<10;++band)for(int gain:{-12,6,12}){p.Reset();x=src;s.equalizer=true;s.bands={};s.bands[band]=gain;p.Apply(x.data(),4096,rate,s);const double theta=6.283185307179586*audio_dsp::Frequencies[band]/rate,t=tan(theta*1.224744871391589/2),c=(1-t)/(1+t),a=(1+c)*cos(theta),b=-c,k=(1-c)/2,g=pow(10.,gain/20.)-1;double w1[2]={},w2[2]={};for(size_t i=0;i<x.size();++i){int j=i%2;double w=src[i]*k+w1[j]*a+w2[j]*b;assert(std::abs(x[i]-(src[i]+g*(w-1.005*w2[j])))<3e-7);w2[j]=w1[j];w1[j]=w;}++cases;}s.equalizer=false;s.bands={};
    for(int feed:{10,45,60,95,150})for(int cutoff:{300,650,700,2000}){p.Reset();x=src;s.bauer=true;s.feed=feed;s.cutoff=cutoff;p.Apply(x.data(),4096,rate,s);for(float f:x)assert(std::isfinite(f));
#ifdef TEST_REFERENCE_BS2B
        auto ref=src;void* h=bs2b_open();assert(h);bs2b_set_srate(h,rate);bs2b_set_level_feed(h,feed);bs2b_set_level_fcut(h,cutoff);bs2b_cross_feed_f(h,ref.data(),4096);bs2b_close(h);double maxerr=0;for(size_t i=0;i<x.size();++i)maxerr=std::max(maxerr,std::abs(double(x[i])-ref[i]));if(maxerr>1e-6){std::cerr<<rate<<" "<<feed<<" "<<cutoff<<" err="<<maxerr<<'\n';return 1;}
#endif
        ++cases;}
    s.bauer=true;s.equalizer=true;s.bands={2,-3,0,1,0,-1,2,0,1,0};s.crystal=15;s.preamp=-6;p.Reset();x=src;p.Apply(x.data(),4096,rate,s);audio_dsp::Processor q;auto y=src;for(unsigned pos=0;pos<4096;){unsigned n=std::min(113u,4096-pos);q.Apply(y.data()+2*pos,n,rate,s);pos+=n;}assert(x==y);++cases;
    audio_dsp::Settings bypass;q.Apply(y.data(),4096,rate,bypass);y=src;q.Apply(y.data(),4096,rate,bypass);assert(y==src);++cases;
}std::cout<<cases<<" DSP reference / bypass / block-invariance cases OK\n";}
