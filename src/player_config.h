#pragma once
#include "audio_settings.h"
#include "audio_dsp.h"
#include "tracker_codec.h"
#include "ui_theme.h"
#include "spectrum_colors.h"
#include <charconv>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unordered_set>
#include <vector>
#include <utility>

// Portable, versioned plain-text configuration. No platform or audio I/O.
namespace player_config {
enum class PlaylistSourceKind { Folder, Zip };
struct PlaylistSource {
    PlaylistSourceKind kind = PlaylistSourceKind::Folder;
    std::string path; // absolute UTF-8 filesystem path, never a song or ZIP member
};
inline bool SamePlaylistSources(const std::vector<PlaylistSource>& a, const std::vector<PlaylistSource>& b) {
    if (a.size()!=b.size()) return false;
    for (size_t i=0;i<a.size();++i)
        if (a[i].kind!=b[i].kind || a[i].path!=b[i].path) return false;
    return true;
}
inline constexpr size_t kMaxBytes = 32768;
inline constexpr size_t kMaxPlaylistSources = 5000;
inline bool ValidSource(const PlaylistSource& source) {
    if (source.kind != PlaylistSourceKind::Folder && source.kind != PlaylistSourceKind::Zip) return false;
    if (source.path.empty() || source.path.size() > kMaxBytes) return false;
    for (unsigned char c : source.path) if (c < 32 || c == 127) return false;
    return true;
}
inline std::string EncodeSourcePath(std::string_view path) {
    std::string out;
    for (char c : path) {
        if (c == '%') out += "%25";
        else if (c == ' ') out += "%20";
        else out += c;
    }
    return out;
}
inline bool DecodeSourcePath(std::string_view value, std::string& path) {
    path.clear();
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '%') path += value[i];
        else {
            if (value.substr(i,3) == "%25") path += '%';
            else if (value.substr(i,3) == "%20") path += ' ';
            else return false;
            i += 2;
        }
    }
    return !path.empty();
}
struct Config {
    AudioSettings audio{};
    audio_dsp::Settings dsp{};
    int codec = static_cast<int>(TrackerCodec::Nsp);
    bool manualCodec = false;
    int volume = 100, opacity = 80, waveformHz = 15, stereoMono = 50, queueBlocks = 12;
    int scalePercent = 70, spectrumProfile = 0, theme = 1;
    bool spectrum = false, repeat = false;
    std::vector<PlaylistSource> playlistSources;
};

// Keys and units are part of the version-1 file format. Only GUI-selected
// audio settings are stored; the UADE per-decoder FIR override is derived.
template<class C, class F> void Visit(C& c, F&& f) {
    f("sample_rate_hz", c.audio.sampleRate);
    f("output_bits", c.audio.outputBits);
    f("oversampling", c.audio.oversampling);
    f("atari_analog_filter", c.audio.atariAnalogFilter);
    f("resampler", c.audio.resampler);
    f("soxr_quality_recipe", c.audio.soxrQuality);
    f("soxr_phase", c.audio.soxrPhase);
    f("codec", c.codec); f("manual_codec", c.manualCodec);
    f("volume_percent", c.volume); f("opacity_percent", c.opacity);
    f("waveform_hz", c.waveformHz); f("stereo_mono_percent", c.stereoMono);
    f("audio_buffer_blocks", c.queueBlocks); f("window_scale_percent", c.scalePercent);
    f("spectrum_mode", c.spectrum); f("spectrum_profile", c.spectrumProfile);
    f("ui_theme", c.theme); f("repeat_current", c.repeat); f("eq_enabled", c.dsp.equalizer);
    const char* keys[] = {"eq_31_db","eq_63_db","eq_125_db","eq_250_db","eq_500_db",
        "eq_1k_db","eq_2k_db","eq_4k_db","eq_8k_db","eq_16k_db"};
    for (size_t i=0;i<c.dsp.bands.size();++i) f(keys[i], c.dsp.bands[i]);
    f("preamp_db", c.dsp.preamp); f("crystalizer_tenths", c.dsp.crystal);
    f("bs2b_enabled", c.dsp.bauer); f("bs2b_feed_tenths_db", c.dsp.feed);
    f("bs2b_cutoff_hz", c.dsp.cutoff);
}
inline bool Valid(const Config& c) {
    const auto in=[](int v,int a,int b){return v>=a&&v<=b;};
    if (!c.audio.Valid() || c.audio.firQualityFactor != 0 ||
        !in(c.codec,0,static_cast<int>(TrackerCodec::Frodo)) ||
        !in(c.volume,0,120)||!in(c.opacity,10,90)||!in(c.waveformHz,10,30)||
        !in(c.stereoMono,0,100)||!in(c.queueBlocks,4,20)||
        (c.scalePercent!=50&&c.scalePercent!=70&&c.scalePercent!=100)||
        !in(c.spectrumProfile,0,static_cast<int>(spectrum_colors::kProfiles.size())-1)||!ui_theme::Valid(c.theme)||!in(c.dsp.preamp,-24,12)||
        !in(c.dsp.crystal,0,audio_dsp::kCrystalizerMax)||!in(c.dsp.feed,10,150)||
        !in(c.dsp.cutoff,300,2000)) return false;
    for(int b:c.dsp.bands) if(!in(b,-12,12)) return false;
    if(c.playlistSources.size()>kMaxPlaylistSources) return false;
    for(const auto& source:c.playlistSources) if(!ValidSource(source)) return false;
    return true;
}
inline bool SameAudio(const AudioSettings& a, const AudioSettings& b) {
    return a.sampleRate==b.sampleRate && a.outputBits==b.outputBits && a.oversampling==b.oversampling &&
        a.firQualityFactor==b.firQualityFactor && a.atariAnalogFilter==b.atariAnalogFilter &&
        a.resampler==b.resampler && a.soxrQuality==b.soxrQuality && a.soxrPhase==b.soxrPhase;
}
inline std::string Serialize(const Config& c) {
    std::string s = "# ModS3MPlayer configuration (plain text)\n"
        "# Boolean: 0=off, 1=on. Resampler: 0=Blackman, 1=SoXR.\n"
        "# SoXR recipe: 4=20 bit, 5=24 bit, 6=28 bit, 7=32 bit.\n"
        "# SoXR phase: 50=Linear, 25=Intermediate, 0=Minimum.\n"
        "# Atari filter: 0=Unfiltered, 1=STF, 2=PWM.\n"
        "# Codec: 0=NSP, 1=OpenMPT, 2=UADE, 3=Native, 4=reSID, 5=FastSID,\n"
        "# 6=SidplayFP, 7=AtariAudio, 8=GME, 9=VGM, 10=ASAP, 11=MikMod, 12=SC68, 13=Frodo.\n"
        "# Spectrum profile: 0..43. Crystalizer and BS2B feed: tenths.\n"
        "# UI theme: 1=Flat Glas, 2=Arctic Blue, 3=Aqua Mint, 4=Amiga Workbench,\n"
        "# 5=Graphite, 6=Champagne, 7=Emerald Glass, 8=Slate Violet.\n"
        "format_version=1\n";
    Visit(c,[&](const char* key,const auto& value){s+=key;s+='=';s+=std::to_string(static_cast<int>(value));s+='\n';});
    for(size_t i=0;i<c.playlistSources.size();++i) {
        const auto& source=c.playlistSources[i];
        s+="playlist_source_"+std::to_string(i)+"=";
        s+=source.kind==PlaylistSourceKind::Folder?"folder|":"zip|";
        s+=EncodeSourcePath(source.path);s+='\n';
    }
    return s;
}
inline std::string_view Trim(std::string_view v) {
    const auto a=v.find_first_not_of(" \t\r");
    if(a==v.npos) return {};
    return v.substr(a,v.find_last_not_of(" \t\r")-a+1);
}
// Missing numeric keys retain current settings; absent playlist sources mean empty. Unknown, duplicate, invalid or
// out-of-range entries reject the whole file (no partial application).
inline bool Parse(std::string_view text, Config& output, std::string& error) {
    error.clear();
    if(text.size()>kMaxBytes){error="Configuration exceeds 32 KiB.";return false;}
    if(text.substr(0,3)=="\xEF\xBB\xBF") text.remove_prefix(3);
    Config next=output;
    next.playlistSources.clear();
    std::unordered_set<std::string> seen;
    bool version=false;
    size_t lineNo=0;
    while(!text.empty()) {
        ++lineNo;
        const auto end=text.find('\n');
        auto line=Trim(text.substr(0,end));
        text=end==text.npos?std::string_view{}:text.substr(end+1);
        if(line.empty()||line.front()=='#'||line.front()==';') continue;
        auto fail=[&](const char* why){error="Line "+std::to_string(lineNo)+": "+why;return false;};
        const auto split=line.find('=');
        if(split==line.npos) return fail("Expected key=value.");
        const auto key=Trim(line.substr(0,split)), val=Trim(line.substr(split+1));
        if(key.empty()||val.empty()) return fail("Missing key or value.");
        if(!seen.emplace(key).second) return fail("Duplicate key.");
        constexpr std::string_view prefix="playlist_source_";
        if(key.substr(0,prefix.size())==prefix) {
            if(next.playlistSources.size()>=kMaxPlaylistSources ||
               key.substr(prefix.size())!=std::to_string(next.playlistSources.size()))
                return fail("Invalid or out-of-order playlist source index.");
            PlaylistSource source;
            if(val.substr(0,7)=="folder|") {source.kind=PlaylistSourceKind::Folder;}
            else if(val.substr(0,4)=="zip|") {source.kind=PlaylistSourceKind::Zip;}
            else return fail("Invalid playlist source kind.");
            const auto payload=val.substr(source.kind==PlaylistSourceKind::Folder?7:4);
            if(!DecodeSourcePath(payload,source.path)||!ValidSource(source))
                return fail("Invalid playlist source path.");
            next.playlistSources.push_back(std::move(source));continue;
        }
        int n=0;const auto r=std::from_chars(val.data(),val.data()+val.size(),n);
        if(r.ec!=std::errc{}||r.ptr!=val.data()+val.size()) return fail("Expected integer value.");
        if(key=="format_version") {if(n!=1)return fail("Unsupported format version.");version=true;continue;}
        // Accept obsolete settings in old portable configurations, without restoring Classic.
        if(key=="uade_hippel_st_classic") {if(n!=0&&n!=1)return fail("Invalid value.");continue;}
        bool found=false, valid=true;
        Visit(next,[&](const char* name,auto& field){
            if(key!=name)return;
            found=true;
            using T=std::decay_t<decltype(field)>;
            if constexpr(std::is_same_v<T,bool>) {if(n!=0&&n!=1){valid=false;return;}}
            else if constexpr(std::is_unsigned_v<T>) {if(n<0){valid=false;return;}}
            field=static_cast<T>(n);
        });
        if(!found)return fail("Unknown key.");
        if(!valid)return fail("Invalid value.");
    }
    if(!version){error="Missing format_version=1.";return false;}
    if(!Valid(next)){error="One or more settings are outside their allowed range.";return false;}
    output=next;return true;
}
} // namespace player_config
