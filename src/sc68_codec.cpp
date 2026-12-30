#include "sc68_codec.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "zip_memory.h"
#include "../third_party/sc68/libsc68/sc68/sc68.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
namespace {
// SC68 has global options and static tables. All calls (including UI metadata
// probes during playback) are serialized; never hold this lock over WaveOut.
struct Runtime {
    std::mutex mutex;
    bool ready=false;
    Runtime(){sc68_init_t init{}; init.flags.no_load_config=1;init.flags.no_save_config=1;ready=sc68_init(&init)==0;}
    ~Runtime(){if(ready)sc68_shutdown();}
};
Runtime& Library(){static Runtime instance;return instance;}
struct Delete {void operator()(sc68_t* s) const {if(s){std::lock_guard<std::mutex> lock(Library().mutex);sc68_destroy(s);}}};
using Instance=std::unique_ptr<sc68_t,Delete>;
constexpr size_t MaxFile=32u*1024u*1024u;
bool Read(const std::wstring& path,std::vector<uint8_t>& bytes){
    std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);if(!f)return false;
    auto n=f.tellg();if(n<=0||n>std::streamoff(MaxFile))return false;
    bytes.resize(size_t(n));f.seekg(0);return bool(f.read(reinterpret_cast<char*>(bytes.data()),n));
}
std::wstring Wide(const char* s){std::wstring r;if(s)while(*s&&r.size()<4096){unsigned char c=*s++;r+=wchar_t(c<32?32:c);}return r;}
// Use the existing bounded, CRC-checked RAM gzip implementation instead of
// introducing a separate zlib dependency into the Windows application.
bool Prepare(const std::vector<uint8_t>& bytes,std::vector<uint8_t>& raw,const std::vector<uint8_t>*& data){
    if(bytes.size()<16||bytes.size()>MaxFile)return false;
    data=&bytes;
    if(bytes[0]==0x1f&&bytes[1]==0x8b){if(!zipmemory::Gunzip(bytes,raw)||raw.size()<16||raw.size()>MaxFile)return false;data=&raw;}
    const auto& b=*data;
    // ICE uses a 12-byte header with packed and unpacked big-endian sizes.
    if(!std::memcmp(b.data(),"ICE!",4)||!std::memcmp(b.data(),"Ice!",4)){
        auto be=[&](size_t o){return (uint32_t(b[o])<<24)|(uint32_t(b[o+1])<<16)|(uint32_t(b[o+2])<<8)|b[o+3];};
        if(be(4)<12||be(4)>b.size()||be(8)<16||be(8)>MaxFile)return false;
        return true;
    }
    if(!std::memcmp(b.data(),"SC68",4))return true;
    for(size_t i=10;i+4<=std::min<size_t>(32,b.size());++i)if(!std::memcmp(b.data()+i,"SNDH",4))return true;
    return false;
}
bool GetInfo(sc68_t* s,Sc68TrackInfo& info){
    sc68_music_info_t def{};if(sc68_music_info(s,&def,SC68_DEF_TRACK,nullptr)!=0||def.tracks<1||def.tracks>99)return false;
    info={};
    for(int i=1;i<=def.tracks;++i){sc68_music_info_t m{};if(sc68_music_info(s,&m,i,nullptr)!=0||m.trk.amiga)continue;
        if(sc68_play(s,i,1)!=0)continue;
        const int ms=sc68_cntl(s,SC68_GET_TRKLEN,i);
        info.tracks.push_back(i);info.durations.push_back(ms>0?ms/1000.0:0.0);
        info.systems.push_back(m.trk.ste?L"Atari STE":m.trk.ym?L"Atari ST":L"Atari ST/STE");
        info.soundChips.push_back(m.trk.ym?(m.trk.ste?L"YM2149 / STE DMA capable":L"YM2149"):m.trk.ste?L"STE hardware / YM2149 capable":L"YM2149 / STE DMA capable");
        info.replayers.push_back(Wide(m.replay));
        if(info.tracks.size()==1||unsigned(i)==def.dsk.track){info.defaultSong=unsigned(info.tracks.size());info.title=Wide(m.title);info.author=Wide(m.artist);info.format=Wide(m.format);info.replay=Wide(m.replay);}
    }
    info.songs=unsigned(info.tracks.size());if(info.format.empty())info.format=L"SC68 / SNDH";
    return info.songs!=0;
}
Instance Open(const std::vector<uint8_t>& bytes,unsigned rate,Sc68TrackInfo& info){
    std::vector<uint8_t> raw;const std::vector<uint8_t>* data=nullptr;
    if(!Prepare(bytes,raw,data))return {};
    auto& lib=Library();std::lock_guard<std::mutex> lock(lib.mutex);if(!lib.ready)return {};
    sc68_create_t cfg{};cfg.sampling_rate=rate;
    sc68_t* s=sc68_create(&cfg);if(!s)return {};
    if(cfg.sampling_rate!=rate||sc68_cntl(s,SC68_SET_PCM,SC68_PCM_F32)!=0||
       sc68_cntl(s,SC68_SET_PSG_STEREO,1)!=0||
       sc68_cntl(s,SC68_SET_SINGLE_TRACK,1)!=0||sc68_load_mem(s,data->data(),int(data->size()))!=0||!GetInfo(s,info)) {sc68_destroy(s);return {};}
    return Instance(s);
}
}
std::vector<std::wstring> Sc68TrackInfo::Metadata() const {
    std::vector<std::wstring> out{L"Decoder: SC68 Atari ST/STE (BLEP Stereo)",L"Format: "+format,L"Subtunes: "+std::to_wstring(songs)};
    if(!title.empty())out.push_back(L"Titel: "+title);if(!author.empty())out.push_back(L"Autor: "+author);if(!replay.empty())out.push_back(L"Replayer: "+replay);return out;
}
bool ReadSc68InfoMemory(const std::vector<uint8_t>& b,Sc68TrackInfo& info){return bool(Open(b,44100,info));}
bool ReadSc68Info(const std::wstring& path,Sc68TrackInfo& info){std::vector<uint8_t> b;return Read(path,b)&&ReadSc68InfoMemory(b,info);}
bool PlaySc68Memory(const std::vector<uint8_t>& b,unsigned sub,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total){
    const auto cfg=audio.Settings();if(!cfg.Valid()||cancel.load())return false;
    Sc68TrackInfo info;auto s=Open(b,cfg.MixerRate(),info);if(!s){error=L"SC68: ungueltige oder nicht unterstuetzte Atari-Datei.";return false;}
    if(!sub)sub=info.defaultSong;if(sub>info.songs){error=L"SC68: ungueltiger Subsong.";return false;}
    {std::lock_guard<std::mutex> lock(Library().mutex);if(sc68_play(s.get(),info.tracks[sub-1],1)!=0||sc68_process(s.get(),nullptr,nullptr)==SC68_ERROR){error=L"SC68: Replayer-Initialisierung fehlgeschlagen.";return false;}}
    {std::lock_guard<std::mutex> lock(Library().mutex);const int ms=sc68_cntl(s.get(),SC68_GET_LEN);total.store(ms>0?uint64_t(ms)*cfg.sampleRate/1000:0,std::memory_order_release);}
    if(cancel.load()||!audio.Open(error))return false;
    ConfigurableDownsampler fir(cfg,true);fir.SetMixedScopes();
    constexpr unsigned block=512;const unsigned os=cfg.oversampling;
    std::vector<float> hi(block*os*2),pcm((block+1)*2);std::vector<int16_t> scopes((block+1)*4);
    uint64_t rendered=0;unsigned idle=0;
    while(!cancel.load()){
        int n=int(block*os),result;
        {std::lock_guard<std::mutex> lock(Library().mutex);result=sc68_process(s.get(),hi.data(),&n);}
        if(result==SC68_ERROR||n<0||n>int(block*os)){error=L"SC68: Emulation fehlgeschlagen.";audio.Stop();return false;}
        if(n){
            for(int i=0;i<2*n;++i)if(!std::isfinite(hi[size_t(i)])){error=L"SC68: ungueltige Audiosamples.";audio.Stop();return false;}
            idle=0;const size_t expected=(rendered+unsigned(n))/os-rendered/os;
            const size_t count=fir.Process(hi.data(),unsigned(n),pcm.data());rendered+=unsigned(n);
            if(count!=expected){error=L"SC68: Downsampling fehlgeschlagen.";audio.Stop();return false;}
            if(count){for(size_t i=0;i<count;++i)for(unsigned c=0;c<2;++c)scopes[i*4+c]=int16_t(std::lround(std::clamp(double(pcm[i*2+c])*32768.,-32768.,32767.)));
                audio.WriteChannelSamples(scopes.data(),unsigned(count),2);if(!audio.WriteFloat(pcm.data(),unsigned(count))){error=audio.LastError();return false;}}
        }else if(++idle>8 && !(result&(SC68_END|SC68_CHANGE))){error=L"SC68: keine Musikframes.";audio.Stop();return false;}
        // SC68 may advance internally to the next physical track. Never emit
        // that track here: the player's playlist/subsong controls own this.
        if(result&(SC68_END|SC68_CHANGE))break;
    }
    if(cancel.load())return false;
    if(rendered<os){error=L"SC68: keine Musikframes.";audio.Stop();return false;}
    total.store(rendered/os,std::memory_order_release);return audio.Drain();
}
bool PlaySc68(const std::wstring& path,unsigned sub,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total){std::vector<uint8_t> b;if(!Read(path,b)){error=L"SC68: Datei konnte nicht gelesen werden.";return false;}return PlaySc68Memory(b,sub,cancel,audio,error,total);}

extern "C" int mods3m_sc68_gunzip(void* dst,int dsize,const void* src,int csize) {
    if(!dst||!src||dsize<=0||csize<=0||dsize>int(MaxFile)||csize>int(MaxFile))return -1;
    try {const auto* p=static_cast<const uint8_t*>(src);std::vector<uint8_t> in(p,p+csize),out;
        if(!zipmemory::Gunzip(in,out)||out.size()!=size_t(dsize))return -1;
        std::memcpy(dst,out.data(),out.size());return dsize;
    } catch(...) {return -1;}
}
