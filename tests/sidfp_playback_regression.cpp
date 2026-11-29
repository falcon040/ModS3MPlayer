// Portable adapter regression using a PCM capture sink, not a Windows audio driver.
#include "sidfp_backend.h"
#include "audio_waveout.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <filesystem>
static std::atomic_bool* stop=nullptr;
static unsigned frames=0, target=0;
static double peak=0, sum=0, stereoDifference=0;
static uint64_t scopeEnergy=0;
static unsigned scopeChannels=0;
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Open(std::wstring&) { return true; }
bool WaveOutSink::Reconfigure(AudioSettings cfg,std::wstring&) { settings_=cfg; return true; }
bool WaveOutSink::WriteFloat(const float* p,unsigned n) {
    for(unsigned i=0;i<2*n;++i){ if(!std::isfinite(p[i])) return false; peak=std::max(peak,std::abs(double(p[i])));sum+=double(p[i])*p[i]; }
    for(unsigned i=0;i<n;++i) stereoDifference+=std::abs(double(p[2*i])-p[2*i+1]);
    frames+=n; if(frames>=target) stop->store(true); return true;
}
bool WaveOutSink::Drain(){return true;}
std::wstring WaveOutSink::LastError() const {return {};}
void WaveOutSink::WriteChannelSamples(const int16_t* pcm,unsigned frames,unsigned n){scopeChannels=n;for(unsigned j=0;j<frames;++j)for(unsigned k=0;k<n;++k)scopeEnergy+=std::abs(int(pcm[4*j+k]));}
int main(int argc,char** argv){
    if(argc<2) return 2;
    bool ok=true;
    for(int i=1;i<argc;++i){
        auto path=std::filesystem::path(argv[i]).wstring();
        auto info=ReadSidFpInfo(path);
        if(!info){std::cerr<<argv[i]<<" rejected\n";ok=false;continue;}
        for(unsigned rate:{44100u,48000u}) for(unsigned os:{2u,4u,8u}) for(unsigned bits:{16u,32u}){
            AudioSettings cfg{rate,os,bits,0}; WaveOutSink sink; std::wstring error; sink.Reconfigure(cfg,error);
            std::atomic_bool cancel{false};std::atomic<uint64_t> total{0};stop=&cancel;
            frames=0;peak=sum=stereoDifference=0;scopeEnergy=0;target=rate*2;scopeChannels=0;
            bool done=PlaySidFp(path,cancel,sink,error,total,info.startSong);
            bool pass=!done&&cancel&&error.empty()&&frames>=target&&peak>0.001&&total==uint64_t(rate)*300&&scopeChannels==(info.chips==1?3u:2u)&&scopeEnergy>1000&&stereoDifference>1;
            std::cout<<argv[i]<<" "<<rate<<" "<<os<<" "<<bits<<" frames="<<frames<<" peak="<<peak<<" rms="<<std::sqrt(sum/std::max(1u,2*frames))<<" scopeChannels="<<scopeChannels<<" stereoDiff="<<stereoDifference<<" "<<(pass?"PASS":"FAIL")<<std::endl;
            if(!error.empty()) std::wcerr<<error<<L'\n';ok &=pass;
        }
    }
    return ok?0:1;
}
