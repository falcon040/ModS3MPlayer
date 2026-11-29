#include "lite/lite_codec.h"
#include "codec_support.h"
#include <filesystem>
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <memory>
int main(int argc,char**argv){bool ok=true; assert(!OpenMPTExtraNameCandidate(L"x.uni") && !OpenMPTExtraNameCandidate(L"x.apun") && !OpenMPTExtraNameCandidate(L"x.hip")); for(int i=1;i<argc;i++){std::ifstream f(argv[i],std::ios::binary); std::vector<unsigned char>b((std::istreambuf_iterator<char>(f)),{}); assert(OpenMPTExtraNameCandidate(std::filesystem::path(argv[i]).wstring()));
        for(auto create:{OpenMPTLiteCreateMOD,OpenMPTLiteCreateS3M,OpenMPTLiteCreateXM,OpenMPTLiteCreateTracker}) { auto*wrong=create(b.data(),b.size(),44100);assert(!wrong); }
        for(unsigned r:{88200u,96000u,176400u,192000u,352800u,384000u}) {auto m=std::unique_ptr<OpenMPTLiteModule,decltype(&OpenMPTLiteDestroy)>(OpenMPTLiteCreateExtended(b.data(),b.size(),r),OpenMPTLiteDestroy); if(!m){std::cout<<argv[i]<<" "<<r<<" load FAIL\n";ok=false;continue;} unsigned ch=OpenMPTLiteChannels(m.get());std::wstring type;OpenMPTLiteDescribe(m.get(),&type,[](void*p,unsigned k,const wchar_t*t){if(k==3)*static_cast<std::wstring*>(p)=t;}); auto plain=std::unique_ptr<OpenMPTLiteModule,decltype(&OpenMPTLiteDestroy)>(OpenMPTLiteCreateExtended(b.data(),b.size(),r),OpenMPTLiteDestroy); assert(plain);
        std::vector<float> pcm(8192*2),reference(8192*2);std::vector<int16_t>sc(8192*4);size_t n=OpenMPTLiteRenderFloatWithScopes(m.get(),pcm.data(),sc.data(),8192); assert(OpenMPTLiteRenderFloatWithScopes(plain.get(),reference.data(),nullptr,8192)==n);assert(std::equal(pcm.begin(),pcm.begin()+n*2,reference.begin()));double peak=0;size_t frac=0;bool finite=true;for(size_t j=0;j<n*2;j++){double x=pcm[j];finite &=std::isfinite(x);peak=std::max(peak,std::abs(x));frac+=std::abs(x*32768-std::round(x*32768))>.0001;}int s=0;for(size_t j=0;j<n*4;j++)s=std::max(s,std::abs(int(sc[j])));bool pass=finite&&peak>0&&frac&&s&&ch&&!type.empty()&&OpenMPTLiteDuration(m.get())>0;ok&=pass;std::cout<<argv[i]<<" "<<r<<" "<<std::string(type.begin(),type.end())<<" ch="<<ch<<" peak="<<peak<<" frac="<<frac<<" scope="<<s<<" "<<(pass?"PASS":"FAIL")<<"\n";}}return ok?0:1;}
