#include "gme_codec.h"
#include "codec_support.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "zip_memory.h"
#include "../third_party/libgme/gme/gme.h"
#include "../third_party/libgme/gme/Nsf_Emu.h"
#include "../third_party/libgme/gme/Kss_Emu.h"
#include <filesystem>
#include <fstream>
#include <memory>
#include <algorithm>
#include <array>
namespace {
using Emu=std::unique_ptr<Music_Emu,decltype(&gme_delete)>;
using Info=std::unique_ptr<gme_info_t,decltype(&gme_free_info)>;
std::wstring Wide(const char* s){std::wstring r;if(s)while(*s&&r.size()<4096){unsigned char c=*s++;r+=wchar_t(c<32?32:c);}return r;}
bool Read(const std::wstring& path,std::vector<uint8_t>& b){std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);if(!f)return false;auto n=f.tellg();if(n<=0||n>32*1024*1024)return false;b.resize(size_t(n));f.seekg(0);return bool(f.read(reinterpret_cast<char*>(b.data()),n));}
// Decode compressed VGM data once, and share the same immutable RAM data
// between the audio engine and the independent scope engines.
struct GmeInput {
    const std::vector<uint8_t>* data=nullptr;
    std::vector<uint8_t> raw;
    gme_type_t type=nullptr;
    bool Load(const std::vector<uint8_t>& b,const std::wstring& name) {
        if(b.size()<4||b.size()>32*1024*1024)return false;
        data=&b;
        if(b[0]==31&&b[1]==139){if(!zipmemory::Gunzip(b,raw)||raw.size()<4)return false;data=&raw;}
        const char* header=gme_identify_header(data->data());
        type=*header?gme_identify_extension(header):CodecExtension(name)==L".gym"?gme_gym_type:nullptr;
        return type!=nullptr;
    }
    Emu Open(int rate,bool multi=false)const {
        Emu e(multi?gme_new_emu_multi_channel(type,rate):gme_new_emu(type,rate),gme_delete);
        if(!e||gme_load_data(e.get(),data->data(),long(data->size())))e.reset();
        return e;
    }
};
// The loaded emulator type is authoritative. Expansion chips are taken from
// the validated emulator header, not guessed from a file extension.
void DescribeHardware(const GmeInput& in, Music_Emu* e, GmeTrackInfo& out) {
    const auto type=gme_type(e);
    if(type==gme_ay_type){out.system=L"ZX Spectrum / Amstrad CPC";out.soundChips=L"AY-3-891x PSG / beeper capable";}
    else if(type==gme_gbs_type)out.soundChips=L"Game Boy APU";
    else if(type==gme_gym_type)out.soundChips=L"YM2612 / SN76489";
    else if(type==gme_hes_type)out.soundChips=L"HuC6280 PSG";
    else if(type==gme_spc_type)out.soundChips=L"S-DSP (SPC700 audio)";
    else if(type==gme_sap_type)out.soundChips=out.voices==8?L"2x POKEY":L"POKEY";
    else if(type==gme_nsf_type||type==gme_nsfe_type) {
        const auto& h=static_cast<const Nsf_Emu*>(e)->header();
        out.soundChips=L"NES APU (2A03/2A07)";
#if !defined(NSF_EMU_APU_ONLY) || !NSF_EMU_APU_ONLY
        const wchar_t* names[]={L"VRC6",L"VRC7",L"FDS",L"MMC5",L"N163",L"FME7"};
        for(unsigned n=0;n<6;++n)if(h.chip_flags&(1u<<n))out.soundChips+=L" / "+std::wstring(names[n]);
#endif
        // The core may clear speed_flags after resolving the region. Do not infer it from that field here.
    } else if(type==gme_kss_type) {
        const auto flags=static_cast<const Kss_Emu*>(e)->header().device_flags;
        out.system=(flags&2)?L"Sega / KSS":L"MSX";
        out.soundChips=L"AY PSG";
        if(!(flags&4))out.soundChips+=L" / SCC";
        if(flags&2)out.soundChips+=L" / SN76489";
        else {if(flags&1)out.soundChips+=L" / YM2413";if(flags&8)out.soundChips+=L" / Y8950";}
    } else if(type==gme_vgm_type||type==gme_vgz_type) {
        const auto& b=*in.data;
        const auto le=[&](size_t o)->uint32_t {return o<=b.size()&&b.size()-o>=4?uint32_t(b[o])|(uint32_t(b[o+1])<<8)|(uint32_t(b[o+2])<<16)|(uint32_t(b[o+3])<<24):0;};
        const auto version=le(8), ym2413=le(16), ym2612=le(44);
        out.system=L"Soundchip log / system unknown";
        out.soundChips=L"SN76489";
        if(version<0x110&&ym2413)out.soundChips+=L" / FM (legacy log)";
        else if(ym2612)out.soundChips+=L" / YM2612";
        else if(ym2413)out.soundChips+=L" / YM2413";
    }
}
bool Start(Music_Emu* e,int track) {
    gme_set_autoload_playback_limit(e,0);gme_ignore_silence(e,1);
    return !gme_start_track(e,track);
}
// True voice groups, never a duplicate of the stereo mix. Classic GME
// emulators expose eight separate stereo voice lanes in one emulation.
// Other engines use isolated muted renders, at the final sample rate only.
// Neither mode changes the audible emulator or its FIR history.
class GmeScopes {
    Emu multi_{nullptr,gme_delete};
    std::array<Emu,4> group_{{Emu(nullptr,gme_delete),Emu(nullptr,gme_delete),Emu(nullptr,gme_delete),Emu(nullptr,gme_delete)}};
    std::vector<int16_t> scratch_;
    unsigned active_=0;
public:
    unsigned Active()const{return active_;}
    void Init(const GmeInput& in,int track,int rate,int voices) {
        active_=unsigned(std::clamp(voices,1,4));
        // VGM, GYM and SPC do not offer GME's multi-channel interface.
        if(in.type!=gme_vgm_type&&in.type!=gme_vgz_type&&in.type!=gme_gym_type&&in.type!=gme_spc_type){
            multi_=in.Open(rate,true);
            if(multi_&&gme_multi_channel(multi_.get())&&Start(multi_.get(),track))return;
            multi_.reset();
        }
        // Scope mutes only affect these auxiliary instances. Keep all voices
        // in one group per index modulo four, including expansion chips.
        for(unsigned lane=0;lane<active_;++lane){
            group_[lane]=in.Open(rate);
            if(!group_[lane]||!Start(group_[lane].get(),track)){group_[lane].reset();continue;}
            uint32_t keep=0;
            for(int v=int(lane);v<voices&&v<32;v+=4)keep|=uint32_t(1)<<v;
            gme_mute_voices(group_[lane].get(),int(~keep));
        }
    }
    void Render(unsigned n,int16_t* dest) {
        std::fill_n(dest,n*4,int16_t(0));
        if(multi_){
            scratch_.resize(n*16);
            if(gme_play(multi_.get(),int(n*16),scratch_.data())){multi_.reset();return;}
            for(unsigned i=0;i<n;++i)for(unsigned lane=0;lane<active_;++lane){
                const auto* p=scratch_.data()+i*16+lane*2;
                const int v=(int(p[0])+p[1]+p[8]+p[9])/2;
                dest[i*4+lane]=int16_t(std::clamp(v,-32768,32767));
            }
            return;
        }
        scratch_.resize(n*2);
        for(unsigned lane=0;lane<active_;++lane)if(group_[lane]){
            if(gme_play(group_[lane].get(),int(n*2),scratch_.data())){group_[lane].reset();continue;}
            for(unsigned i=0;i<n;++i)dest[i*4+lane]=int16_t((int(scratch_[i*2])+scratch_[i*2+1])/2);
        }
    }
};
Info Track(Music_Emu* e,int i){gme_info_t* x=nullptr;if(gme_track_info(e,&x,i))x=nullptr;return Info(x,gme_free_info);}
unsigned Length(const gme_info_t& i){return unsigned(std::clamp(i.play_length>0?i.play_length:150000,1,24*60*60*1000));}
}
bool ReadGmeInfoMemory(const std::vector<uint8_t>& b,const std::wstring& name,GmeTrackInfo& out){
    GmeInput input;if(!input.Load(b,name))return false;auto e=input.Open(44100);if(!e)return false;const int count=gme_track_count(e.get());if(count<=0||count>65535)return false;
    out={};out.songs=unsigned(count);out.voices=unsigned(std::max(0,gme_voice_count(e.get())));out.format=Wide(gme_type_extension(gme_type(e.get())));out.system=Wide(gme_type_system(gme_type(e.get())));
    DescribeHardware(input,e.get(),out);
    auto info=Track(e.get(),0);if(info){out.title=Wide(*info->song?info->song:info->game);for(auto v:{std::make_pair(L"Spiel: ",info->game),std::make_pair(L"Titel: ",info->song),std::make_pair(L"Autor: ",info->author),std::make_pair(L"Copyright: ",info->copyright),std::make_pair(L"Kommentar: ",info->comment)})if(v.second&&*v.second)out.metadata.push_back(v.first+Wide(v.second));}
    out.metadata.insert(out.metadata.begin(),{L"Decoder: Game Music Emu 0.6.5",L"System: "+out.system,L"Format: "+out.format,L"Subtunes: "+std::to_wstring(count),L"Waveforms: bis zu 4 getrennte Stimmgruppen"});
    if(const char* w=gme_warning(e.get()))out.metadata.push_back(L"GME-Hinweis: "+Wide(w));
    for(int i=0;i<count;++i){auto t=Track(e.get(),i);out.lengths.push_back(t?Length(*t):150000);}return true;
}
bool ReadGmeInfo(const std::wstring& p,GmeTrackInfo& o){std::vector<uint8_t>b;return Read(p,b)&&ReadGmeInfoMemory(b,p,o);}
bool PlayGmeMemory(const std::vector<uint8_t>& b,const std::wstring& name,unsigned sub,const std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total){
    auto cfg=audio.Settings();if(!cfg.Valid()||cancel.load())return false;
    GmeInput input;if(!input.Load(b,name)){error=L"GME: Datei konnte nicht geladen werden.";return false;}
    auto e=input.Open(cfg.MixerRate());if(!e){error=L"GME: Datei konnte nicht geladen werden.";return false;}
    int track=int(sub?sub-1:0);auto info=Track(e.get(),track);if(!info){error=L"GME: Ungueltiger Subsong.";return false;}
    gme_set_autoload_playback_limit(e.get(),0);gme_ignore_silence(e.get(),1);
    if(auto err=gme_start_track(e.get(),track)){error=L"GME: "+Wide(err);return false;}
    const uint64_t length=(uint64_t(Length(*info))*cfg.sampleRate+999)/1000;total.store(length,std::memory_order_release);
    GmeScopes scopes;scopes.Init(input,track,int(cfg.sampleRate),gme_voice_count(e.get()));
    if(cancel.load()||!audio.Open(error))return false;ConfigurableDownsampler fir(cfg);if(cfg.resampler)fir.SetOutputFade(cfg.sampleRate/50,length);constexpr unsigned block=512;
    std::vector<int16_t> hi(block*cfg.oversampling*2),scope(block*4);std::vector<float> pcm(block*2);
    for(uint64_t done=0;done<length&&!cancel.load();){unsigned n=unsigned(std::min<uint64_t>(block,length-done));
        if(auto err=gme_play(e.get(),int(n*cfg.oversampling*2),hi.data())){error=L"GME: "+Wide(err);return false;}
        if(fir.Process(hi.data(),n*cfg.oversampling,pcm.data())!=n){error=L"GME: FIR-Blocklaenge.";return false;}
        scopes.Render(n,scope.data());
        for(unsigned i=0;i<n;++i){const auto edge=std::min(done+i,length-1-done-i);const auto fade=cfg.sampleRate/50;float gain=std::min(1.f,float(edge)/float(fade));if(!cfg.resampler)for(unsigned c=0;c<2;++c)pcm[i*2+c]*=gain;for(unsigned c=0;c<4;++c)scope[i*4+c]=int16_t(scope[i*4+c]*gain);}
        if(cancel.load())return false;audio.WriteChannelSamples(scope.data(),n,scopes.Active());if(!audio.WriteFloat(pcm.data(),n)){error=audio.LastError();return false;}done+=n;
        if(gme_track_ended(e.get())){total.store(done,std::memory_order_release);break;}
    }return !cancel.load()&&audio.Drain();
}
bool PlayGme(const std::wstring& p,unsigned sub,const std::atomic_bool& c,WaveOutSink& a,std::wstring& e,std::atomic<uint64_t>& t){std::vector<uint8_t>b;if(!Read(p,b)){e=L"GME: Lesefehler.";return false;}return PlayGmeMemory(b,p,sub,c,a,e,t);}
