// Real NSP and OpenMPT tracker playback into the new float FIFO interface.
// Link with the reduced OpenMPT static library, nsp/*.c, src/{player_engine,
// openmpt_codec,mod_validation,s3m_validation}.cpp and mock_winmm headers.
#include "../src/player_engine.h"
#include "../src/openmpt_codec.h"
#include "../src/audio_waveout.h"
#include "../src/configurable_downsampler.h"
#include "../third_party/openmpt/lite/lite_codec.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
extern "C" {
#include "dacio.h"
#include "inst.h"
#include "playnote.h"
#include "hirev.h"
#include "mem.h"
}
namespace {
std::atomic_bool* stop;
uint64_t frames,scoped;
bool fractional, nonzero;
std::vector<uint8_t> read(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int rawCapture(const unsigned char* data,unsigned bytes,void* user){
    assert(bytes%8==0);
    auto& out=*static_cast<std::vector<float>*>(user);
    const auto old=out.size();out.resize(old+bytes/4);std::memcpy(out.data()+old,data,bytes);return 0;
}
}
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Reconfigure(AudioSettings s,std::wstring&){settings_=s;return true;}
bool WaveOutSink::Open(std::wstring&){return true;}
bool WaveOutSink::WriteFloat(const float* p,unsigned n){
    assert(n>0 && n<=2048);frames+=n;
    for(unsigned i=0;i<2*n;++i){assert(std::isfinite(p[i]));nonzero|=p[i]!=0;const float v=p[i]*32768.0f;fractional|=std::abs(v-std::round(v))>1e-4f;}
    if(frames>=8192)stop->store(true);
    return true;
}
void WaveOutSink::WriteChannelSamples(const int16_t*,unsigned n,unsigned ch){assert(ch>=1&&ch<=4);scoped+=n;}
bool WaveOutSink::Drain(){return true;}
std::wstring WaveOutSink::LastError()const{return {};}
int main(){
    // A sub-16-bit native NSP signal, not upconverted PCM16.
    std::vector<float> raw;const i31 mix[]={1,-1,2,-2};
    dacioSetCallbacks(rawCapture,&raw,nullptr,nullptr);dacioConf();dacioSetFloatOutput(1);dacioGlobalVol(1);dacioIncomingBuf(mix);dacioIncomingBufLen(2);dacioOut();dacioFlush();
    assert(raw.size()==4&&raw[0]>0&&raw[0]<1.0f/32768&&raw[0]==-raw[1]);
    // Slowest permitted tempo at the highest clock: old 176400-Hz allocation was too small.
    dacioSetCallbacks(nullptr,nullptr,nullptr,nullptr);dacioConf();dacioSetCountingOnly(1);playNoteInit();playNoteSetOutRate(384000);playNoteSetTempo(32);instHirevEraseBuf();instHirevFlushBuf();assert(dacioFramesCounted()==30000);memSongFree();memPermFree();
    WaveOutSink sink;std::wstring error;std::atomic_bool cancel{false};std::atomic<uint64_t> duration{0};stop=&cancel;
    unsigned cases=0;
    for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u}){
        for(const char* path:{"examples/test.mod","examples/demo.s3m","examples/FT2_four_channels_test.xm","tests/fixtures/7rsi_rise_up_15sample.mod"}){
            auto bytes=read(path);assert(!bytes.empty());
            for(bool openmpt:{false,true}){
                if(!openmpt && std::string(path).find(".xm")!=std::string::npos)continue;
                assert(sink.Reconfigure({rate,os,32},error));cancel=false;duration=0;frames=scoped=0;nonzero=fractional=false;error.clear();
                bool ok=openmpt?PlayOpenMPTMemory(bytes,cancel,sink,error,duration):PlayModuleMemory(bytes,cancel,sink,error,duration);
                assert(error.empty() && (ok||cancel) && duration>0 && frames>0 && nonzero && fractional);
                assert(scoped>=frames);++cases;
            }
        }
    }
    // Prove OpenMPT's native rendering has sub-16-bit detail *before* the FIR,
    // and the visualization tap does not change PCM.
    for(unsigned mixerRate:{88200u,176400u,352800u,96000u,192000u,384000u}){
        for(const char* path:{"examples/test.mod","examples/demo.s3m","examples/FT2_four_channels_test.xm"}){
            auto bytes=read(path);auto name=std::string(path);auto create=name.find(".s3m")!=std::string::npos?OpenMPTLiteCreateS3M:name.find(".xm")!=std::string::npos?OpenMPTLiteCreateXM:OpenMPTLiteCreateMOD;
            auto* a=create(bytes.data(),bytes.size(),mixerRate);auto* b=create(bytes.data(),bytes.size(),mixerRate);assert(a&&b);
            std::vector<float> x(8192),y(8192);std::vector<int16_t> scope(4096*4);bool detail=false;
            for(unsigned block=0;block<16;++block){auto n=OpenMPTLiteRenderFloatWithScopes(a,x.data(),scope.data(),4096);auto m=OpenMPTLiteRenderFloatWithScopes(b,y.data(),nullptr,4096);assert(n==m&&std::equal(x.begin(),x.begin()+2*n,y.begin()));for(size_t i=0;i<n*2;++i){float v=x[i]*32768.0f;detail|=std::abs(v-std::round(v))>1e-4f;}if(!n)break;}
            assert(detail);OpenMPTLiteDestroy(a);OpenMPTLiteDestroy(b);
        }
    }
    std::cout<<cases<<" real tracker adapter cases, 18 OpenMPT native float/scope cases and NSP sub-LSB/slow-tempo safety OK\n";
}
