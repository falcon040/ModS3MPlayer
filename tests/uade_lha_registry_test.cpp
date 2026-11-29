// Portable LHA candidate regression with a mock native decoder:
// g++ -std=c++17 tests/uade_lha_registry_test.cpp src/tfmx_archive.cpp src/tfmx_lha.cpp -o lha_registry_test
#include "../src/tfmx_archive.h"
#include "../src/fc_engine.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <chrono>
bool ProbeAmigaMemory(const std::vector<uint8_t>& bytes, AmigaTuneInfo& info) {
    info = {};
    if (bytes.empty() || bytes.front() != 42) return false;
    info.songs=1; info.format=L"Native test"; return true;
}
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>& m, const std::vector<uint8_t>& s) {
    auto p=m; p.insert(p.end(),s.begin(),s.end()); return p;
}
void Put32(std::vector<uint8_t>& h,size_t at,uint32_t n) {
    for(unsigned i=0;i<4;++i) h[at+i]=uint8_t(n>>(i*8));
}
void Add(std::vector<uint8_t>& archive,const std::string& name,const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> h(24+name.size(),0);
    h[0]=static_cast<uint8_t>(h.size()-2);
    const std::string method="-lh0-";
    std::copy(method.begin(),method.end(),h.begin()+2);
    Put32(h,7,static_cast<uint32_t>(bytes.size())); Put32(h,11,static_cast<uint32_t>(bytes.size()));
    h[19]=0x20; h[21]=static_cast<uint8_t>(name.size());
    std::copy(name.begin(),name.end(),h.begin()+22);
    uint16_t crc=0;
    for(auto c:bytes) { crc^=c; for(int j=0;j<8;++j) crc=(crc&1)?(crc>>1)^0xa001:crc>>1; }
    h[h.size()-2]=uint8_t(crc);h.back()=uint8_t(crc>>8);
    for(size_t i=2;i<h.size();++i) h[1]+=h[i];
    archive.insert(archive.end(),h.begin(),h.end()); archive.insert(archive.end(),bytes.begin(),bytes.end());
}
int main() {
    std::vector<uint8_t> bytes;
    Add(bytes,"mdat.pair",{1,2,3}); Add(bytes,"smpl.pair",{4,5});
    Add(bytes,"folder/FRED.song",{10,11}); Add(bytes,"song.hpc",{12,13});
    Add(bytes,"old.fc4",{42,2}); Add(bytes,"readme.txt",{9,8});
    Add(bytes,"standalone.dat",{5,5}); Add(bytes,"tracker.ymt2",{7,8}); Add(bytes,"ym4.song",{9,10}); bytes.push_back(0);
    const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path=std::filesystem::temp_directory_path()/("uade_registry_"+std::to_string(stamp)+".lha");
    {std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());}
    std::vector<TfmxTune> tunes;std::wstring error;
    assert(ListTfmxTunes(path.wstring(),tunes,error,true));
    assert(tunes.size()==7);
    assert(tunes[0].name==L"pair" && tunes[0].mdat.size()==3 && tunes[0].smpl.size()==2 && tunes[0].subtunes.empty());
    assert(tunes[1].name==L"FRED.song" && tunes[1].mdat.size()==2 && tunes[1].subtunes.empty());
    assert(tunes[2].name==L"song.hpc" && tunes[2].mdat.size()==2);
    assert(tunes[3].name==L"old.fc4" && tunes[3].subtunes.size()==1);
    assert(tunes[4].name==L"standalone.dat");
    assert(tunes[5].name==L"tracker.ymt2" && tunes[6].name==L"ym4.song");
    assert(ListTfmxTunes(path.wstring(),tunes,error,false) && tunes.size()==7);
    for(auto& t:tunes) assert(t.mdat.empty() && t.smpl.empty());
    std::filesystem::remove(path);
    std::cout<<"LHA UADE candidates, native and paired tracks OK\n";
}
