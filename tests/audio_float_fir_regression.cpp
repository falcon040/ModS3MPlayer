#include "../src/configurable_downsampler.h"
#include "../src/tracker_oversampling.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
int main(){
    for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u}){
        AudioSettings cfg{rate,os,bits};ConfigurableDownsampler full(cfg),chunk(cfg),from16(cfg),fromFloat(cfg);
        assert(full.Taps()==(os==2?81u:os==4?321u:1281u));
        constexpr unsigned frames=16384;std::vector<float> input(frames*2),a(frames*2),b(frames*2);
        std::vector<int16_t> i16(frames*2);
        for(unsigned i=0;i<frames;++i){input[2*i]=std::sin(i*0.11f)*1e-6f; input[2*i+1]=std::cos(i*0.14f)*0.8f;i16[2*i]=static_cast<int16_t>(static_cast<int>(i%113)-56);i16[2*i+1]=-i16[2*i];}
        size_t produced=full.Process(input.data(),frames,a.data()),count=0;
        for(unsigned i=0;i<frames;){unsigned n=std::min(173u,frames-i);count+=chunk.Process(input.data()+i*2,n,b.data()+count*2);i+=n;}
        assert(count==produced && std::equal(a.begin(),a.begin()+2*count,b.begin()));
        bool subLsb=false;for(size_t i=0;i<count;++i)subLsb|=std::abs(a[2*i])>1e-9f && std::abs(a[2*i])<1.0f/32768;
        assert(subLsb);
        for(size_t i=0;i<input.size();++i)input[i]=i16[i]/32768.0f;
        assert(from16.Process(i16.data(),frames,a.data())==produced);
        assert(fromFloat.Process(input.data(),frames,b.data())==produced && a==b);
        Tracker4xOutput tracker(cfg);std::vector<float> out;
        auto write=[&](const float* p,unsigned n){assert(n<=2048);out.insert(out.end(),p,p+2*n);return true;};
        for(unsigned i=0;i<frames;){auto n=std::min(1024u,frames-i);assert(tracker.PushFloat(reinterpret_cast<const unsigned char*>(input.data()+2*i),n*8,write));i+=n;}
        assert(tracker.FlushFloat(write));assert(out.size()==produced*2 && std::equal(out.begin(),out.end(),b.begin()));
    }
    AudioSettings uade{44100,4,16,8};assert(uade.MixerRate()==176400 && ConfigurableDownsampler(uade).Taps()==641);
    std::cout<<"12 float FIR combinations; sub-LSB precision, split-block equivalence, normalization, tracker staging and UADE Ultra cap OK\n";
}
