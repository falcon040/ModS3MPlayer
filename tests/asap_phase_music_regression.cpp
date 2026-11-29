// Compare these hashes between the preceding and current ASAP core builds.
// Supply the upstream examples and optional user fixture; no music is bundled.
#include "../third_party/asap/asap.h"
#include <cassert>
#include <cmath>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <vector>
using Engine=std::unique_ptr<ASAP,decltype(&ASAP_Delete)>;
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static void hash(uint64_t& h,float f){assert(std::isfinite(f));uint32_t w;std::memcpy(&w,&f,4);h=(h^w)*1099511628211ull;}
int main(int argc,char** argv){
 assert(argc>=2);
 for(int k=1;k<argc;++k){
  std::filesystem::path path(argv[k]);auto name=path.filename().string();for(auto& c:name)c=char(std::tolower((unsigned char)c));
  auto data=read(path),s15=read(path.parent_path()/(path.stem().string()+".d15")),s8=read(path.parent_path()/(path.stem().string()+".d8"));
  {
   constexpr unsigned rate=44100,os=4;
   Engine a(ASAP_New(),ASAP_Delete);assert(a);ASAP_SetSampleRate(a.get(),rate*os);
   assert(ASAP_LoadMemoryPair(a.get(),name.c_str(),data.data(),int(data.size()),s15.data(),int(s15.size()),s8.data(),int(s8.size())));
   const auto* info=ASAP_GetInfo(a.get());int channels=ASAPInfo_GetChannels(info);assert(ASAP_PlaySong(a.get(),ASAPInfo_GetDefaultSong(info),-1));
   constexpr unsigned block=512;std::vector<float> raw(block*os*channels),scopes(block*os*4);
   uint64_t native=14695981039346656037ull,scope=native;unsigned done=0;
   while(done<rate*12){unsigned n=std::min(block,rate*12-done);assert(ASAP_GenerateFloat(a.get(),raw.data(),scopes.data(),int(n*os))==int(n*os));
    for(unsigned i=0;i<n*os*channels;++i)hash(native,raw[i]);for(unsigned i=0;i<n*os*4;++i)hash(scope,scopes[i]);done+=n;
   }
   std::cout<<name<<' '<<rate<<' '<<os<<' '<<channels<<' '<<native<<' '<<scope<<"\n";
  }
 }
}
