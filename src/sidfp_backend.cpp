#include "sidfp_backend.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <residfp.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>

namespace {
constexpr size_t kMaxBytes=65536+0x7c+2;
std::wstring Widen(const char* s) {
    std::wstring result;
    if (s) for (; *s; ++s) result.push_back(static_cast<unsigned char>(*s));
    return result;
}
std::vector<uint8_t> Read(const std::wstring& path) {
    std::ifstream stream(std::filesystem::path(path),std::ios::binary|std::ios::ate);
    const auto size=stream.tellg();
    if (size<=0 || size>static_cast<std::streamoff>(kMaxBytes)) return {};
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char*>(bytes.data()),size)) return {};
    return bytes;
}
bool Header(const std::vector<uint8_t>& b) {
    return b.size()>=0x76 && b.size()<=kMaxBytes &&
        (!std::memcmp(b.data(),"PSID",4) || !std::memcmp(b.data(),"RSID",4));
}
SidFpInfo Info(SidTune& tune, const std::vector<uint8_t>& bytes) {
    SidFpInfo out;
    if (!tune.getStatus()) return out;
    const auto* i=tune.getInfo();
    if (!i || i->songs()==0 || i->songs()>256 || i->startSong()==0 || i->startSong()>i->songs() || i->sidChips()<1 || i->sidChips()>3) return out;
    out.songs=i->songs(); out.startSong=i->startSong(); out.chips=i->sidChips();
    out.version=(unsigned(bytes[4])<<8)|bytes[5]; out.rsid=bytes[0]=='R';
    out.requiresBasicRom=i->compatibility()==SidTuneInfo::COMPATIBILITY_BASIC;
    out.format=std::wstring(out.rsid?L"RSID v":L"PSID v")+std::to_wstring(out.version);
    out.ntsc=i->clockSpeed()==SidTuneInfo::CLOCK_NTSC;
    unsigned first=6581;
    for(unsigned chip=0;chip<out.chips;++chip) {
        const auto model=i->sidModel(chip);
        const unsigned effective=model==SidTuneInfo::SIDMODEL_8580?8580u:model==SidTuneInfo::SIDMODEL_6581?6581u:first;
        if(!chip) first=effective;
        else out.soundChips+=L" / ";
        out.soundChips+=L"MOS "+std::to_wstring(effective);
    }
    if (i->numberOfInfoStrings()>0) out.title=Widen(i->infoString(0));
    if (i->numberOfInfoStrings()>1) out.author=Widen(i->infoString(1));
    if (i->numberOfInfoStrings()>2) out.released=Widen(i->infoString(2));
    return out;
}
}
std::vector<std::wstring> SidFpInfo::Metadata() const {
    std::vector<std::wstring> lines;
    if (!*this) return lines;
    if (!title.empty()) lines.push_back(L"Titel: "+title);
    if (!author.empty()) lines.push_back(L"Autor: "+author);
    if (!released.empty()) lines.push_back(L"Copyright: "+released);
    lines.push_back(L"Format: "+format);
    if (requiresBasicRom) lines.push_back(L"Benötigt BASIC-/KERNAL-ROMs");
    lines.push_back(L"SID-Chips: "+std::to_wstring(chips));
    lines.push_back(L"Subsongs: "+std::to_wstring(songs)+L" / Start: "+std::to_wstring(startSong));
    return lines;
}
SidFpInfo ReadSidFpInfoMemory(const std::vector<uint8_t>& bytes) {
    if (!Header(bytes)) return {};
    SidTune tune(bytes.data(),static_cast<uint_least32_t>(bytes.size()));
    return Info(tune,bytes);
}
SidFpInfo ReadSidFpInfo(const std::wstring& path) { return ReadSidFpInfoMemory(Read(path)); }

bool PlaySidFpMemory(const std::vector<uint8_t>& bytes, const std::atomic_bool& cancel,
                     WaveOutSink& audio, std::wstring& error, std::atomic<uint64_t>& totalFrames,
                     unsigned subSong) {
    if (!Header(bytes)) { error=L"SidplayFP benötigt eine vollständige PSID/RSID-Datei."; return false; }
    SidTune tune(bytes.data(),static_cast<uint_least32_t>(bytes.size()));
    const auto info=Info(tune,bytes);
    if (!info) { error=L"SidplayFP: "+Widen(tune.statusString()); return false; }
    if (info.requiresBasicRom) { error=L"RSID BASIC benötigt C64-ROMs."; return false; }
    if (subSong>info.songs) { error=L"SidplayFP: ungültiger Subsong."; return false; }
    tune.selectSong(subSong?subSong:info.startSong);
    if (cancel.load()) return false;
    // Builder must outlive the player. C64 ROMs are not redistributed.
    ReSIDfpBuilder builder("reSIDfp");
    if (builder.create(info.chips)!=info.chips) { error=L"SidplayFP: "+Widen(builder.error()); return false; }
    builder.setVoiceStereo(info.chips==1);
    sidplayfp player;
    const auto settings=audio.Settings();
    SidConfig cfg=player.config();
    cfg.frequency=settings.MixerRate(); cfg.playback=SidConfig::STEREO;
    cfg.sidEmulation=&builder;
    cfg.samplingMethod=SidConfig::RESAMPLE_INTERPOLATE;
    cfg.powerOnDelay=0; // reproducible start
    if (!player.config(cfg) || !player.load(&tune)) { error=L"SidplayFP: "+Widen(player.error()); return false; }
    if (cancel.load()) return false;
    constexpr unsigned block=2048;
    const uint64_t length=uint64_t(settings.sampleRate)*300;
    totalFrames.store(length,std::memory_order_release);
    if (!audio.Open(error)) return false;
    ConfigurableDownsampler fir(settings);if(settings.resampler&&info.chips>1)fir.SetMixedScopes();
    std::vector<float> pcm(block*settings.oversampling*2); std::vector<int16_t> scope(block*4);
    std::vector<float> stereo(block*2);
    std::vector<int16_t> voiceScope(info.chips==1?block*settings.oversampling*3:0);
    for (uint64_t done=0; done<length && !cancel.load();) {
        const auto frames=static_cast<unsigned>(std::min<uint64_t>(block,length-done));
        const unsigned high=frames*settings.oversampling;
        // Legacy upstream PCM API returns the number of interleaved samples.
        const auto produced=player.playFloat(pcm.data(),high*2,info.chips==1?voiceScope.data():nullptr);
        if (produced!=high*2 || !player.isPlaying()) {
            error=L"SidplayFP: "+Widen(player.error()); return false;
        }
        if (cancel.load()) return false;
        if (fir.Process(pcm.data(),high,stereo.data())!=frames) { error=L"SidplayFP: FIR-Blocklänge."; return false; }
        for (unsigned j=0;j<frames;++j) {
            if (info.chips==1) {
                for (unsigned k=0;k<3;++k) {
                    int sum=0;
                    for(unsigned t=0;t<settings.oversampling;++t) sum+=voiceScope[3*(j*settings.oversampling+t)+k];
                    scope[4*j+k]=static_cast<int16_t>(sum/int(settings.oversampling));
                }
                scope[4*j+3]=0;
            } else {
                scope[4*j]=static_cast<int16_t>(std::clamp(stereo[2*j]*32768.f,-32768.f,32767.f));
                scope[4*j+1]=static_cast<int16_t>(std::clamp(stereo[2*j+1]*32768.f,-32768.f,32767.f));
                scope[4*j+2]=scope[4*j+3]=0;
            }
        }
        audio.WriteChannelSamples(scope.data(),frames,info.chips==1?3:2);
        if (!audio.WriteFloat(stereo.data(),frames)) { error=audio.LastError(); return false; }
        done+=frames;
    }
    if (cancel.load()) return false;
    if (!audio.Drain()) { error=audio.LastError(); return false; }
    return !cancel.load();
}
bool PlaySidFp(const std::wstring& path, const std::atomic_bool& cancel,
               WaveOutSink& audio, std::wstring& error, std::atomic<uint64_t>& totalFrames,
               unsigned subSong) {
    return PlaySidFpMemory(Read(path),cancel,audio,error,totalFrames,subSong);
}
