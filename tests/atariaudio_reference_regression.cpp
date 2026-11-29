// External reference files only: Intensity_200hz.sndh, Thunderdome.sndh,
// Lethal_Xcess_(STe).sndh. No copyrighted test music is bundled.
#include "../third_party/atariaudio/src/AtariAudioRenderer.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <vector>
using Renderer=std::unique_ptr<AtariAudioRenderer,decltype(&AtariAudioRenderer::Destroy)>;
static uint64_t hashSample(uint64_t h,int16_t value){
    const uint16_t u=uint16_t(value);
    h=(h^uint8_t(u))*1099511628211ull;
    return (h^uint8_t(u>>8))*1099511628211ull;
}
int main(int argc,char** argv){
    if(argc!=4){std::cerr<<"Usage: reference_test Intensity_200hz.sndh Thunderdome.sndh Lethal_Xcess_(STe).sndh\n";return 1;}
    // FNV-1a fingerprints of the actual STE Extended archive's 10-second
    // native mono renders, each sample rounded after multiplication by 0.8.
    const uint64_t reference[]={0x472ede18867e71abull,0x51800f2232dab834ull};
    for(int arg=1;arg<4;++arg){
        std::ifstream f(argv[arg],std::ios::binary);
        std::vector<char> data((std::istreambuf_iterator<char>(f)),{});assert(!data.empty());
        for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
            auto make=[&](){Renderer r(AtariAudioRenderer::Create(data.data(),uint32_t(data.size()),rate),&AtariAudioRenderer::Destroy);assert(r&&r->GetSongInfo().ym2149Clock==2000000);assert(r->InitSubSong(r->GetSongInfo().defaultSubsong,true));return r;};
            auto stereo=make(),mono=make();std::vector<int16_t> lr(rate*2),m(rate);std::vector<uint32_t> vis(rate);
            uint64_t hash=14695981039346656037ull;unsigned rails=0,peak=0,dma=0;bool side=false;unsigned monoError=0;
            for(int sec=0;sec<10;++sec){
                stereo->AudioRenderStereo(lr.data(),rate,vis.data());mono->AudioRender(m.data(),rate);assert(stereo->IsRunning()&&mono->IsRunning());
                for(unsigned i=0;i<rate;++i){
                    hash=hashSample(hash,m[i]);
                    const int l=lr[2*i],r=lr[2*i+1];side|=l!=r;
                    peak=std::max({peak,unsigned(std::abs(l)),unsigned(std::abs(r))});
                    rails+=(l==32767||l==-32768)+(r==32767||r==-32768);
                    monoError=std::max(monoError,unsigned(std::abs(l+r-2*int(m[i]))));
                    dma+=(vis[i]>>24)!=0;
                }
            }
            assert(peak&&side&&monoError<=2&&rails==0);
            if(arg<3&&rate==176400){assert(hash==reference[arg-1]);}
            std::cout<<(arg==1?"Intensity":arg==2?"Thunderdome":"Lethal Xcess")<<" "<<rate<<" Hz peak="<<peak<<" rails="<<rails<<" stereo="<<side<<" DMA visual frames="<<dma<<" mono sum error="<<monoError<<" hash="<<std::hex<<hash<<std::dec;
            if(arg<3&&rate==176400)std::cout<<" F reference MATCH";std::cout<<'\n';
        }
    }
}
