// Pass the user-supplied Jade.sap and Mental_Age.sap as arguments.
// The private music files are not redistributed in the project.
#include "../third_party/asap/asap.h"
#include "../third_party/libgme/gme/gme.h"
#include "../third_party/sap_legacy_block.h"
#include <cassert>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <iostream>
#include <vector>
static std::vector<float> asap(const std::vector<uint8_t>& b,int rate){
    ASAP* a=ASAP_New();assert(a);ASAP_SetSampleRate(a,rate);
    assert(ASAP_Load(a,"test.sap",b.data(),int(b.size())));
    assert(ASAP_PlaySong(a,0,-1));assert(ASAPInfo_GetChannels(ASAP_GetInfo(a))==1);
    std::vector<float> out(rate*2),scope(4096*4);unsigned pos=0;float peaks[4]={};
    while(pos<out.size()){
        int count=int(std::min<size_t>(4096,out.size()-pos));
        assert(ASAP_GenerateFloat(a,out.data()+pos,scope.data(),count)==count);
        for(int j=0;j<count*4;++j){assert(std::isfinite(scope[j]));peaks[j%4]=std::max(peaks[j%4],std::abs(scope[j]));}pos+=count;
    }
    for(auto p:peaks)assert(p>0);for(float v:out)assert(std::isfinite(v));
    assert(std::any_of(out.begin(),out.end(),[](float v){return std::abs(v)>0.01f;}));ASAP_Delete(a);return out;
}
static std::vector<short> gme(const std::vector<uint8_t>& b,int rate){
    Music_Emu* e=gme_new_emu(gme_sap_type,rate);assert(e);
    assert(!gme_load_data(e,b.data(),long(b.size())));gme_ignore_silence(e,1);gme_set_autoload_playback_limit(e,0);
    assert(!gme_start_track(e,0));assert(!gme_warning(e));std::vector<short> out(rate*4);
    assert(!gme_play(e,int(out.size()),out.data()));assert(std::any_of(out.begin(),out.end(),[](short v){return std::abs(int(v))>100;}));gme_delete(e);return out;
}
static void rejected(const std::vector<uint8_t>& b){ASAP* a=ASAP_New();assert(a);assert(!ASAP_Load(a,"test.sap",b.data(),int(b.size())));ASAP_Delete(a);}
int main(int argc,char** argv){assert(argc>=2);for(int i=1;i<argc;++i){std::ifstream f(argv[i],std::ios::binary);std::vector<uint8_t>b{std::istreambuf_iterator<char>(f),{}};assert(b.size()>2244);auto* driver=b.data()+b.size()-2240;
    assert(SapLegacyFinalBlock(driver,2240,0x4f3,0xdb4,0x4f3,0x503,'B'));
    assert(!SapLegacyFinalBlock(driver,2239,0x4f3,0xdb4,0x4f3,0x503,'B'));
    assert(!SapLegacyFinalBlock(driver,2240,0x4f3,0xdb4,0x4f3,0x503,'C'));
    assert(!SapLegacyFinalBlock(driver,2240,0x4f3,0xdb4,0x4f3,0x504,'B'));
    auto bad=b;bad.pop_back();rejected(bad);bad=b;bad.back()^=1;rejected(bad);bad=b;bad[bad.size()-2242]=0xff;rejected(bad);
    auto padded=b;padded.insert(padded.end(),2,0);
    for(int rate:{88200,96000,176400,192000,352800,384000}){assert(asap(b,rate)==asap(padded,rate));assert(gme(b,rate)==gme(padded,rate));std::cout<<argv[i]<<" "<<rate<<" ASAP and GME: 2s output matches explicitly zero-padded reference PASS\n";}
}}
