// Metadata-only regression: synthetic XM 1.02/1.03/1.04, file and RAM paths.
#include "../src/instrument_names.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
using Bytes = std::vector<uint8_t>;
static void Put(Bytes& b, size_t p, uint32_t v, size_t n) {
    for (size_t i=0;i<n;++i) b.at(p+i)=static_cast<uint8_t>(v>>(8*i));
}
static void Text(Bytes& b,size_t p,const std::string& s) {
    std::copy(s.begin(),s.end(),b.begin()+p);
}
static void Pattern(Bytes& b,unsigned version) {
    const auto p=b.size(); const size_t h=version==0x102?8:9;
    b.resize(p+h+5); Put(b,p,static_cast<uint32_t>(h),4);
    Put(b,p+5,version==0x102?0:1,version==0x102?1:2);
    Put(b,p+h-2,5,2);
}
static Bytes MakeXm(unsigned version) {
    Bytes b(336); Text(b,0,"Extended Module: "); Text(b,17,"  XM test song  ");
    b[37]=0x1a; Text(b,38,"FastTracker v2.00"); Put(b,58,version,2);
    Put(b,60,276,4); Put(b,64,1,2); Put(b,68,4,2); Put(b,70,1,2);
    Put(b,72,3,2); Put(b,76,6,2); Put(b,78,125,2);
    if(version==0x104) Pattern(b,version);
    auto p=b.size(); b.resize(p+263+80); Put(b,p,263,4); Text(b,p+4,"Lead instrument");
    Put(b,p+27,2,2); Put(b,p+29,40,4);
    auto s=p+263; Put(b,s,8,4); b[s+14]=0x10; Text(b,s+18,"16bit sample");
    s+=40; Put(b,s,9,4); b[s+17]=0xad; Text(b,s+18,"ADPCM sample");
    if(version==0x104) b.resize(b.size()+8+21);
    p=b.size(); b.resize(p+29); Put(b,p,29,4); Text(b,p+4,"Empty instrument");
    p=b.size(); b.resize(p+263+40); Put(b,p,263,4); Put(b,p+27,1,2); Put(b,p+29,40,4);
    s=p+263; Put(b,s,12,4); b[s+14]=0x30; Text(b,s+18,"Stereo sample");
    if(version==0x104) b.resize(b.size()+12);
    else { Pattern(b,version); b.resize(b.size()+8+21+12); }
    return b;
}
int main(int argc,char** argv) {
    assert(argc==2);
    const auto path=std::filesystem::path(argv[1])/"xm_metadata_test.Xm";
    for(unsigned v:{0x102,0x103,0x104}) {
        const auto b=MakeXm(v);
        const std::vector<std::wstring> expected={L"Titel: XM test song", L"Tracker: FastTracker v2.00",
            L"Format: XM 1.0"+std::to_wstring(v&255), L"Kanäle: 4", L"Patterns: 1", L"Instrumente: 3",
            L"Inst. 1: Lead instrument", L"Sample 1.1: 16bit sample", L"Sample 1.2: ADPCM sample",
            L"Inst. 2: Empty instrument", L"Sample 3.1: Stereo sample"};
        for(const auto* ext:{L"test.xm",L"test.XM",L"archive/track.Xm",L"archive/track.xM"})
            assert(ReadInstrumentNamesMemory(ext,b)==expected);
        { std::ofstream f(path,std::ios::binary); f.write(reinterpret_cast<const char*>(b.data()),b.size()); assert(f.good()); }
        assert(ReadInstrumentNames(path.wstring())==expected);
        for(size_t n=0;n<b.size();++n) {
            const Bytes prefix(b.begin(),b.begin()+n);
            const auto names=ReadInstrumentNamesMemory(L"cut.xm",prefix);
            assert(names.size()<=expected.size());
            assert(std::equal(names.begin(),names.end(),expected.begin()));
        }
        auto bad=b; bad[0]='!'; assert(ReadInstrumentNamesMemory(L"bad.xm",bad).empty());
        bad=b; Put(bad,60,0xffffffff,4); assert(ReadInstrumentNamesMemory(L"bad.xm",bad).empty());
        bad=b; Put(bad,68,0,2); assert(ReadInstrumentNamesMemory(L"bad.xm",bad).empty());
        bad=b; Put(bad,72,0xffff,2); assert(ReadInstrumentNamesMemory(L"bad.xm",bad).size()==6);
        std::cout << "XM 1.0" << (v&255) << ": file, RAM, case, " << b.size() << " truncated prefixes, malformed headers OK\n";
    }
    std::filesystem::remove(path);
    auto unnamed=MakeXm(0x104); std::fill(unnamed.begin()+17,unnamed.begin()+37,0); std::fill(unnamed.begin()+38,unnamed.begin()+58,0);
    Put(unnamed,70,0,2); Put(unnamed,72,0,2); unnamed.resize(336);
    assert(ReadInstrumentNamesMemory(L"unnamed.xm",unnamed).size()==4);
    Bytes mod(1084); Text(mod,1080,"M.K."); Text(mod,20,"MOD instrument");
    assert(ReadInstrumentNamesMemory(L"test.mod",mod)==std::vector<std::wstring>{L"MOD instrument"});
    Bytes s3m(192); Text(s3m,44,"SCRM"); Put(s3m,34,1,2); Put(s3m,96,7,2); Text(s3m,160,"S3M instrument");
    assert(ReadInstrumentNamesMemory(L"test.s3m",s3m)==std::vector<std::wstring>{L"S3M instrument"});
    std::cout << "Unnamed XM, MOD and S3M metadata OK\n";
}
