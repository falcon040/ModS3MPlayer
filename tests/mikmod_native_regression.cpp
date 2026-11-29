#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
#define MIKMOD_STATIC
#include "../third_party/libmikmod/include/mikmod.h"
extern "C" void MikMod_PlayerScope(float*,unsigned,unsigned);
static std::vector<float> render(const std::vector<char>& b,unsigned rate,bool scope){
    md_mixfreq=rate;md_mode=DMODE_STEREO|DMODE_SOFT_MUSIC|DMODE_FLOAT|DMODE_HQMIXER|DMODE_INTERP;md_device=1;md_reverb=0;
    assert(MikMod_Init(nullptr)==0);assert(md_mixfreq==rate);
    MODULE* m=Player_LoadMem(b.data(),int(b.size()),128,0);assert(m);m->wrap=0;m->loop=0;Player_Start(m);assert(MikMod_Active());
    std::vector<float> out(2*rate/8),sc(4*(out.size()/2));
    if(scope)MikMod_PlayerScope(sc.data(),unsigned(out.size()/2),4);
    assert(VC_WriteBytes(reinterpret_cast<SBYTE*>(out.data()),ULONG(out.size()*sizeof(float)))==out.size()*sizeof(float));
    MikMod_PlayerScope(nullptr,0,0);Player_Stop();Player_Free(m);MikMod_Exit();
    unsigned fractional=0;for(float x:out){assert(std::isfinite(x)&&std::abs(x)<=1);fractional+=std::abs(x*32768-std::round(x*32768))>0.001;}
    assert(fractional>0);if(scope){std::array<float,4> peaks{};for(size_t i=0;i<sc.size();++i)peaks[i%4]=std::max(peaks[i%4],std::abs(sc[i]));for(auto x:peaks)assert(x>0.001f);}
    return out;
}
int main(int argc,char**argv){assert(argc==2);std::ifstream f(argv[1],std::ios::binary);assert(f);const std::vector<char>b{std::istreambuf_iterator<char>(f),{}};MikMod_RegisterDriver(&drv_nos);MikMod_RegisterAllLoaders();for(unsigned r:{88200u,96000u,176400u,192000u,352800u,384000u}){auto a=render(b,r,false),c=render(b,r,true);assert(a==c);std::cout<<r<<" Hz: native fractional Float32; 4 active scopes; audio bit-identical with/without scope PASS\n";}}
