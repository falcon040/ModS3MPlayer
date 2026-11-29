#include "atari_codec.h"
#include "ym_codec.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "../third_party/atariaudio/src/AtariAudioRenderer.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <cmath>
#include <cstring>
#include <utility>
namespace {
using Renderer=std::unique_ptr<AtariAudioRenderer,decltype(&AtariAudioRenderer::Destroy)>;
bool Read(const std::wstring& path,std::vector<uint8_t>& b){
    std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate); if(!f)return false;
    auto n=f.tellg(); if(n<=0||n>32*1024*1024)return false; b.resize(size_t(n));f.seekg(0);return bool(f.read(reinterpret_cast<char*>(b.data()),n));
}
std::wstring Wide(const char* s){std::wstring r;if(s)while(*s&&r.size()<4096){unsigned char c=*s++;r+=wchar_t(c<32?32:c);}return r;}
Renderer Make(const std::vector<uint8_t>& bytes,bool ym,unsigned rate,YmTrackInfo& yi){
    std::vector<uint8_t> raw; const auto* b=&bytes;
    if(ym){if(!PrepareAtariYm(bytes,raw,yi))return Renderer(nullptr,AtariAudioRenderer::Destroy);b=&raw;}
    else if(bytes.size()<16||bytes.size()>4*1024*1024|| (std::memcmp(bytes.data(),"ICE!",4)&&std::memcmp(bytes.data()+12,"SNDH",4)))return Renderer(nullptr,AtariAudioRenderer::Destroy);
    Renderer r(AtariAudioRenderer::Create(b->data(),uint32_t(b->size()),rate),AtariAudioRenderer::Destroy);
    if(r && (r->GetSongInfo().fileType==AtariAudioRenderer::eFileType::eYm)!=ym)r.reset();return r;
}
}
std::vector<std::wstring> AtariTrackInfo::Metadata() const {
    std::vector<std::wstring> r{L"Decoder: AtariAudio 1.31",L"Format: "+format};
    for(auto v: {std::make_pair(L"Titel: ",&title),std::make_pair(L"Autor: ",&author),std::make_pair(L"Jahr: ",&year),std::make_pair(L"Ripper: ",&ripper),std::make_pair(L"Converter: ",&converter)})if(!v.second->empty())r.push_back(v.first+*v.second);
    r.push_back(L"Subtunes: "+std::to_wstring(songs));r.push_back(L"YM clock: "+std::to_wstring(clock)+L" Hz");if(tickRate)r.push_back(L"Player rate: "+std::to_wstring(tickRate)+L" Hz");return r;
}
bool ReadAtariInfoMemory(const std::vector<uint8_t>& b,bool ym,AtariTrackInfo& info){
    YmTrackInfo yi;auto r=Make(b,ym,44100,yi);if(!r)return false;auto& si=r->GetSongInfo();info={};
    info.title=Wide(si.musicName);info.author=Wide(si.musicAuthor);info.format=ym?yi.format:L"SNDH";info.year=Wide(si.year);info.ripper=Wide(si.ripper);info.converter=Wide(si.converter);
    info.songs=si.subsongCount;info.defaultSong=si.defaultSubsong;info.clock=si.ym2149Clock;info.tickRate=si.playerTickRate;
    for(unsigned i=1;i<=info.songs;++i)info.durations.push_back(ym?yi.DurationSeconds():double(r->GetSubsongDurationSample(i))/44100.0);return true;
}
bool ReadAtariInfo(const std::wstring& path,bool ym,AtariTrackInfo& info){std::vector<uint8_t> b;return Read(path,b)&&ReadAtariInfoMemory(b,ym,info);}
bool PlayAtariMemory(const std::vector<uint8_t>& b,bool ym,unsigned sub,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total){
    auto cfg=audio.Settings(); if(!cfg.Valid()||cancel.load())return false;
    YmTrackInfo yi;auto r=Make(b,ym,cfg.MixerRate(),yi);if(!r){error=L"AtariAudio: ungueltige Datei.";return false;}
    if(!sub)sub=r->GetSongInfo().defaultSubsong;
    if(!r->InitSubSong(sub,true)){error=L"AtariAudio: Init fehlgeschlagen.";return false;}
    r->SetAnalogFilter(static_cast<AtariAudioRenderer::AnalogFilter>(cfg.atariAnalogFilter));
    const uint64_t duration=r->GetSubsongDurationSample(sub);
    // Unknown SNDH duration: show unknown and keep playing.
    uint64_t length=ym?uint64_t(std::ceil(yi.DurationSeconds()*cfg.sampleRate)):(duration+cfg.oversampling-1)/cfg.oversampling;
    total.store(length,std::memory_order_release);
    if(!audio.Open(error))return false;
    ConfigurableDownsampler fir(cfg,true);if(cfg.resampler)fir.SetOutputFade(cfg.sampleRate/50,length);constexpr unsigned block=512; const unsigned os=cfg.oversampling;
    std::vector<float> hi(block*os*2);std::vector<int16_t> scope(block*4);std::vector<uint32_t> vis(block*os);std::vector<float> pcm(block*2);
    const bool sampleOnly=ym&&(yi.format==L"MIX1"||yi.format.rfind(L"YMT",0)==0);
    const unsigned channels=ym?(sampleOnly?1u:3u):4u;
    uint64_t done=0;while(!cancel.load()&&(!length||done<length)){
        unsigned n=length?unsigned(std::min<uint64_t>(block,length-done)):block;std::fill(hi.begin(),hi.end(),0);std::fill(vis.begin(),vis.end(),0);
        r->AudioRenderStereoFloat(hi.data(),n*os,vis.data());if(!r->IsRunning()){error=L"AtariAudio: Emulation abgebrochen.";audio.Stop();return false;}
        for(unsigned i=0;i<n;++i)for(unsigned c=0;c<4;++c){int sum=0;if(c<channels)for(unsigned k=0;k<os;++k)sum+=int(int8_t(vis[i*os+k]>>(8*(sampleOnly?3:c))))*256;scope[i*4+c]=int16_t(sum/int(os));}
        if(fir.Process(hi.data(),n*os,pcm.data())!=n){error=L"AtariAudio: FIR-Fehler.";audio.Stop();return false;}
        const uint64_t fade=cfg.sampleRate/50;for(unsigned i=0;i<n;++i){uint64_t edge=done+i;if(length)edge=std::min(edge,length-1-done-i);if(!cfg.resampler&&edge<fade){float gain=float(edge)/float(fade);pcm[i*2]*=gain;pcm[i*2+1]*=gain;}}
        if(cancel.load())return false;audio.WriteChannelSamples(scope.data(),n,channels);if(!audio.WriteFloat(pcm.data(),n)){error=audio.LastError();return false;}done+=n;
    }
    if(cancel.load())return false;return audio.Drain();
}
bool PlayAtari(const std::wstring& path,bool ym,unsigned sub,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total){std::vector<uint8_t> b;if(!Read(path,b)){error=L"AtariAudio: Datei konnte nicht gelesen werden.";return false;}return PlayAtariMemory(b,ym,sub,cancel,audio,error,total);}
