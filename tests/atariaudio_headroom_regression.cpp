// Native SNDH PCM16 before the common Float32 FIR. Pass Intensity and Lethal Xcess.
// Define ATARI_HEADROOM_BASELINE to report the unmodified mixer's values.
#include "../third_party/atariaudio/src/AtariAudioRenderer.h"
#include "../third_party/atariaudio/src/SteDac.h"
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <vector>
int main(int argc,char** argv){
    if(argc!=3){std::cerr<<"Usage: test Intensity_200hz.sndh Lethal_Xcess_(STe).sndh\n";return 1;}
#ifndef ATARI_HEADROOM_BASELINE
    SteDac mix;mix.Reset(176400);int16_t lr[2],mono;
    // Old side limiter clipped this example. New common gain leaves both signals intact.
    mix.Mix(24000,12000,0,0,lr,mono);
    assert(lr[0]==28800 && lr[1]==9600 && mono==19200);
#endif
    for(int arg=1;arg<argc;++arg){
        std::ifstream f(argv[arg],std::ios::binary);
        std::vector<char> data((std::istreambuf_iterator<char>(f)),{});
        assert(!data.empty());
        for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
            std::unique_ptr<AtariAudioRenderer,decltype(&AtariAudioRenderer::Destroy)> r(
                AtariAudioRenderer::Create(data.data(),uint32_t(data.size()),rate),&AtariAudioRenderer::Destroy);
            assert(r && r->InitSubSong(r->GetSongInfo().defaultSubsong,true));
            std::vector<int16_t> pcm(rate*2);unsigned rails=0,peak=0;bool stereo=false;
            for(int sec=0;sec<10;++sec){
                r->AudioRenderStereo(pcm.data(),rate,nullptr);assert(r->IsRunning());
                for(unsigned i=0;i<pcm.size();++i){int v=pcm[i];peak=std::max(peak,unsigned(std::abs(v)));rails+=v==32767||v==-32768;}
                for(unsigned i=0;i<pcm.size();i+=2)stereo|=pcm[i]!=pcm[i+1];
            }
            assert(peak>0 && stereo);
            std::cout<<(arg==1?"Intensity":"Lethal Xcess")<<" "<<rate<<" Hz peak="<<peak<<" rails="<<rails<<" stereo="<<stereo<<std::endl;
#ifndef ATARI_HEADROOM_BASELINE
            if(arg==1)assert(rails==0);
#endif
        }
    }
}
