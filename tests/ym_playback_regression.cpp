// Portable test: compile with src/ym_codec.cpp, src/tfmx_lha.cpp,
// src/zip_memory.cpp, third_party/stsound/{Ym2149Ex,digidrum}.cpp and -Itests/mock_winmm -Isrc.
// Run from project root; optional arguments are additional YM files.
#include "ym_codec.h"
#include "audio_waveout.h"
#include "codec_support.h"
#include "zip_memory.h"
#include "stereo_mono_mix.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
static std::atomic_bool* stop;
static uint64_t count,limit;
static unsigned scopeFrames, expectedChannels;
static int lo,hi;
static bool stereo;
static std::array<bool,4> voices;
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Open(std::wstring&){return true;}
bool WaveOutSink::Reconfigure(AudioSettings a,std::wstring&){settings_=a;return true;}
bool WaveOutSink::WriteFloat(const float* p,unsigned n){assert(n==scopeFrames);scopeFrames=0;for(unsigned i=0;i<n;++i){assert(std::isfinite(p[2*i])&&std::isfinite(p[2*i+1]));lo=std::min(lo,int(p[2*i]*32768.0f));hi=std::max(hi,int(p[2*i]*32768.0f));stereo|=p[2*i]!=p[2*i+1];}count+=n;if(count>=limit)stop->store(true);return true;}
void WaveOutSink::WriteChannelSamples(const int16_t* p,unsigned n,unsigned ch){assert(ch==expectedChannels);scopeFrames=n;for(unsigned i=0;i<n;++i){for(unsigned j=0;j<4;++j){if(j>=ch)assert(p[4*i+j]==0);voices[j]|=p[4*i+j]!=0;}}}
bool WaveOutSink::Drain(){return true;}
std::wstring WaveOutSink::LastError()const{return {};}
int main(int argc,char**argv){
    assert(DefaultTrackCodec(TrackFormatFamily::Ym,true)==TrackerCodec::Native);
    assert(!CodecAvailable(TrackFormatFamily::Ym,TrackerCodec::Uade,true));
    assert(MusicNameCandidate(L"ROFM2_1.YM")&&ArchiveMemberCandidate(L"ym.song"));
    assert(!CodecAvailable(TrackFormatFamily::Ym,TrackerCodec::FastSID,false));
    assert(YmNameCandidate(L"song.YMT2")&&ArchiveMemberCandidate(L"ymt1.song")&&MusicNameCandidate(L"song.ym4"));
    assert(!UadeCanTry(L"song.ymt2")&&!YmNameCandidate(L"song.mod"));
    assert(ResolvedTrackCodec(TrackFormatFamily::Ym,TrackerCodec::ReSID,true,true)==TrackerCodec::Native);
    assert(ResolvedTrackCodec(TrackFormatFamily::Sid,TrackerCodec::ReSID,true,false)==TrackerCodec::ReSID);
    std::vector<std::filesystem::path> paths;
    for(const auto* n:{"test3b.ym","test5_0.ym","test5_1.ym","test6_0.ym","test6_1.ym","ym_archive.lha"})paths.emplace_back(std::filesystem::path("tests/fixtures/ym")/n);
    for(int arg=1;arg<argc;++arg)paths.emplace_back(argv[arg]);
    std::ifstream zip("tests/fixtures/ym/ym_archive.zip",std::ios::binary);std::vector<uint8_t> z((std::istreambuf_iterator<char>(zip)),{});std::vector<zipmemory::Entry> members;std::string zipError;
    assert(zipmemory::Extract(z,members,zipError,ArchiveMemberCandidateBytes,nullptr)&&members.size()==1);
    YmTrackInfo zipInfo;assert(ReadYmInfoMemory(members[0].bytes,zipInfo)&&zipInfo.format==L"YM3b"&&zipInfo.frames==17);
    // MIX1: signed/unsigned samples, repeats, replay rates and short missing tail.
    auto makeMix=[](bool signedSamples){
        std::vector<uint8_t> b={'M','I','X','1','L','e','O','n','A','r','D','!'};
        auto u16=[&](unsigned v){b.push_back(uint8_t(v>>8));b.push_back(uint8_t(v));};
        auto u32=[&](uint32_t v){u16(v>>16);u16(v);};
        u32(signedSamples?1:0);u32(8);u32(2);
        u32(0);u32(4);u16(3);u16(200);
        u32(4);u32(7);u16(2);u16(100);
        b.insert(b.end(),{'T',0,'A',0,'C',0});
        for(int v:{0,64,0,192,0,100,0,156})b.push_back(uint8_t(v^(signedSamples?0:128)));
        return b;
    };
    auto renderMix=[&](const std::vector<uint8_t>& b){
        YmTrackInfo i;assert(ReadYmInfoMemory(b,i)&&i.format==L"MIX1"&&i.channels==1&&i.title==L"T"&&std::abs(i.DurationSeconds()-0.2)<1e-10);
        for(unsigned rate:{44100u,48000u})for(unsigned factor:{2u,4u,8u}){
            WaveOutSink audio;std::wstring err;audio.Reconfigure({rate,factor},err);std::atomic_bool cancel{false};std::atomic<uint64_t> length{0};stop=&cancel;count=0;limit=uint64_t(rate);lo=32767;hi=-32768;stereo=false;voices={};scopeFrames=0;expectedChannels=1;
            assert(PlayYmMemory(b,cancel,audio,err,length)&&!cancel&&count==rate/5&&length==count&&hi-lo>10&&!stereo&&voices[0]);
        }
    };
    auto mix=makeMix(true);renderMix(mix);renderMix(makeMix(false));
    YmTrackInfo invalid;auto broken=mix;broken.pop_back();assert(!ReadYmInfoMemory(broken,invalid));
    broken=mix;broken[43]=8;assert(!ReadYmInfoMemory(broken,invalid));
    broken=mix;broken[34]=broken[35]=0;assert(!ReadYmInfoMemory(broken,invalid));
    // Synthetic legacy fixtures: big-endian header, two YM4 count widths,
    // both stream layouts, YM4 timer effects, YMT1/2 loops and note events.
    auto u16=[](std::vector<uint8_t>& b,unsigned v){b.push_back(uint8_t(v>>8));b.push_back(uint8_t(v));};
    auto u32=[&](std::vector<uint8_t>& b,uint32_t v){u16(b,v>>16);u16(b,v);};
    auto stream=[](std::vector<uint8_t>& b,const std::vector<uint8_t>& raw,unsigned width,bool inter){
        if(!inter)b.insert(b.end(),raw.begin(),raw.end());else for(unsigned c=0;c<width;++c)for(size_t f=0;f<raw.size()/width;++f)b.push_back(raw[f*width+c]);
    };
    auto makeYm4=[&](bool wide,bool inter,bool effects){
        std::vector<uint8_t> b={'Y','M','4','!','L','e','O','n','A','r','D','!'};
        u32(b,12);u32(b,inter?1:0);if(wide)u32(b,1);else u16(b,1);u32(b,2);
        u32(b,64);for(unsigned n=0;n<64;++n)b.push_back(uint8_t(n%2?225:25));
        b.insert(b.end(),{'T',0,'A',0,'C',0});
        std::vector<uint8_t> raw;
        for(unsigned f=0;f<12;++f){
            uint8_t r[16]={100,0,211,0,61,0,0,0x38,12,10,8,0,0,255,0,0};
            if(effects){r[1]|=0x10;if(f==0)r[1]|=0x40;r[5]|=0xf0;r[6]|=0x20;r[14]=100;
                if(f==3){r[3]|=0x30;r[8]|=0x20;r[10]=0;r[15]=200;}}
            raw.insert(raw.end(),r,r+16);
        }
        stream(b,raw,16,inter);b.insert(b.end(),{'E','n','d','!'});return b;
    };
    auto makeTracker=[&](bool v2,bool inter,unsigned ch,bool signedPcm){
        std::vector<uint8_t> b={'Y','M','T',uint8_t(v2?'2':'1'),'L','e','O','n','A','r','D','!'};
        u16(b,ch);u16(b,60);u32(b,12);u32(b,2);u16(b,2);u32(b,(v2?3u<<28:0)|(inter?1:0)|(signedPcm?2:0));
        b.insert(b.end(),{'T',0,'A',0,'C',0});
        for(unsigned i=0;i<2;++i){u16(b,16);if(v2){u16(b,7);u16(b,0);}for(unsigned j=0;j<16;++j){uint8_t v=uint8_t(128+((j%5)-2)*40);b.push_back(uint8_t(v^(signedPcm?128:0)));}}
        std::vector<uint8_t> raw;
        for(unsigned f=0;f<12;++f)for(unsigned c=0;c<ch;++c){raw.push_back(f==0||f==8?uint8_t(c%2):255);raw.push_back(uint8_t(0x40|48));u16(raw,f==6&&c==0?0:(v2?800:4000)+c*233);}
        stream(b,raw,ch*4,inter);return b;
    };
    auto renderLegacy=[&](const std::vector<uint8_t>& b,const wchar_t* fmt,unsigned channels,unsigned rateHz){
        YmTrackInfo i;assert(ReadYmInfoMemory(b,i)&&i.format==fmt&&i.channels==channels&&i.title==L"T"&&i.author==L"A"&&i.comment==L"C"&&i.frames==12&&i.loopFrame==2&&i.frameRate==rateHz);
        for(unsigned rate:{44100u,48000u})for(unsigned factor:{2u,4u,8u}){
            WaveOutSink audio;std::wstring err;audio.Reconfigure({rate,factor},err);std::atomic_bool cancel{false};std::atomic<uint64_t> length{0};stop=&cancel;count=0;limit=rate;lo=32767;hi=-32768;stereo=false;voices={};scopeFrames=0;expectedChannels=std::min(channels,4u);
            assert(PlayYmMemory(b,cancel,audio,err,length)&&!cancel&&count==(uint64_t(12)*rate+rateHz-1)/rateHz&&length==count&&hi-lo>10&&stereo==(channels>1));
            for(unsigned c=0;c<expectedChannels;++c)assert(voices[c]);
        }
        auto truncated=b;truncated.pop_back();YmTrackInfo bad;assert(!ReadYmInfoMemory(truncated,bad));
    };
    for(bool wide:{false,true})for(bool inter:{false,true})renderLegacy(makeYm4(wide,inter,wide),L"YM4",3,50);
    for(bool v2:{false,true})for(bool inter:{false,true})for(unsigned ch:{1u,3u,4u,8u})renderLegacy(makeTracker(v2,inter,ch,v2),v2?L"YMT2":L"YMT1",ch,60);
    auto invalidTracker=makeTracker(false,false,3,false);invalidTracker[13]=9;assert(!ReadYmInfoMemory(invalidTracker,invalid));
    invalidTracker=makeTracker(false,false,3,false);invalidTracker[invalidTracker.size()-12*12]=254;assert(!ReadYmInfoMemory(invalidTracker,invalid));
    invalidTracker=makeTracker(true,false,3,false);invalidTracker[14]=invalidTracker[15]=0;assert(!ReadYmInfoMemory(invalidTracker,invalid));
    for(const auto& path:paths){std::ifstream f(path,std::ios::binary);std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});
        YmTrackInfo info;if(!ReadYmInfoMemory(b,info)){std::cerr<<"LOAD FAIL: "<<path<<"\n";return 2;}
        std::wcout<<path.filename().wstring()<<L" "<<info.format<<L" frames="<<info.frames<<L" hz="<<info.frameRate<<L"\n";
        for(unsigned rate:{44100u,48000u})for(unsigned factor:{2u,4u,8u}){
            WaveOutSink audio;std::wstring err;audio.Reconfigure({rate,factor},err);std::atomic_bool cancel{false};std::atomic<uint64_t> length{0};stop=&cancel;count=0;limit=!info.frameRate?uint64_t(std::ceil(info.DurationSeconds()*rate))+1:uint64_t(rate)*2;expectedChannels=std::min(info.channels,4u);lo=32767;hi=-32768;stereo=false;voices={};scopeFrames=0;
            bool ok=(rate==48000&&factor==8)?PlayYm(path.wstring(),cancel,audio,err,length):PlayYmMemory(b,cancel,audio,err,length);
            if(!((length<limit ? (ok&&!cancel&&count==length) : (cancel&&count>=limit))&&count>0&&length==(!info.frameRate?uint64_t(std::ceil(info.DurationSeconds()*rate)):(uint64_t(info.frames)*rate+info.frameRate-1)/info.frameRate)&&hi-lo>10&&stereo==(info.channels>1)&&std::any_of(voices.begin(),voices.end(),[](bool v){return v;}))){std::cerr<<"RENDER FAIL "<<rate<<" "<<factor<<" "<<lo<<" "<<hi<<" stereo="<<stereo<<"\n";return 3;}
        }
    }
    YmTrackInfo info;assert(!ReadYmInfoMemory({'Y','M','6','!'},info));assert(!ReadYmInfoMemory({'Y','M','S','T'},info));assert(!ReadYmInfoMemory({'Y','M','3','!'},info));
    std::wcerr<<L"YM tests passed: "<<(paths.size()+22)*6<<L" configurations\n";
}
