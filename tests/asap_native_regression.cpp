// Direct decoder: float detail, block continuity and scope isolation before FIR.
#include "../third_party/asap/asap.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <vector>
#include <array>
using A=std::unique_ptr<ASAP,decltype(&ASAP_Delete)>;
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){assert(argc>=2);unsigned cases=0;for(int f=1;f<argc;++f){std::filesystem::path p(argv[f]);auto name=p.filename().string();for(auto& c:name)c=char(std::tolower((unsigned char)c));auto b=read(p);auto s15=read(p.parent_path()/(p.stem().string()+".d15")),s8=read(p.parent_path()/(p.stem().string()+".d8"));
 for(int rate:{88200,96000,176400,192000,352800,384000}){
  auto open=[&](){A a(ASAP_New(),ASAP_Delete);assert(a);ASAP_SetSampleRate(a.get(),rate);assert(ASAP_LoadMemoryPair(a.get(),name.c_str(),b.data(),int(b.size()),s15.data(),int(s15.size()),s8.data(),int(s8.size())));return a;};
  auto a=open();const auto* i=ASAP_GetInfo(a.get());int ch=ASAPInfo_GetChannels(i);int first=rate==384000?0:ASAPInfo_GetDefaultSong(i),last=rate==384000?ASAPInfo_GetSongs(i):first+1;
  for(int song=first;song<last;++song){auto c=open();assert(ASAP_PlaySong(a.get(),song,-1));assert(ASAP_PlaySong(c.get(),song,-1));constexpr int n=8192;std::vector<float>x(n*ch),y(n*ch),sc(n*4);assert(ASAP_GenerateFloat(a.get(),x.data(),sc.data(),n)==n);assert(ASAP_GenerateFloat(c.get(),y.data(),nullptr,1234)==1234);assert(ASAP_GenerateFloat(c.get(),y.data()+1234*ch,nullptr,n-1234)==n-1234);assert(x==y);for(float v:x)assert(std::isfinite(v));for(float v:sc)assert(std::isfinite(v));bool detail=std::any_of(x.begin(),x.end(),[](float v){return std::abs(v*32768.f-std::round(v*32768.f))>.001f;});std::cout<<name<<" "<<rate<<" song="<<song+1<<" detail="<<detail<<" isolation and block continuity PASS\n";++cases;
   // Re-load between subsongs, since some original drivers alter their memory.
   a=open();
  }
 }
}std::cout<<cases<<" native cases PASS\n";}
