// Linux integration test of the real PlaySid / PlaySidMemory adapter:
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isid -DVERSION='"1.0-pre2"' tests/fastsid_adapter_regression.cpp src/{sid_engine,resid_backend,fastsid_backend,frodo_backend}.cpp third_party/fastsid/fastsid_core.cpp third_party/frodo/frodo_sid.cpp sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp third_party/resid/{sid,voice,wave,envelope,filter8580new,dac,extfilt,pot,version}.cc -o /tmp/fastsid_adapter_regression
#include "../src/sid_engine.h"
#include "../src/audio_waveout.h"
#include "../sid/resid_hooks.h"
#include <algorithm>
#include <cmath>
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
namespace {
std::atomic_bool* stop;
std::atomic<uint64_t>* duration;
unsigned blocks, scopeFrames, active;
std::vector<int16_t> samples;
std::vector<uint8_t> load(const char* name) {
    std::ifstream f(std::string("examples/")+name,std::ios::binary);
    return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
}
}
WaveOutSink::~WaveOutSink() = default;
bool WaveOutSink::Reconfigure(AudioSettings s,std::wstring&) { settings_=s; return true; }
bool WaveOutSink::Open(std::wstring&) { assert(duration->load()>0); return true; }
bool WaveOutSink::WriteFloat(const float* pcm,unsigned n) {
    assert(n==2048 && scopeFrames==2048);
    for(unsigned i=0;i<n*2;++i) { assert(std::isfinite(pcm[i])); samples.push_back(static_cast<int16_t>(std::lround(std::clamp(pcm[i]*32768.0f,-32768.0f,32767.0f)))); }
    scopeFrames=0;
    if(++blocks==5)stop->store(true);
    return true;
}
void WaveOutSink::WriteChannelSamples(const int16_t* p,unsigned n,unsigned ch) {
    assert(ch==3 && n==2048 && scopeFrames==0); scopeFrames=n;
    for(unsigned i=0;i<n;++i) {
        assert(p[4*i+3]==0);
        for(unsigned c=0;c<3;++c) if(p[4*i+c]) ++active;
    }
}
bool WaveOutSink::Drain() { assert(false); return false; }
std::wstring WaveOutSink::LastError() const { return {}; }
int main() {
    WaveOutSink sink; std::wstring error;
    std::atomic_bool cancel{false}; std::atomic<uint64_t> frames{0}; stop=&cancel; duration=&frames;
    auto data=load("Commando_Legacy.dat"), companion=load("Commando_Legacy.sid");
    auto psid=load("Commando.sid");
    for(auto rate:{44100u,48000u})for(auto os:{2u,4u,8u})for(int mode=0;mode<3;++mode){
        assert(sink.Reconfigure({rate,os},error));
        cancel=false;frames=0;blocks=scopeFrames=active=0;samples.clear();error.clear();
        bool ok= mode==0 ? PlaySid(L"examples/Commando.sid",cancel,sink,error,frames,SidClockMode::Auto,0,SidBackend::FastSID)
            : mode==1 ? PlaySidMemory(data,cancel,sink,error,frames,SidClockMode::Auto,0,&companion,SidBackend::FastSID)
            : PlaySidMemory(psid,cancel,sink,error,frames,SidClockMode::Auto,0,nullptr,SidBackend::Sidplay);
        assert(!ok && cancel && blocks==5 && active>0 && error.empty() && !gResidHooks);
        assert(frames==uint64_t(rate)*300);
        auto mm=std::minmax_element(samples.begin(),samples.end());assert(*mm.second-*mm.first>100);
        if(mode!=2){
            bool separated=false;
            for(unsigned i=0;i<samples.size();i+=2) separated |= std::abs(int(samples[i])-int(samples[i+1]))>100;
            assert(separated);
        }
    }
    std::cout<<"Real adapter: 18 playback/cancellation cases, file and RAM, 3 scopes, legacy switching OK\n";
}
