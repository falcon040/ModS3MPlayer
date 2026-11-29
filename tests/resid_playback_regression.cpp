// Build (Linux) from project root:
// g++ -std=c++17 -O2 -Isid -DVERSION='"1.0-pre2"' tests/resid_playback_regression.cpp src/resid_backend.cpp sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp third_party/resid/{sid,voice,wave,envelope,filter8580new,dac,extfilt,pot,version}.cc -o /tmp/resid_playback_regression
#include "../src/resid_backend.h"
#include "../src/sid_memory_compat.h"
#include "../src/configurable_downsampler.h"
#include <array>
#include "../src/stereo_mono_mix.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
void SidScopeAttach(std::int16_t*, unsigned) noexcept;
void SidScopeDetach() noexcept;

static std::vector<ubyte> load(const char* name) {
    std::ifstream f(std::string("examples/")+name, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
struct Result { std::vector<int16_t> pcm; std::array<unsigned,4> activity{}; SidMemoryModeResult mode{}; };
static Result decode(const char* file, AudioSettings settings, bool model8580, bool scopes, bool resid, bool stereo = true) {
    auto bytes = load(file);
    assert(!bytes.empty());
    sidTune tune(static_cast<const ubyte*>(nullptr),0);
    if (std::string(file)=="Commando_Legacy.dat") {
        auto info=load("Commando_Legacy.sid"); const auto n=info.size(); info.push_back(0);
        assert(tune.loadPaired(bytes.data(),static_cast<udword>(bytes.size()),info.data(),static_cast<udword>(n),true));
    } else assert(tune.load(bytes.data(),static_cast<udword>(bytes.size())));
    sidTuneInfo info{}; assert(tune.getInfo(info));
    emuEngine emu; emuConfig cfg{}; emu.getConfig(cfg);
    cfg.frequency=settings.MixerRate(); cfg.bitsPerSample=SIDEMU_16BIT;
    cfg.sampleFormat=SIDEMU_SIGNED_PCM; cfg.channels=SIDEMU_STEREO;
    cfg.volumeControl=SIDEMU_FULLPANNING; cfg.memoryMode=MPU_BANK_SWITCHING;
    std::unique_ptr<ResidPlayback> backend;
    if(resid){cfg.digiPlayerScans=0;backend=std::make_unique<ResidPlayback>(model8580, stereo);}
    assert(emu.setConfig(cfg)&&sidEmuInitializeSong(emu,tune,info.startSong));
    ConfigurableDownsampler filter(settings, resid && stereo);
    constexpr unsigned frames=2048; const unsigned highFrames=frames*settings.oversampling;
    std::vector<int16_t> high(highFrames*2),scope(highFrames*4),out(frames*2);
    Result r;
    for(int block=0;block<5;++block){
        if(scopes)SidScopeAttach(scope.data(),highFrames);
        if(block==0) {
            r.mode=FillFirstSidBlockWithCompatibility(emu,tune,cfg,info.startSong,high.data(),highFrames);
            assert(r.mode!=SidMemoryModeResult::RestoreFailed);
        } else sidEmuFillBuffer(emu,tune,high.data(),static_cast<udword>(high.size()*2));
        if(scopes){SidScopeDetach();for(size_t i=0;i<scope.size();++i)if(scope[i])++r.activity[i%4];}
        assert(filter.Process(high.data(),highFrames,out.data())==frames);
        if(resid && !stereo) for(unsigned i=0;i<frames;++i) assert(out[2*i]==out[2*i+1]);
        r.pcm.insert(r.pcm.end(),out.begin(),out.end());
    }
    return r;
}
static void verifyStereo(const Result& stereo, const Result& mono) {
    assert(stereo.pcm.size() == mono.pcm.size());
    auto mixed = stereo.pcm;
    stereo_mono_mix::Apply(reinterpret_cast<char*>(mixed.data()), mixed.size()*2, 100);
    assert(mixed == mono.pcm);
    bool separated = false;
    for (size_t i=0;i<stereo.pcm.size();i+=2)
        separated |= std::abs(int(stereo.pcm[i])-int(stereo.pcm[i+1])) > 100;
    assert(separated);
}
int main(){
    for(auto name:{"Commando.sid","Lightforce.sid","WIZBALL.DAT","Commando_PSID.dat","Commando_Legacy.dat"}) {
        for(auto rate:{44100u,48000u})for(auto os:{2u,4u,8u}) {
            auto a=decode(name,{rate,os},false,true,true);
            auto b=decode(name,{rate,os},false,false,true);
            assert(a.pcm==b.pcm);
            if(std::string(name)=="WIZBALL.DAT") assert(a.mode==SidMemoryModeResult::TransparentRom);
            verifyStereo(a, decode(name,{rate,os},false,false,true,false));
            assert(a.activity[3]==0);
            assert(a.activity[0]+a.activity[1]+a.activity[2]>0);
            auto mm=std::minmax_element(a.pcm.begin(),a.pcm.end());assert(*mm.second-*mm.first>100);
            assert(!gResidHooks);
            std::cout<<name<<" "<<rate<<"/"<<os<<" scope="<<a.activity[0]<<","<<a.activity[1]<<","<<a.activity[2]<<" mode="<<int(a.mode)<<"\n";
        }
    }
    for(auto rate:{44100u,48000u})for(auto os:{2u,4u,8u}) {
        auto a=decode("Commando.sid",{rate,os},false,true,true);
        auto b=decode("Commando.sid",{rate,os},true,true,true);
        auto c=decode("Commando.sid",{rate,os},true,false,true);
        auto d=decode("Commando.sid",{rate,os},false,true,false);
        assert(a.pcm!=b.pcm && b.pcm==c.pcm && a.pcm!=d.pcm && !gResidHooks);
        verifyStereo(b, decode("Commando.sid",{rate,os},true,false,true,false));
        assert(b.activity[0]+b.activity[1]+b.activity[2]>0 && b.activity[3]==0);
        auto mm=std::minmax_element(b.pcm.begin(),b.pcm.end());
        assert(*mm.second-*mm.first>100);
        std::cout<<"MOS8580 "<<rate<<"/"<<os<<" scope isolation OK\n";
    }
    std::cout<<"reSID PSID/DAT matrix, stereo/bit-exact mono, scope isolation, both models, Sidplay switch OK\n";
}
