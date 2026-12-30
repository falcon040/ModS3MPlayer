#include "vgm_codec.h"
#include "codec_support.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "zip_memory.h"
#include "../third_party/libvgm/player/vgmplayer.hpp"
#include "../third_party/libvgm/player/gymplayer.hpp"
#include "../third_party/libvgm/player/s98player.hpp"
#include "../third_party/libvgm/player/droplayer.hpp"
#include "../third_party/libvgm/utils/MemoryLoader.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <map>
namespace {
constexpr size_t maxBytes=32u*1024*1024;
std::wstring Wide(const char* s) {
    // libvgm converts metadata to UTF-8; decode without locale dependencies.
    std::wstring r; if(!s)return r;
    const auto* p=reinterpret_cast<const unsigned char*>(s);
    while(*p&&r.size()<4096){unsigned c=*p++,n=0; if(c>=0xc2&&c<=0xdf){c&=31;n=1;}else if(c>=0xe0&&c<=0xef){c&=15;n=2;}else if(c>=0xf0&&c<=0xf4){c&=7;n=3;}else if(c>=128)c=0xfffd;
        unsigned k=0;for(;k<n&&(*p&0xc0)==0x80;++k)c=(c<<6)|(*p++&63); if(k!=n||c>0x10ffff||(c>=0xd800&&c<=0xdfff))c=0xfffd;
        if(c<32)c=32;
        if(sizeof(wchar_t)==2&&c>0xffff){c-=0x10000;r+=wchar_t(0xd800+(c>>10));r+=wchar_t(0xdc00+(c&1023));}else r+=wchar_t(c);
    }return r;
}
bool Read(const std::wstring& path,std::vector<uint8_t>& b){std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);if(!f)return false;auto n=f.tellg();if(n<=0||n>maxBytes)return false;b.resize(size_t(n));f.seekg(0);return bool(f.read(reinterpret_cast<char*>(b.data()),n));}
unsigned U32(const std::vector<uint8_t>& b,size_t i){return unsigned(b[i])|(unsigned(b[i+1])<<8)|(unsigned(b[i+2])<<16)|(unsigned(b[i+3])<<24);}
bool Has(const std::vector<uint8_t>& b,const char* s,size_t n){return b.size()>=n&&!memcmp(b.data(),s,n);}
struct Input {
    std::vector<uint8_t> raw; const std::vector<uint8_t>* data=nullptr; enum Type{Vgm,Gym,S98,Dro} type=Vgm; bool zipped=false;
    bool Load(const std::vector<uint8_t>& b,const std::wstring& name){
        if(b.size()<4||b.size()>maxBytes)return false;data=&b;
        if(b[0]==31&&b[1]==139){if(!zipmemory::Gunzip(b,raw))return false;data=&raw;zipped=true;}
        const auto& d=*data;
        if(Has(d,"Vgm ",4)){
            type=Vgm;if(d.size()<64)return false;
            const uint64_t off=U32(d,8)>=0x150&&U32(d,0x34)?uint64_t(U32(d,0x34))+0x34:64;
            if(off<0x38||off>=d.size())return false;
            for(size_t i:{0x04u,0x14u,0x1cu})if(U32(d,i)&&uint64_t(U32(d,i))+i>d.size())return false;
            const auto gd=U32(d,0x14);if(gd){uint64_t g=uint64_t(gd)+0x14;if(g+12>d.size()||!HasTag(d,size_t(g))||uint64_t(U32(d,size_t(g)+8))+g+12>d.size())return false;}
            if(off>=0xc0&&U32(d,0xbc)&&uint64_t(U32(d,0xbc))+0xbc+12>d.size())return false;
        }else if(Has(d,"S98",3)&&d[3]>='0'&&d[3]<='3'){
            type=S98;if(d.size()<0x20||U32(d,0x0c))return false;auto off=U32(d,0x14);if(off<0x20||off>=d.size())return false;
            if(d[3]=='3' && (U32(d,0x1c)>64||0x20ull+16ull*U32(d,0x1c)>off))return false;
            if(d[3]=='2'){size_t pos=0x20;while(pos+4<=off&&U32(d,pos)&&pos<0x20+64*16)pos+=16;if(pos+4>off||U32(d,pos))return false;}
            // Bounds-check the register and variable-length wait stream before handing it to the core.
            size_t pos=off;while(pos<d.size()){unsigned cmd=d[pos++];if(cmd==0xfd)break;if(cmd==0xff)continue;if(cmd==0xfe){unsigned n=0;while(pos<d.size()&&(d[pos++]&128)){if(++n>=5)return false;}if(pos==d.size()&&(d[pos-1]&128))return false;}else{if(d.size()-pos<2)return false;pos+=2;}}
        }
        else if(Has(d,"DBRAWOPL",8)){
            type=Dro;if(d.size()<0x18)return false;auto version=U32(d,8);
            if(!(version&0xff00ff00)&& (version&0xffff)==2){if(d.size()<26||d[25]>128||d[21]||d[22]||26ull+d[25]+2ull*U32(d,12)>d.size())return false;}
        }
        else if(Has(d,"GYMX",4)||CodecExtension(name)==L".gym"){type=Gym;if(Has(d,"GYMX",4)&&d.size()<0x1ac)return false;}
        else return false;return true;
    }
    static bool HasTag(const std::vector<uint8_t>& d,size_t at){return !memcmp(d.data()+at,"Gd3 ",4);}
};
struct Engine {
    std::unique_ptr<DATA_LOADER,decltype(&DataLoader_Deinit)> loader{nullptr,DataLoader_Deinit};
    std::unique_ptr<PlayerBase> player;
    bool Open(const Input& in,unsigned rate){
        loader.reset(MemoryLoader_Init(in.data->data(),UINT32(in.data->size())));if(!loader||DataLoader_Load(loader.get()))return false;
        switch(in.type){case Input::Vgm:player=std::make_unique<VGMPlayer>();break;case Input::Gym:player=std::make_unique<GYMPlayer>();break;case Input::S98:player=std::make_unique<S98Player>();break;case Input::Dro:player=std::make_unique<DROPlayer>();break;}
        player->SetSampleRate(rate);
        // No external ROM/file loading; input and sample blocks stay in RAM.
        player->SetEventCallback([](PlayerBase*,void*,UINT8 ev,void*)->UINT8{return ev==PLREVT_LOOP?1:0;},nullptr);
        return !player->CanLoadFile(loader.get())&&!player->LoadFile(loader.get());
    }
    bool Start(){return player&&!player->Start();}
    bool Devices(std::vector<PLR_DEV_INFO>& dev){return player->GetSongDeviceInfo(dev)<0x80;}
    double Gain(){PLR_SONG_INFO info{};return player->GetSongInfo(info)?1.0:double(info.volGain)/65536.0;}
    unsigned Length(){double s=player->Tick2Second(player->GetTotalTicks());return std::isfinite(s)&&s>0?unsigned(std::clamp(s*1000.0,1.0,86400000.0)):0;}
    unsigned Render(unsigned n,WAVE_32BS* out){std::fill_n(out,n,WAVE_32BS{});if(player->GetState()&PLAYSTATE_END)return 0;return player->Render(n,out);}
};
unsigned Channels(const PLR_DEV_INFO& d){return d.devDecl&&d.devDecl->channelCount?d.devDecl->channelCount(d.devCfg):0;}
unsigned Voices(const std::vector<PLR_DEV_INFO>& dev){unsigned n=0;for(auto& d:dev)if(d.core)n+=Channels(d);return n;}
// Separate emulators only for visualization. Per-device mute masks keep
// oscillator/envelope timing running; no muting or panning on the audible engine.
struct Scopes {
    std::array<Engine,4> engines;std::array<bool,4> ok{};unsigned active=0;
    std::vector<WAVE_32BS> scratch;
    void Init(const Input& in,unsigned rate,const std::vector<PLR_DEV_INFO>& dev){
        active=std::min(4u,Voices(dev));
        for(unsigned lane=0;lane<active;++lane){auto& e=engines[lane];if(!e.Open(in,rate)||!e.Start())continue;
            std::vector<PLR_DEV_INFO> list;if(!e.Devices(list))continue;
            std::map<UINT32,PLR_MUTE_OPTS> masks;std::map<UINT32,unsigned> linked;unsigned v=0;bool valid=true;
            for(auto& d:list){if(!d.core)continue;const auto count=Channels(d);auto& m=masks[d.id];unsigned sub=d.parentIdx==UINT32(-1)?0:++linked[d.id];if(sub>1){valid=false;break;}
                UINT32 keep=0;for(unsigned c=0;c<count&&c<32;++c,++v)if(v%active==lane)keep|=UINT32(1)<<c;
                m.chnMute[sub]=~keep;
            }
            for(auto& m:masks)if(e.player->SetDeviceMuting(m.first,m.second))valid=false;
            ok[lane]=valid;
        }
    }
    void Render(unsigned n,int16_t* out){std::fill_n(out,n*4,int16_t(0));scratch.resize(n);for(unsigned lane=0;lane<active;++lane)if(ok[lane]){auto& e=engines[lane];const auto got=e.Render(n,scratch.data());const double gain=e.Gain()/512.0;for(unsigned i=0;i<got;++i)out[i*4+lane]=int16_t(std::clamp(std::lround((double(scratch[i].L)+scratch[i].R)*gain),-32768l,32767l));}}
};
}
bool ReadVgmInfoMemory(const std::vector<uint8_t>& b,const std::wstring& name,GmeTrackInfo& o){try{
    Input in;if(!in.Load(b,name))return false;Engine e;if(!e.Open(in,44100)||!e.Start())return false;std::vector<PLR_DEV_INFO> dev;if(!e.Devices(dev)||!Voices(dev))return false;
    o={};o.songs=1;o.voices=Voices(dev);o.format=in.zipped?L"VGZ":Wide(e.player->GetPlayerName());o.system=L"Soundchip log / system unknown";o.lengths={e.Length()};
    o.metadata={L"Decoder: VGM (libvgm)",L"Format: "+o.format,L"Waveforms: bis zu 4 Stimmgruppen"};
    if(auto tags=e.player->GetTags())for(unsigned i=0;tags[i]&&tags[i+1]&&i<128;i+=2){auto key=Wide(tags[i]),value=Wide(tags[i+1]);if(key==L"TITLE"&&!value.empty())o.title=value;if(key==L"SYSTEM"&&!value.empty())o.system=value;if(!value.empty())o.metadata.push_back(key+L": "+value);}
    for(auto& d:dev){if(d.devDecl&&d.devDecl->name&&d.core){const auto chip=Wide(d.devDecl->name(d.devCfg));if(!chip.empty()){if(!o.soundChips.empty())o.soundChips+=L" / ";o.soundChips+=chip;}o.metadata.push_back(chip+L" / "+std::to_wstring(Channels(d))+L" Voices / "+std::to_wstring(d.smplRate)+L" Hz");}else o.metadata.push_back(L"Nicht initialisierter Soundchip: "+std::to_wstring(d.type));}
    if(e.player->GetLoopTicks())o.metadata.push_back(L"Loop: ein Durchlauf; Player-Loop separat");return true;
}catch(...){return false;}}
bool ReadVgmInfo(const std::wstring& p,GmeTrackInfo& o){std::vector<uint8_t>b;return Read(p,b)&&ReadVgmInfoMemory(b,p,o);}
bool PlayVgmMemory(const std::vector<uint8_t>& b,const std::wstring& name,const std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total){
    const auto cfg=audio.Settings();if(!cfg.Valid()||cancel.load())return false;
    Input in;Engine e;if(!in.Load(b,name)||!e.Open(in,cfg.MixerRate())||!e.Start()){error=L"VGM: Datei konnte nicht geladen werden.";return false;}
    std::vector<PLR_DEV_INFO> dev;if(!e.Devices(dev)||!Voices(dev)){error=L"VGM: kein unterstuetzter Soundchip.";return false;}
    const auto len=e.Length();total.store((uint64_t(len)*cfg.sampleRate+999)/1000,std::memory_order_release);
    Scopes scopes;scopes.Init(in,cfg.sampleRate,dev);if(cancel.load()||!audio.Open(error))return false;
    ConfigurableDownsampler fir(cfg);constexpr unsigned block=512;const auto os=cfg.oversampling;std::vector<WAVE_32BS> mix(block*os);std::vector<float> hi(block*os*2),pcm(block*2);std::vector<int16_t> wave(block*4);const double scale=e.Gain()/8388608.0;
    uint64_t done=0;while(!cancel.load()){
        unsigned got=e.Render(block*os,mix.data());if(!got)break;unsigned n=(got+os-1)/os;
        for(unsigned i=0;i<n*os;++i){hi[i*2]=float(double(mix[i].L)*scale);hi[i*2+1]=float(double(mix[i].R)*scale);}
        if(fir.Process(hi.data(),n*os,pcm.data())!=n){error=L"VGM: FIR-Blocklaenge.";return false;}
        scopes.Render(n,wave.data());if(cancel.load())return false;audio.WriteChannelSamples(wave.data(),n,scopes.active);if(!audio.WriteFloat(pcm.data(),n)){error=audio.LastError();return false;}done+=n;
        if(e.player->GetState()&PLAYSTATE_END)break;
    }
    if(cancel.load())return false;total.store(done,std::memory_order_release);return audio.Drain();
}
bool PlayVgm(const std::wstring& p,const std::atomic_bool& c,WaveOutSink& a,std::wstring& e,std::atomic<uint64_t>& t){std::vector<uint8_t>b;if(!Read(p,b)){e=L"VGM: Lesefehler.";return false;}return PlayVgmMemory(b,p,c,a,e,t);}
