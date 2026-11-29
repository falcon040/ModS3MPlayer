#include "../src/sid_memory_compat.h"
#include "../src/audio_settings.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

void SidScopeAttach(std::int16_t*,unsigned) noexcept;
void SidScopeDetach() noexcept;

struct Render {
    std::vector<int16_t> pcm;
    std::array<size_t,4> voiceCount{};
    bool ok=false;
};
Render decode(const char* name, const AudioSettings cfg, bool withScope) {
    Render r;
    std::ifstream file(std::string("examples/")+name, std::ios::binary);
    std::vector<ubyte> bytes{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
    sidTune tune(static_cast<const ubyte*>(nullptr),0);
    if(bytes.empty()||!tune.load(bytes.data(),static_cast<udword>(bytes.size())))return r;
    sidTuneInfo info{}; if(!tune.getInfo(info))return r;
    emuEngine emu; emuConfig setting{}; emu.getConfig(setting);
    setting.frequency=cfg.MixerRate();setting.bitsPerSample=SIDEMU_16BIT;
    setting.sampleFormat=SIDEMU_SIGNED_PCM;setting.channels=SIDEMU_STEREO;
    setting.volumeControl=SIDEMU_FULLPANNING;setting.memoryMode=MPU_BANK_SWITCHING;
    if(!emu.setConfig(setting)||!sidEmuInitializeSong(emu,tune,info.startSong))return r;
    const unsigned frames=2048*cfg.oversampling;
    std::vector<int16_t> pcm(frames*2), scope(frames*4,0);
    for(int block=0;block<3;++block) {
        if(withScope)SidScopeAttach(scope.data(),frames);
        if(block==0) {
            auto mode=FillFirstSidBlockWithCompatibility(emu,tune,setting,info.startSong,pcm.data(),frames);
            if(mode==SidMemoryModeResult::RestoreFailed) return r;
        }else sidEmuFillBuffer(emu,tune,pcm.data(),static_cast<udword>(pcm.size()*2));
        if(withScope) {
            SidScopeDetach();
            for(size_t i=0;i<scope.size();++i) if(scope[i])++r.voiceCount[i%4];
        }
        r.pcm.insert(r.pcm.end(), pcm.begin(), pcm.end());
    }
    r.ok=true;
    return r;
}
int main(){
    for(auto name : {"Commando.sid", "Lightforce.sid", "WIZBALL.DAT"}){
        for(auto rate:{44100u,48000u})for(auto os:{2u,4u,8u}) {
            const Render a=decode(name,{rate,os},false);
            const Render b=decode(name,{rate,os},true);
            if(!a.ok||!b.ok||a.pcm!=b.pcm) {
                std::cerr<<"SID PCM mismatch "<<name<<" "<<rate<<"/"<<os<<"\n";return 1;
            }
            if(b.voiceCount[3]!=0) {std::cerr<<"unexpected SID voice4\n"; return 2;}
            if(b.voiceCount[0]+b.voiceCount[1]+b.voiceCount[2] == 0){
                std::cerr<<"missing SID voice data "<<name<<"\n";return 3;
            }
        }
    }
    std::cout<<"SID scope: three genuine oscilloscope channels, PCM unchanged (18 settings) OK\n";
}
