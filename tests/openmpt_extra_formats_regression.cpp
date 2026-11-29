#include "lite/lite_codec.h"
#include "instrument_names.h"
#include "codec_support.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <iterator>
int main(int argc,char**argv){assert(argc>1);for(int i=1;i<argc;++i){auto path=std::filesystem::path(argv[i]);std::ifstream f(path,std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto w=path.wstring();assert(MusicNameCandidate(w)&&ArchiveMemberCandidate(w)&&DefaultTrackCodec(ClassifyTrackCodec(w,false),false)==TrackerCodec::OpenMPT&&!UadeCanTry(w));auto meta=ReadInstrumentNamesMemory(w,b);assert(!meta.empty()&&meta==ReadInstrumentNames(w));assert(std::any_of(meta.begin(),meta.end(),[](auto& x){return x.find(L"Testtone")!=std::wstring::npos;}));for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){auto*m=OpenMPTLiteCreateTracker(b.data(),b.size(),rate);assert(m);std::vector<float> pcm(8192*2);std::vector<int16_t> scopes(8192*4);auto n=OpenMPTLiteRenderFloatWithScopes(m,pcm.data(),scopes.data(),8192);assert(n>0);double peak=0;unsigned fractional=0;int scope[4]{};for(size_t j=0;j<n*2;++j){assert(std::isfinite(pcm[j]));peak=std::max(peak,std::abs(double(pcm[j])));fractional+=std::abs(double(pcm[j])*32768-std::round(double(pcm[j])*32768))>0.0001;}for(size_t j=0;j<n*4;++j)scope[j%4]=std::max(scope[j%4],std::abs(int(scopes[j])));assert(peak>0&&fractional>0);assert(scope[0]&&scope[1]&&scope[2]&&scope[3]);std::cout<<path.filename().string()<<" "<<rate<<" peak="<<peak<<" fractional="<<fractional<<" scopes="<<scope[0]<<","<<scope[1]<<","<<scope[2]<<","<<scope[3]<<" PASS\n";OpenMPTLiteDestroy(m);}assert(!OpenMPTLiteCreateTracker(b.data(),3,44100));}}
