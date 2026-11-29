#include "tfmx_engine.h"
#include "audio_waveout.h"
#include "fc_engine.h"
#include <algorithm>
#include <array>
#include <cwctype>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

namespace {
constexpr wchar_t kPrefix[]=L"{TFMX}:";
constexpr size_t kPrefixLength = sizeof(kPrefix) / sizeof(kPrefix[0]) - 1;
bool GetTune(const std::wstring& track,TfmxTune& tune,std::wstring& error,bool content) {
    std::wstring archive;size_t index=0;
    if(!TfmxSplitPath(track,archive,index)) {archive=track;index=0;}
    std::vector<TfmxTune> tunes;
    if(!ListTfmxTunes(archive,tunes,error,content)||index>=tunes.size())return false;
    tune=std::move(tunes[index]);return true;
}
}
std::wstring TfmxTrackPath(const std::wstring& archive,size_t index) {
    return std::wstring(kPrefix)+std::to_wstring(index)+L"|"+archive;
}
bool TfmxSplitPath(const std::wstring& encoded,std::wstring& archive,size_t& index) {
    if(encoded.rfind(kPrefix,0)!=0)return false;
    // Keep the synthetic playlist prefix intact. "{TFMX}:" is SEVEN
    // characters long: the old offset 6 included its ':' in the numeric
    // index (":0"), so every LHA entry failed decoding and was dispatched
    // to the MOD/S3M decoder instead of the TFMX engine.
    const size_t separator=encoded.find(L'|',kPrefixLength);
    if(separator==std::wstring::npos||separator<=kPrefixLength)return false;
    try {
        const std::wstring text=encoded.substr(kPrefixLength,separator-kPrefixLength);
        if(text.find_first_not_of(L"0123456789")!=std::wstring::npos)return false;
        index=static_cast<size_t>(std::stoul(text));
    }catch(...){return false;}
    archive=encoded.substr(separator+1);
    return !archive.empty()&&index<256;
}
bool TfmxIsTrack(const std::wstring& path) {
    std::wstring real;size_t index=0;
    if(TfmxSplitPath(path,real,index))return true;
    const std::wstring filename=std::filesystem::path(path).filename().wstring();
    if(filename.size()>5) {
        std::wstring prefix=filename.substr(0,5);
        for(wchar_t& c:prefix)c=static_cast<wchar_t>(towlower(static_cast<wint_t>(c)));
        if(prefix==L"mdat."||prefix==L"smpl.")return true;
    }
    return false;
}
bool TfmxExpand(const std::wstring& source,std::vector<std::wstring>& result) {
    std::wstring error;std::vector<TfmxTune> tunes;
    if(!ListTfmxTunes(source,tunes,error,false))return false;
    for(size_t i=0;i<tunes.size();++i)result.push_back(TfmxTrackPath(source,i));
    return true;
}
std::wstring TfmxTitle(const std::wstring& path) {
    TfmxTune tune;std::wstring error;
    return GetTune(path,tune,error,false)?tune.name:L"TFMX";
}
bool ReadTfmxTrackInfo(const std::wstring& path, AmigaTuneInfo& info) {
    info = {};
    TfmxTune tune;
    std::wstring error;
    if (!GetTune(path, tune, error, true)) return false;
    const auto packed = tune.smpl.empty() ? tune.mdat : MakeTfmxPak(tune.mdat, tune.smpl);
    return !packed.empty() && ProbeAmigaMemory(packed, info);
}
std::vector<std::wstring> TfmxMetadata(const std::wstring& path) {
    TfmxTune tune; std::wstring error;
    if (!GetTune(path,tune,error,true)) return {};
    const auto packed = tune.smpl.empty() ? tune.mdat : MakeTfmxPak(tune.mdat, tune.smpl);
    AmigaTuneInfo info;
    if (ProbeAmigaMemory(packed,info)) {
        if (!info.format.empty()) tune.information.insert(tune.information.begin(),info.format);
        if (!info.title.empty()) tune.information.push_back(info.title);
        if (!info.artist.empty()) tune.information.push_back(info.artist);
        if (!info.game.empty()) tune.information.push_back(info.game);
        if (info.durationMs) tune.information.push_back(L"Laufzeit: " +
            std::to_wstring(info.durationMs / 60000) + L":" +
            (info.durationMs / 1000 % 60 < 10 ? L"0" : L"") +
            std::to_wstring(info.durationMs / 1000 % 60));
    }
    return tune.information;
}
unsigned TfmxSubtuneCount(const std::wstring& path) {
    TfmxTune tune;std::wstring error;
    return GetTune(path,tune,error,false)?static_cast<unsigned>(tune.subtunes.size()):0;
}
bool PlayTfmx(const std::wstring& path, unsigned subtuneIndex,
              const std::atomic_bool& cancel, WaveOutSink& audio,
              std::wstring& error, std::atomic<uint64_t>& totalFrames) {
    TfmxTune tune;
    if (!GetTune(path,tune,error,true) || cancel.load()) return false;
    const auto packed = tune.smpl.empty() ? tune.mdat : MakeTfmxPak(tune.mdat, tune.smpl);
    if (packed.empty()) { error=L"Amiga-Modul zu groß oder unvollständig."; return false; }
    // Unlike the old player, no C sequencer / Paula mixer is loaded.
    return PlayAmigaMemory(packed, subtuneIndex, cancel, audio, error, totalFrames);
}
