// End-to-end NSP MOD/S3M voice tap; scope must never alter mixed PCM.
#include "../src/mod_validation.h"
#include "../src/s3m_validation.h"
#include <array>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
extern "C" {
#include "defs.h"
#include "inst.h"
#include "playnote.h"
#include "magic.h"
#include "nspmod.h"
#include "play-s3m.h"
#include "play-mod.h"
#include "mem.h"
#include "dacio.h"
#include "hirev.h"
}
struct Result {
    uint64_t hash=14695981039346656037ull;
    size_t pcmBytes=0;
    std::array<uint64_t,4> laneSamples{};
    uint64_t channelFrames=0;
};
static int PCM(const unsigned char* data,unsigned len,void* user) {
    auto& r=*static_cast<Result*>(user);
    for(unsigned i=0;i<len;++i){r.hash=(r.hash^data[i])*1099511628211ull;}
    r.pcmBytes+=len;
    return 0;
}
static void Scope(const int16_t* data,unsigned frames,void* user) {
    auto& r=*static_cast<Result*>(user);
    for(unsigned i=0;i<frames;++i)
        for(unsigned ch=0;ch<4;++ch) r.laneSamples[ch]+=data[i*4+ch]!=0;
    r.channelFrames+=frames;
}
static int IsCanceled(void*) {return 0;}
static Result Play(std::vector<uint8_t>& bytes,MagicType format,i15x channels,bool capture) {
    std::array<int,32> ord{}; ord.fill(-1);
    unsigned enabled=0;
    if(format==MAGIC_S3M) {
        for(unsigned c=0;c<32;++c) if(bytes[0x40+c]<16) ord[c]=static_cast<int>(enabled++);
    } else {
        for(int c=0;c<channels && c<32;++c) ord[c]=static_cast<int>(enabled++);
    }
    instHirevSetChannelMap(ord.data(),32);
    Result result;
    dacioSetCallbacks(PCM,&result,IsCanceled,nullptr);
    dacioSetChannelCallback(capture?Scope:nullptr,capture?&result:nullptr);
    dacioConf();
    OptInfo options{}; options.repLimit=2;
    playNoteInit(); playNoteSetOutRate(88200);
    if(format==MAGIC_S3M) playS3m(bytes.data(),static_cast<i31x>(bytes.size()),&options);
    else playMod(bytes.data(),static_cast<i31x>(bytes.size()),format,channels,&options);
    dacioFlush();
    memSongFree();memPermFree();
    dacioSetCallbacks(nullptr,nullptr,nullptr,nullptr);
    dacioSetChannelCallback(nullptr,nullptr);
    return result;
}
int main(int argc,char**argv) {
    if(argc<2)return 2;
    for(int file=1;file<argc;++file) {
        std::ifstream in(argv[file],std::ios::binary);
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>{in},{});
        MagicType format{};i15x channels{};
        if(bytes.empty()||magic(bytes.data(),static_cast<i31x>(bytes.size()),&format,&channels))return 3;
        if(format==MAGIC_MOD || format==MAGIC_MOD15)channels=4;
        std::wstring error;
        if(!(format==MAGIC_S3M?s3m::ValidateAndNormalize(bytes,error):
             mod::ValidateAndNormalize(bytes,format==MAGIC_MOD15,channels,error)))return 4;
        auto plain=Play(bytes,format,channels,false);
        auto with=Play(bytes,format,channels,true);
        if(!plain.pcmBytes||plain.hash!=with.hash||plain.pcmBytes!=with.pcmBytes||!with.channelFrames) {
            std::cerr<<"PCM changed or no scope data: "<<argv[file]<<"\n";return 5;
        }
        const bool any=std::any_of(with.laneSamples.begin(),with.laneSamples.end(),[](uint64_t n){return n!=0;});
        if(!any) {std::cerr<<"no active wave lanes "<<argv[file]<<"\n";return 6;}
        std::cout<<argv[file]<<" bytes="<<plain.pcmBytes<<" lanes ";
        for(auto n:with.laneSamples)std::cout<<n<<' ';
        std::cout<<" same PCM hash\n";
    }
}
