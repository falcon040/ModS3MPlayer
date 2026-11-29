#include "mikmod_codec.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "codec_support.h"
#define MIKMOD_STATIC
#include "../third_party/libmikmod/include/mikmod.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
extern "C" void MikMod_PlayerScope(float*,unsigned,unsigned);
extern "C" void Player_HandleTick(void);
namespace {
std::mutex coreMutex; // MikMod has process-global loader, mixer and sequencer state.
std::wstring Wide(const char* s){std::wstring r;if(s)for(;*s;++s)r+=wchar_t(static_cast<unsigned char>(*s));return r;}
bool Read(const std::wstring& p,std::vector<uint8_t>& b){std::ifstream f(std::filesystem::path(p),std::ios::binary|std::ios::ate);if(!f)return false;const auto n=f.tellg();if(n<=0||n>std::streampos(64*1024*1024))return false;b.resize(size_t(n));f.seekg(0);return bool(f.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())));}
struct Core {
    bool ready=false;
    explicit Core(unsigned rate){
        static bool registered=false;
        if(!registered){MikMod_RegisterDriver(&drv_nos);MikMod_RegisterAllLoaders();registered=true;}
        md_mixfreq=rate;md_mode=DMODE_STEREO|DMODE_SOFT_MUSIC|DMODE_FLOAT|DMODE_HQMIXER|DMODE_INTERP;
        md_device=1;md_reverb=0;md_volume=128;md_musicvolume=128;md_pansep=128;
        ready=MikMod_Init(nullptr)==0;
    }
    ~Core(){MikMod_PlayerScope(nullptr,0,0);if(ready)MikMod_Exit();}
};
using Module=std::unique_ptr<MODULE,decltype(&Player_Free)>;
Module Load(const std::vector<uint8_t>& b){Module m(nullptr,Player_Free);if(b.size()<32||b.size()>64*1024*1024)return m;m.reset(Player_LoadMem(reinterpret_cast<const char*>(b.data()),int(b.size()),128,0));if(m&&(!m->numchn||!m->numpos||!m->numvoices))m.reset();if(m){m->wrap=0;m->loop=0;}return m;}
std::wstring Format(const std::wstring& name){auto e=CodecExtension(name);if(!e.empty())e.erase(0,1);for(auto& c:e)c=std::towupper(c);return e.empty()?L"MikMod":e;}
}
bool ReadMikModInfoMemory(const std::vector<uint8_t>& b,const std::wstring& name,MikModTrackInfo& o){try{std::lock_guard<std::mutex> lock(coreMutex);Core core(44100);if(!core.ready)return false;auto m=Load(b);if(!m)return false;o={};o.title=Wide(m->songname);o.format=Format(name);o.channels=m->numchn;o.metadata={L"Decoder: MikMod 3.3.16",L"Format: "+Wide(m->modtype),L"Kanäle: "+std::to_wstring(m->numchn),L"Patterns: "+std::to_wstring(m->numpat),L"Samples: "+std::to_wstring(m->numsmp)};if(!o.title.empty())o.metadata.push_back(L"Titel: "+o.title);for(unsigned i=0;i<m->numins&&m->instruments;++i){auto n=Wide(m->instruments[i].insname);if(!n.empty())o.metadata.push_back(L"Instrument "+std::to_wstring(i+1)+L": "+n);}for(unsigned i=0;i<m->numsmp&&m->samples;++i){auto n=Wide(m->samples[i].samplename);if(!n.empty())o.metadata.push_back(L"Sample "+std::to_wstring(i+1)+L": "+n);}return true;}catch(...){return false;}}
bool ReadMikModInfo(const std::wstring& p,MikModTrackInfo& o){try{std::vector<uint8_t>b;return Read(p,b)&&ReadMikModInfoMemory(b,p,o);}catch(...){return false;}}
bool PlayMikModMemory(const std::vector<uint8_t>& b,const std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total){
    const auto cfg=audio.Settings();if(!cfg.Valid()||cancel.load())return false;
    std::lock_guard<std::mutex> lock(coreMutex);
    Core core(cfg.MixerRate());if(!core.ready){error=L"MikMod: Mixerinitialisierung fehlgeschlagen.";return false;}
    auto m=Load(b);if(!m){error=L"MikMod: Modul nicht lesbar.";return false;}
    // Bounded sequencer-only duration estimate; reload to discard simulated state.
    Player_Start(m.get());
    if(!MikMod_Active()){error=L"MikMod: Mixerstart fehlgeschlagen.";return false;}
    unsigned ticks=0;for(;ticks<100000&&!cancel.load()&&Player_Active();++ticks)Player_HandleTick();
    const auto duration=(!Player_Active()&&m->sngtime)?uint64_t(m->sngtime)*cfg.sampleRate/1024:0;
    Player_Stop();m.reset();if(cancel.load())return false;
    m=Load(b);if(!m){error=L"MikMod: Modul konnte nicht neu geladen werden.";return false;}
    total.store(duration,std::memory_order_release);
    if(!audio.Open(error)||cancel.load())return false;
    Player_Start(m.get());if(!MikMod_Active()){error=L"MikMod: Mixerstart fehlgeschlagen.";return false;}
    const unsigned os=cfg.oversampling,lanes=std::min(4u,unsigned(m->numvoices));constexpr unsigned block=512;
    std::vector<float> hi(block*os*2),sc(block*os*4),pcm(block*2);std::vector<int16_t>wave(block*4);
    ConfigurableDownsampler fir(cfg);uint64_t done=0;
    while(!cancel.load()&&Player_Active()){
        MikMod_PlayerScope(sc.data(),block*os,lanes);
        const auto got=VC_WriteBytes(reinterpret_cast<SBYTE*>(hi.data()),ULONG(hi.size()*sizeof(float)));
        MikMod_PlayerScope(nullptr,0,0);
        if(got!=hi.size()*sizeof(float)){error=L"MikMod: unvollständiger Mixerblock.";return false;}
        if(fir.Process(hi.data(),block*os,pcm.data())!=block){error=L"MikMod: FIR-Blocklänge.";return false;}
        for(unsigned k=0;k<block;++k)for(unsigned lane=0;lane<4;++lane){double v=0;for(unsigned j=0;j<os;++j)v+=sc[(k*os+j)*4+lane];wave[k*4+lane]=int16_t(std::clamp(std::lround(std::clamp(v/os,-1.0,1.0)*32768.0),-32768l,32767l));}
        if(cancel.load())return false;audio.WriteChannelSamples(wave.data(),block,lanes);
        if(!audio.WriteFloat(pcm.data(),block)){error=audio.LastError();return false;}done+=block;
    }
    if(cancel.load())return false;total.store(done,std::memory_order_release);return audio.Drain();
}
bool PlayMikMod(const std::wstring& p,const std::atomic_bool& c,WaveOutSink& a,std::wstring& e,std::atomic<uint64_t>& t){std::vector<uint8_t>b;if(!Read(p,b)){e=L"MikMod: Lesefehler.";return false;}return PlayMikModMemory(b,c,a,e,t);}
