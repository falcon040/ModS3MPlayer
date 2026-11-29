#include "configurable_downsampler.h"
#include <iostream>
#include <vector>
#include <cassert>
#include <cmath>
int main(){unsigned count=0;for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned qual:{4u,5u,6u,7u})for(unsigned phase:{0u,25u,50u}){
AudioSettings s{rate,os,32};s.resampler=1;s.soxrQuality=qual;s.soxrPhase=phase;
ConfigurableDownsampler f(s);std::vector<float> all;unsigned n=rate/3*os+os-1;std::vector<float> in(n*2);for(unsigned i=0;i<n;++i)in[i*2]=in[i*2+1]=.25f*std::sin(6.283185307179586*997*i/s.MixerRate());size_t off=0;while(off<n){unsigned frames=std::min<unsigned>(n-off, 1001+off%1009);std::vector<float> out(2*(frames/os+2));size_t got=f.Process(in.data()+2*off,frames,out.data());size_t want=(off+frames)/os-off/os;if(got!=want){std::cerr<<rate<<' '<<os<<' '<<qual<<' '<<phase<<" fail at "<<off<<' '<<got<<' '<<want<<'\n';return 1;}auto* stream=SoxrStream::Active();assert(stream);auto skip=stream->SkipPrefix(got);all.insert(all.end(),out.begin()+2*skip,out.begin()+2*got);off+=frames;}
assert(SoxrStream::Active()->Finish([&](const float*p,unsigned n){all.insert(all.end(),p,p+2*n);return true;}));assert(all.size()==2*(n/os));for(auto v:all)assert(std::isfinite(v));double sq=0;for(unsigned j=500;j+500<n/os;++j)sq+=all[j*2]*all[j*2];assert(sq>0);++count;
}std::cout<<count<<" SoXR combinations pass\n";}
