// Regression for VGM command 0x31: standalone AY and linked YM2203 SSG.
#include "../third_party/libvgm/player/vgmplayer.hpp"
#include "../third_party/libvgm/utils/MemoryLoader.h"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

static void put32(std::vector<UINT8>& b, size_t p, UINT32 n) {
    for (unsigned i=0; i<4; ++i) b[p+i]=UINT8(n>>(i*8));
}
static void run(bool linked, UINT8 mask) {
    std::vector<UINT8> b(0x100);
    b[0]='V'; b[1]='g'; b[2]='m'; b[3]=' ';
    put32(b,8,0x171); put32(b,0x34,0x100-0x34);
    put32(b,linked?0x44:0x74,linked?4000000:2000000);
    put32(b,0x18,8192);
    const UINT8 reg=linked?0x55:0xa0;
    for (auto v : {UINT8(0x31),UINT8(mask|(linked?0x40:0)),reg,UINT8(0),UINT8(64),reg,UINT8(1),UINT8(0),reg,UINT8(7),UINT8(0x3e),reg,UINT8(8),UINT8(15),UINT8(0x61),UINT8(0),UINT8(32),UINT8(0x66)}) b.push_back(v);
    put32(b,4,UINT32(b.size()-4));
    std::unique_ptr<DATA_LOADER,decltype(&DataLoader_Deinit)> loader(MemoryLoader_Init(b.data(),UINT32(b.size())),DataLoader_Deinit);
    assert(loader && !DataLoader_Load(loader.get()));
    VGMPlayer p; p.SetSampleRate(44100);
    assert(!p.LoadFile(loader.get()) && !p.Start());
    std::vector<WAVE_32BS> samples(4096);
    assert(p.Render(UINT32(samples.size()),samples.data())==samples.size());
    uint64_t l=0,r=0;
    for(const auto& s:samples){l+=s.L<0?-int64_t(s.L):s.L;r+=s.R<0?-int64_t(s.R):s.R;}
    std::cout<<(linked?"YM2203 SSG":"AY8910")<<" mask="<<unsigned(mask)<<" L="<<l<<" R="<<r<<std::endl;
    if(mask==0x15)assert(l>0&&r==0);else assert(r>0&&l==0);
    p.Stop();p.UnloadFile();
}
int main(){for(bool linked:{false,true})for(UINT8 mask:{UINT8(0x15),UINT8(0x2a)})run(linked,mask);}
