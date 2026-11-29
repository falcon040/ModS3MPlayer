#include "tfmx_archive.h"
#include "fc_engine.h"
#include "codec_support.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "tfmx_lha.h"
namespace {
namespace fs=std::filesystem;
std::string lower(std::string s) {
    for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::wstring widen(const std::string& s) {
    // TFMX filenames and annotations are mostly ASCII/Latin-1.
    std::wstring w;
    for(char raw:s) {
        const auto c = static_cast<unsigned char>(raw);
        w.push_back(c<32?L' ':static_cast<wchar_t>(c));
    }
    return w;
}
std::string trim(const std::string& input) {
    const size_t start=input.find_first_not_of(" \r\n\t\0",0);
    if(start==std::string::npos)return {};
    size_t end=input.find_last_not_of(" \r\n\t\0");
    return input.substr(start,end-start+1);
}
bool readFile(const fs::path& path,std::vector<uint8_t>& bytes) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f)return false;
    const std::streamoff size=f.tellg();
    if(size<0||size>32LL*1024*1024)return false;
    bytes.resize(static_cast<size_t>(size));f.seekg(0);
    return static_cast<bool>(f.read(reinterpret_cast<char*>(bytes.data()),size));
}
std::string baseName(std::string name) {
    const size_t zero=name.find('\0');if(zero!=std::string::npos)name.resize(zero);
    std::replace(name.begin(),name.end(),'\\','/');
    return name;
}
std::string metadataFromLha(const std::string& raw) {
    const size_t zero=raw.find('\0');
    return zero==std::string::npos?std::string{}:trim(raw.substr(zero+1));
}
std::string pairId(const std::string& name) {
    const std::string path=lower(baseName(name));
    auto slash=path.find_last_of('/');
    const size_t start=slash==std::string::npos?0:slash+1;
    if(path.compare(start,5,"mdat.")==0 || path.compare(start,5,"smpl.")==0)
        return path.substr(0,start)+path.substr(start+5);
    return {};
}
std::string diskMatch(const fs::path& p,const std::string& prefix) {
    std::string stem=p.filename().string();
    if(lower(stem).rfind("mdat.",0)==0||lower(stem).rfind("smpl.",0)==0)
        return prefix+stem.substr(5);
    return {};
}
void addTune(std::vector<TfmxTune>& tunes,const std::string& label,
             const std::string& annotation,const std::vector<uint8_t>& music,
             const std::vector<uint8_t>& samples,bool includeContents) {
    if(music.empty()||samples.empty())return;
    // Try the native decoder for metadata, without rejecting a named pair
    // that may still be playable by UADE.
    const auto packed=MakeTfmxPak(music,samples);
    AmigaTuneInfo info;
    if(packed.empty())return;
    // Native metadata is optional for an MDAT/SMPL pair: UADE may support
    // a variant the internal decoder does not understand.
    ProbeAmigaMemory(packed,info);
    TfmxTune t;
    for(unsigned i=0;i<info.songs;++i)t.subtunes.push_back(i);
    t.name=widen(label);
    if(includeContents) {t.mdat=music;t.smpl=samples;}
    if(!annotation.empty())t.information.push_back(widen(annotation));
    if(music.size()>=256 && std::memcmp(music.data(),"TFMX-SONG",9)==0)
    for(unsigned i=0;i<6;i++) {
        const unsigned char* row=music.data()+16+i*40;
        size_t n=0;while(n<40 && row[n])++n;
        std::string line=trim(std::string((const char*)row,n));
        if(line.empty()||lower(line)=="(empty)")continue;
        if(std::find(t.information.begin(),t.information.end(),widen(line))==t.information.end())
            t.information.push_back(widen(line));
    }
    if (info.songs) t.information.push_back(L"Subtunes: "+std::to_wstring(info.songs));
    tunes.push_back(std::move(t));
}
void addStandalone(std::vector<TfmxTune>& tunes, const std::string& label,
                   const std::string& annotation,
                   const std::vector<uint8_t>& data, bool includeContents) {
    AmigaTuneInfo info;
    if (data.empty() || MikModOnlyName(widen(label)) || ExtraTrackerName(widen(label)) || CodecExtension(widen(label))==L".s3m" || CodecExtension(widen(label))==L".xm") return;
    // ASAP files are imported as RAM entries (including sample companions).
    // Keep the existing Amiga FC path for non-Atari FC files.
    if (AsapNameCandidate(widen(label)) && (CodecExtension(widen(label)) != L".fc" ||
        (data.size() >= 899 && data[0] == 0x26 && data[1] == 0x23))) return;
    // Preserve content-validated native entries; admit additional UADE
    // candidates from the same name table used by ZIP and the file dialog.
    if (!ProbeAmigaMemory(data,info) && !UadeCanTry(widen(label)) && !YmNameCandidate(widen(label)) && !SndhNameCandidate(widen(label)) && !GmeNameCandidate(widen(label)) && !VgmNameCandidate(widen(label)) &&
        CodecExtension(widen(label)) != L".dat") return;
    TfmxTune tune;
    tune.name = widen(label);
    for (unsigned i = 0; i < info.songs; ++i) tune.subtunes.push_back(i);
    if (includeContents) tune.mdat = data; // no companion sample file
    if (!info.format.empty()) tune.information.push_back(info.format);
    if (!annotation.empty()) tune.information.push_back(widen(annotation));
    if (info.songs) tune.information.push_back(L"Subtunes: " + std::to_wstring(info.songs));
    tunes.push_back(std::move(tune));
}
} // anonymous

bool ListTfmxTunes(const std::wstring& path,std::vector<TfmxTune>& tunes,
                   std::wstring& error,bool includeContents) {
    tunes.clear();error.clear();
    const fs::path p(path);
    std::wstring ext=p.extension().wstring();
    for(wchar_t& c:ext)c=static_cast<wchar_t>(towlower(static_cast<wint_t>(c)));
    const std::string filename=lower(p.filename().string());
    if(ext==L".lha"||ext==L".lzh") {
        std::vector<uint8_t> bytes;
        if(!readFile(p,bytes)) {error=L"LHA-Archiv konnte nicht geöffnet werden.";return false;}
        std::vector<tfmx_lha::Entry> entries;
        std::string why;
        if(!tfmx_lha::extract(bytes,entries,why)) {error=L"LHA-Archiv nicht lesbar oder nicht unterstützt.";return false;}
        std::map<std::string,const tfmx_lha::Entry*> sampleMap;
        for(const auto& e:entries)if(lower(baseName(e.name)).find("smpl.")!=std::string::npos)
            sampleMap.emplace(pairId(e.name),&e);
        for(const auto& e:entries) {
            const std::string lowerName=lower(baseName(e.name));
            const auto slash=lowerName.find_last_of('/');
            if(lowerName.compare(slash==std::string::npos?0:slash+1,5,"mdat.")!=0)continue;
            auto it=sampleMap.find(pairId(e.name));
            const std::string clean=baseName(e.name);
            const size_t dot=clean.find_last_of('/');
            const std::string display=clean.substr(dot==std::string::npos?0:dot+1);
            if (it != sampleMap.end())
                addTune(tunes,display.substr(5),metadataFromLha(e.name),
                        e.bytes,it->second->bytes,includeContents);
            else addStandalone(tunes,display,metadataFromLha(e.name),e.bytes,includeContents);
        }
        // An LHA may also carry complete Future Composer / Hippel / DNS
        // modules rather than paired TFMX files. Inspect their bytes with
        // the same library, and add each only once.
        for (const auto& e : entries) {
            const std::string clean = lower(baseName(e.name));
            const size_t slash = clean.find_last_of('/');
            const size_t at = slash==std::string::npos ? 0 : slash+1;
            if (clean.compare(at,5,"mdat.")==0 ||
                clean.compare(at,5,"smpl.")==0) continue;
            const std::string fullName = baseName(e.name);
            const size_t endSlash = fullName.find_last_of('/');
            const std::string display = fullName.substr(endSlash==std::string::npos ? 0 : endSlash+1);
            if (!display.empty()) addStandalone(tunes,display,metadataFromLha(e.name),
                                                 e.bytes,includeContents);
        }
    } else if(filename.rfind("mdat.",0)==0||filename.rfind("smpl.",0)==0) {
        const bool isMusic=filename.rfind("mdat.",0)==0;
        const fs::path music=isMusic?p:p.parent_path()/diskMatch(p,"mdat.");
        const fs::path samples=isMusic?p.parent_path()/diskMatch(p,"smpl."):p;
        std::vector<uint8_t> md,sm;
        if(readFile(music,md)) {
            if(readFile(samples,sm))
                addTune(tunes,p.filename().string().substr(5),"",md,sm,includeContents);
            else if(isMusic) addStandalone(tunes,p.filename().string(),"",md,includeContents);
        }
    }
    if(tunes.empty()){error=L"Kein gültiges TFMX-MDAT/SMPL-Paar gefunden.";return false;}
    return true;
}
