#include "player_config.h"
#include "spectrum_colors.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>
using namespace player_config;
int main() {
    unsigned roundTrips=0, invalid=0;
    std::mt19937 rng(20261129);
    auto randInt=[&](int lo,int hi){return std::uniform_int_distribution<int>(lo,hi)(rng);};
    for(int i=0;i<2000;++i){
        Config c;
        c.audio.sampleRate=randInt(0,1)?44100:48000;
        c.audio.outputBits=randInt(0,1)?16:32;
        c.audio.oversampling=2u<<randInt(0,2);
        c.audio.atariAnalogFilter=randInt(0,2);c.audio.resampler=randInt(0,1);
        c.audio.soxrQuality=randInt(4,7);c.audio.soxrPhase=25*randInt(0,2);
        c.codec=randInt(0,13);c.manualCodec=randInt(0,1);c.volume=randInt(0,120);
        c.opacity=randInt(10,90);c.waveformHz=randInt(10,30);c.stereoMono=randInt(0,100);
        c.queueBlocks=randInt(4,20);const int scales[]={50,70,100};c.scalePercent=scales[randInt(0,2)];
        c.spectrum=randInt(0,1);c.spectrumProfile=randInt(0,43);c.repeat=randInt(0,1);c.theme=randInt(1,8);
        c.dsp.equalizer=randInt(0,1);for(auto& b:c.dsp.bands)b=randInt(-12,12);
        c.dsp.preamp=randInt(-24,12);c.dsp.crystal=randInt(0,30);c.dsp.bauer=randInt(0,1);
        c.dsp.feed=randInt(10,150);c.dsp.cutoff=randInt(300,2000);
        assert(Valid(c));const auto text=Serialize(c);Config loaded;std::string error;
        assert(Parse(text,loaded,error));assert(error.empty());assert(Serialize(loaded)==text);
        assert(SameAudio(c.audio,loaded.audio));++roundTrips;
    }
    Config c;std::string error;
    assert(Parse("\xEF\xBB\xBF# comment\r\nformat_version = 1\r\n; comment\r\nvolume_percent = 77\r\neq_16k_db=-12",c,error));
    assert(c.volume==77&&c.dsp.bands[9]==-12&&c.opacity==80);
    assert(c.theme==1);
    c.theme=8;assert(Parse("format_version=1\nvolume_percent=77\n",c,error)&&c.theme==8);
    for(int old:{0,1}) {
        assert(Parse("format_version=1\nuade_hippel_st_classic="+std::to_string(old)+"\nvolume_percent=77\n",c,error));
        assert(c.volume==77 && Serialize(c).find("uade_hippel_st_classic")==std::string::npos);
    }
    const auto before=Serialize(c);
    const std::vector<std::string> malformed={"", "format_version=2", "format_version=1\nvolume_percent=4\nvolume_percent=5", "format_version=1\nunknown=0", "format_version=1\nvolume_percent=2foo", "format_version=1\nvolume_percent=999999999999999", "format_version=1\nnoequals", "format_version=1\n=1", "format_version=1\nvolume_percent=", "format_version=1\nformat_version=1", std::string(kMaxBytes+1,'x')};
    auto reject=[&](const std::string& text){assert(!Parse(text,c,error));assert(!error.empty());assert(Serialize(c)==before);++invalid;};
    for(const auto& text:malformed) reject(text);
    // All user settings are validated, including both sides of each range.
    const std::pair<const char*,std::pair<int,int>> invalidValues[]={
        {"sample_rate_hz",{-1,44101}},{"output_bits",{0,24}},{"oversampling",{1,16}},
        {"atari_analog_filter",{-1,3}},{"uade_hippel_st_classic",{-1,2}},{"resampler",{-1,2}},{"soxr_quality_recipe",{3,8}},
        {"soxr_phase",{1,100}},{"codec",{-1,14}},{"manual_codec",{-1,2}},
        {"volume_percent",{-1,121}},{"opacity_percent",{9,91}},{"waveform_hz",{9,31}},
        {"stereo_mono_percent",{-1,101}},{"audio_buffer_blocks",{3,21}},
        {"window_scale_percent",{49,101}},{"spectrum_mode",{-1,2}},{"spectrum_profile",{-1,44}},
        {"ui_theme",{0,9}},{"repeat_current",{-1,2}},{"eq_enabled",{-1,2}}, {"preamp_db",{-25,13}},
        {"crystalizer_tenths",{-1,31}},{"bs2b_enabled",{-1,2}},
        {"bs2b_feed_tenths_db",{9,151}},{"bs2b_cutoff_hz",{299,2001}}};
    for(const auto& p:invalidValues)for(int val:{p.second.first,p.second.second})
        reject(std::string("format_version=1\n") + (std::string(p.first)=="volume_percent"?"":"volume_percent=70\n") + p.first+"="+std::to_string(val));
    const char* bands[]={"eq_31_db","eq_63_db","eq_125_db","eq_250_db","eq_500_db","eq_1k_db","eq_2k_db","eq_4k_db","eq_8k_db","eq_16k_db"};
    for(auto key:bands)for(int val:{-13,13})reject(std::string("format_version=1\n")+key+"="+std::to_string(val));
    Config roots;
    roots.playlistSources={{PlaylistSourceKind::Folder,u8"C:\\Musik\\ÄÖ 日本語 %20"},{PlaylistSourceKind::Zip,u8"D:\\ZIP Sammlung\\Test=1.zip"}};
    assert(Valid(roots));
    const auto rootText=Serialize(roots);
    Config restored;assert(Parse(rootText,restored,error)&&Serialize(restored)==rootText);
    assert(restored.playlistSources.size()==2&&restored.playlistSources[0].path==roots.playlistSources[0].path&&restored.playlistSources[1].path==roots.playlistSources[1].path);
    for(const std::string bad:{"playlist_source_1=folder|C:/music","playlist_source_0=track|C:/a.mod","playlist_source_0=folder|","playlist_source_0=zip|C:/bad%00.zip","playlist_source_0=zip|C:/bad%xx.zip","playlist_source_0=zip|C:/a.zip\nplaylist_source_0=zip|C:/b.zip"}) {
        assert(!Parse("format_version=1\n"+bad+"\n",restored,error));assert(Serialize(restored)==rootText);++invalid;
    }
    assert(Parse("format_version=1\nvolume_percent=54\n",restored,error)&&restored.playlistSources.empty()&&restored.volume==54);
    spectrum_colors::Selection colors;
    for(size_t i=0;i<44;++i){assert(colors.Begin(true,100,100,{36,158,168,210}));colors.SetIndex(i);assert(!colors.IsPressed()&&colors.Index()==i);
        Config old; assert(Parse("format_version=1\nspectrum_profile="+std::to_string(i),old,error));assert(old.spectrumProfile==static_cast<int>(i));}
    colors.SetIndex(44);assert(colors.Index()==43);
    std::cout<<roundTrips<<" complete configuration round trips, "<<invalid<<" rejected malformed/range cases, 44 spectrum restore cases OK\n";
}
