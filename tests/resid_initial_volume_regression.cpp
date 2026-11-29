// Linux: same SID/reSID source list as resid_playback_regression.cpp.
// Optional arguments: PSID/DAT paths to test all subtunes at all audio settings.
#include "../src/resid_backend.h"
#include "../src/sid_memory_compat.h"
#include "../src/configurable_downsampler.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
#include <utility>

// Minimal PSID: INIT sets up voice 1 but deliberately never writes D418.
static std::vector<ubyte> fixture() {
    std::vector<ubyte> b(0x7c,0);
    b[0]='P'; b[1]='S'; b[2]='I'; b[3]='D'; b[5]=2; b[7]=0x7c;
    b[8]=0x10; b[10]=0x10; b[15]=1; b[17]=1;
    for (auto reg : {std::pair<unsigned,unsigned>{0,0}, {1,0x20},
                     {5,0}, {6,0xf0}, {4,0x21}}) {
        b.insert(b.end(),{0xa9,static_cast<ubyte>(reg.second),0x8d,
                          static_cast<ubyte>(reg.first),0xd4});
    }
    b.push_back(0x60); // INIT RTS
    b[12]=0x10; b[13]=static_cast<ubyte>(b.size()-0x7c);
    b.push_back(0x60); // PLAY RTS
    return b;
}
static void check(const std::vector<ubyte>& b, unsigned sub, AudioSettings s,
                  bool model8580, bool stereo) {
    sidTune tune(b.data(),static_cast<udword>(b.size()));
    emuEngine e; ResidPlayback resid(model8580,stereo);
    emuConfig cfg{}; e.getConfig(cfg);
    cfg.frequency=s.MixerRate(); cfg.bitsPerSample=SIDEMU_16BIT;
    cfg.sampleFormat=SIDEMU_SIGNED_PCM; cfg.channels=SIDEMU_STEREO;
    cfg.volumeControl=SIDEMU_FULLPANNING; cfg.memoryMode=MPU_BANK_SWITCHING;
    cfg.digiPlayerScans=0;
    assert(e.setConfig(cfg) && sidEmuInitializeSong(e,tune,sub));
    ConfigurableDownsampler fir(s,stereo);
    constexpr unsigned n=2048;
    std::vector<int16_t> high(n*s.oversampling*2),pcm(n*2);
    double sum=0,sq=0,count=0;
    for(unsigned k=0;k<s.sampleRate/n;++k) {
        if(k==0) assert(FillFirstSidBlockWithCompatibility(e,tune,cfg,sub,high.data(),n*s.oversampling)!=SidMemoryModeResult::RestoreFailed);
        else sidEmuFillBuffer(e,tune,high.data(),static_cast<udword>(high.size()*2));
        assert(fir.Process(high.data(),n*s.oversampling,pcm.data())==n);
        // Ignore initial analog settling; measure AC energy of the mix.
        if(k>1) for(unsigned i=0;i<n;++i) {
            double v=(int(pcm[2*i])+int(pcm[2*i+1]))/2.0;
            sum+=v; sq+=v*v; ++count;
        }
    }
    const double rms=std::sqrt(std::max(0.0,sq/count-(sum/count)*(sum/count)));
    assert(rms>20 && gResidHooks->hasSignal());
}
int main(int argc,char** argv) {
    const auto synthetic=fixture();
    for(unsigned rate:{44100u,48000u}) for(unsigned os:{2u,4u,8u})
        for(bool model:{false,true}) for(bool stereo:{false,true})
            check(synthetic,1,{rate,os},model,stereo);
    std::cout<<"24 initial-volume tests (both models, mono/stereo, six audio settings) OK\n";
    for(int i=1;i<argc;++i) {
        std::ifstream f(argv[i],std::ios::binary);
        std::vector<ubyte> b{std::istreambuf_iterator<char>(f),{}};
        assert(!b.empty());
        sidTune t(b.data(),static_cast<udword>(b.size()));
        sidTuneInfo info{}; assert(t.getInfo(info));
        for(unsigned rate:{44100u,48000u}) for(unsigned os:{2u,4u,8u}) {
            for(unsigned sub=1;sub<=info.songs;++sub)
                check(b,sub,{rate,os},info.sidModel==SIDTUNE_SIDMODEL_8580,true);
            std::cout<<argv[i]<<" "<<rate<<"/"<<os<<" "<<info.songs<<" subtunes OK"<<std::endl;
        }
    }
}
