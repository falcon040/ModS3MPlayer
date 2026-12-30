#pragma once
#include "audio_settings.h"
#include "audio_dsp.h"
#include <algorithm>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

// Presentation-only snapshot; no decoder or Windows device calls.
namespace audio_info {
struct Row {
    std::wstring label, value; // empty value denotes a section heading
    bool operator==(const Row& rhs) const { return label == rhs.label && value == rhs.value; }
};
struct View {
    std::wstring title, status, output, detail, dataRate;
    std::vector<Row> left, right;
    bool operator==(const View& rhs) const {
        return title == rhs.title && status == rhs.status && output == rhs.output &&
               detail == rhs.detail && dataRate == rhs.dataRate && left == rhs.left && right == rhs.right;
    }
};
// MSVC __DATE__ is "Mmm dd yyyy" (space-padded day), __TIME__ is "hh:mm:ss".
// Pass the macros from main.cpp, so only its compilation sets the build stamp.
inline std::wstring BuildLabel(std::string_view date, std::string_view time) {
    constexpr std::string_view months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (date.size() != 11 || time.size() != 8) return L"Build unknown";
    unsigned month = 0;
    while (month < 12 && date.substr(0, 3) != months[month]) ++month;
    if (month == 12) return L"Build unknown";
    ++month;
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    if (!digit(date[9]) || !digit(date[10]) ||
        !(date[4] == ' ' || digit(date[4])) || !digit(date[5]) ||
        !digit(time[0]) || !digit(time[1]) || !digit(time[3]) || !digit(time[4]))
        return L"Build unknown";
    std::wstring label = L"Build ";
    label += static_cast<wchar_t>(date[9]);
    label += static_cast<wchar_t>(date[10]);
    label += static_cast<wchar_t>(L'0' + month / 10);
    label += static_cast<wchar_t>(L'0' + month % 10);
    label += date[4] == ' ' ? L'0' : static_cast<wchar_t>(date[4]);
    label += static_cast<wchar_t>(date[5]);
    label += L'.';
    for (int i : {0, 1, 3, 4}) label += static_cast<wchar_t>(time[i]);
    return label;
}
inline std::wstring Number(unsigned n) {
    auto s = std::to_wstring(n);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(i, 1, L'.');
    return s;
}
inline std::wstring Fixed(double n, int digits) {
    std::wostringstream s; s.imbue(std::locale::classic());
    s << std::fixed << std::setprecision(digits) << n; return s.str();
}
// Hardware identity is independent of the output sample format. Empty fields
// mean that the metadata probe did not determine the corresponding hardware.
struct Hardware {
    std::wstring system, chip, detail;
};
inline std::wstring SidModel(unsigned model) {
    return model==6581 ? L"MOS 6581" : model==8580 ? L"MOS 8580" : L"MOS SID (model unknown)";
}
inline std::wstring Bounded(std::wstring text) {
    // Metadata may originate in music files. Keep this popup compact and single-line.
    for (auto& c : text) if (c < 32 || c == 127) c = L' ';
    if (text.size()>64) {
        size_t n=61;
        if(sizeof(wchar_t)==2 && text[n-1]>=0xd800 && text[n-1]<=0xdbff) --n;
        text=text.substr(0,n)+L"...";
    }
    return text.empty()?L"Unknown":text;
}
inline Hardware RenderHardware(const std::wstring& decoder, AudioSettings render,
                               unsigned sidChips, unsigned legacyModel, Hardware hw) {
    const auto fill=[](std::wstring& dst,const std::wstring& fallback){if(dst.empty())dst=fallback;};
    if (decoder==L"UADE") {
        fill(hw.system,L"Commodore Amiga"); fill(hw.chip,L"Paula (4 voices)");
        fill(hw.detail,L"UAE 68000 / 3.05 replayers");
    } else if (decoder==L"FC intern" || decoder==L"TFMX intern") {
        fill(hw.system,L"Commodore Amiga (music format)"); fill(hw.chip,L"Software Paula-style PCM");
        fill(hw.detail,decoder==L"FC intern"?L"Internal Amiga replay":L"Internal TFMX replay");
    } else if (decoder==L"NSP MOD" || decoder==L"OpenMPT" || decoder==L"MikMod") {
        fill(hw.system,L"Tracker / cross-platform"); fill(hw.chip,decoder==L"OpenMPT"?L"Software tracker mixer":L"Software PCM mixer");
        if(decoder==L"MikMod") {
            if(!hw.detail.empty())hw.detail+=L" / ";
            hw.detail+=L"HQ 4x / "+Number(render.MixerRate()*4)+L" Hz";
        } else fill(hw.detail,decoder);
    } else if (decoder==L"Frodo" || decoder==L"reSID" || decoder==L"FastSID" || decoder==L"Sidplay" || decoder==L"SidplayFP") {
        fill(hw.system,L"Commodore 64");
        // Classic Sidplay uses its default 6581 waveform model; the three
        // external legacy SID cores choose 8580 only for explicit 8580 tunes.
        fill(hw.chip,decoder==L"Sidplay"?L"MOS 6581 (waveform model)":decoder==L"SidplayFP"?L"MOS SID":SidModel(legacyModel));
        if(decoder==L"SidplayFP") fill(hw.detail,(sidChips>1?L"reSIDfp multi-SID / ":sidChips==1?L"reSIDfp V1+3 L, V2 R / ":L"reSIDfp / ")+std::wstring(render.oversampling==8?L"1-pass SINC":L"2-pass SINC"));
        else if(decoder==L"Frodo") fill(hw.detail,L"6510 / Float64 filter / V1+3 L, V2 R");
        else fill(hw.detail,L"6510 / "+decoder);
    } else if (decoder==L"AtariAudio ST/STE" || decoder==L"SC68") {
        fill(hw.system,L"Atari ST/STE"); fill(hw.chip,L"YM2149 / STE DMA capable");
        fill(hw.detail,decoder==L"SC68"?L"emu68 68000 / BLEP":L"Musashi 68000 / LMC1992 / "+std::wstring(render.atariAnalogFilter==1?L"STF":render.atariAnalogFilter==2?L"PWM":L"Unfiltered"));
    } else if (decoder==L"StSound" || decoder==L"AtariAudio YM") {
        fill(hw.system,L"YM register music / system unknown"); fill(hw.chip,L"YM2149");
        fill(hw.detail,decoder==L"StSound"?L"Register / sample replay":L"YM filter: "+std::wstring(render.atariAnalogFilter==1?L"STF":render.atariAnalogFilter==2?L"PWM":L"Unfiltered"));
    } else if (decoder==L"ASAP") {
        fill(hw.system,L"Atari 8-bit"); fill(hw.chip,L"POKEY"); fill(hw.detail,L"6502 / ASAP 8.0.1");
    } else if (decoder==L"VGM") {
        fill(hw.system,L"Soundchip log / system unknown"); fill(hw.chip,L"Not reported"); fill(hw.detail,L"libvgm");
    } else if (decoder==L"Game Music Emu") {
        fill(hw.system,L"Multi-system / system unknown"); fill(hw.chip,L"Not reported"); fill(hw.detail,L"GME 0.6.5");
    }
    return hw;
}
inline View Build(AudioSettings cfg, const std::wstring& decoder, bool open,
                  const std::wstring& state, unsigned stereo, unsigned volume,
                  unsigned fifo, unsigned prebuffer, unsigned buffers, unsigned frames, unsigned sidChips=0, audio_dsp::Settings dsp={}, unsigned legacySidModel=0, Hardware hardware={}) {
    View v;
    v.title = L"Audio Engine Infos";
    v.status = decoder.empty() ? state : decoder + L" | " + state;
    const bool floatSource = decoder == L"UADE" || decoder == L"NSP MOD" || decoder == L"OpenMPT" || decoder==L"reSID" || decoder==L"SidplayFP" || (decoder==L"VGM"||decoder==L"ASAP"||decoder==L"MikMod"||decoder==L"SC68"||decoder==L"Frodo") || decoder.rfind(L"AtariAudio",0)==0;
    AudioSettings render = cfg;
    const auto quality = render.FirQuality() == 8 ? L"Ultra" : render.FirQuality() == 4 ? L"High" : L"Standard";
    const auto rate = Number(cfg.sampleRate) + L" Hz";
    std::wstring os = std::to_wstring(render.oversampling) + L"x";
    if (render.oversampling != cfg.oversampling)
        os += L" (" + std::to_wstring(cfg.oversampling) + L"x selected)";
    v.left = {{L"RENDER PATH", L""},
              {L"Rendering / Conv.", decoder.empty() ? L"No decoder" : floatSource ? L"Float32" : L"PCM16 \u2192 Float32"},
              {L"Render rate", decoder.empty() ? L"--" : Number(render.MixerRate()) + L" Hz"},
              {L"Oversampling", decoder.empty() ? L"--" : os},
              {L"FIR DOWNSAMPLING", L""},
              {L"Quality / Taps", decoder.empty() ? L"--" : std::wstring(quality) + L" / " + std::to_wstring(render.FirTaps())},
              {L"Window", L"Blackman"},
              {L"Cutoff", cfg.sampleRate == 48000 ? L"21.000 Hz" : L"19.400 Hz"},
              {L"Ratio / Delay", decoder.empty() ? L"--" : std::to_wstring(render.oversampling) + L":1 / " +
                  Fixed((render.FirTaps()-1)*500.0/render.MixerRate(), 3) + L" ms"},
              {L"Samples", L"Float32"}, {L"Coeffs / Accu.", L"Float64"}};
    if(cfg.resampler) {
        v.left[4]={L"SOXR RESAMPLING",L""};
        v.left[5]={L"Quality / Precision",std::to_wstring(16+4*(cfg.soxrQuality-3))+L" bit / Float64"};
        v.left[6]={L"Phase",cfg.soxrPhase==50?L"Linear":cfg.soxrPhase==25?L"Intermediate":L"Minimum"};
        v.left[7]={L"Passband / Stopband",cfg.sampleRate==48000?L"21.000 / 24.000 Hz":L"19.400 / 22.050 Hz"};
        v.left[8]={L"Ratio / Buffering",decoder.empty()?L"--":std::to_wstring(render.oversampling)+L":1 / streaming + flush"};
    }
    if (!decoder.empty()) {
        const auto hw=RenderHardware(decoder,render,sidChips,legacySidModel,std::move(hardware));
        v.left.insert(v.left.begin()+4, {{L"System",Bounded(hw.system)},
                                        {L"Sound chip",Bounded(hw.chip)},
                                        {L"Engine / Detail",Bounded(hw.detail)}});
    }
    // Keep complete sections together and balance the two columns.
    v.left.insert(v.left.end(), {
        {L"AUDIO BUFFER", L""},
        {L"FIFO / Prebuffer", std::to_wstring(fifo) + L" / " + std::to_wstring(prebuffer) + L" Blocks"},
        {L"WaveOut", std::to_wstring(buffers) + L" \u00d7 " + std::to_wstring(frames) + L" Frames max."},
        {L"Block size", Number(frames * cfg.OutputFrameBytes()) + L" Bytes max."}});
    v.right = {{L"PROCESSING | " + rate, L""},
               {L"FIFO / Mix / Gain / Clip", L"Float32"},
               {L"Stereo / Volume", std::to_wstring(stereo) + L" / " + std::to_wstring(volume) + L" %"},
               {L"Clip / Dither", L"On / Off"}, {L"Waveform", decoder==L"SidplayFP" ? (sidChips==1?L"PCM16 / 3 DAC voices":sidChips>1?L"PCM16 stereo mix":L"--") : (decoder==L"Game Music Emu"||(decoder==L"VGM"||decoder==L"ASAP"||decoder==L"MikMod"||decoder==L"SC68"))?L"PCM16 / voice groups":L"PCM16 (separate)"}};
    // Configured settings, not a claim about already submitted device blocks.
    dsp.Validate();
    bool eqActive=dsp.equalizer&&std::any_of(dsp.bands.begin(),dsp.bands.end(),[](int b){return b!=0;});
    const auto bandText=[&](size_t from){std::wstring result;for(size_t i=from;i<from+5;++i){if(i!=from)result+=L" / ";if(dsp.bands[i]>0)result+=L"+";result+=std::to_wstring(dsp.bands[i]);}return result+L" dB";};
    v.right.insert(v.right.end(), {
        {L"DSP | AUDACIOUS / BS2B", L""},
        {L"Mode (setting)", !eqActive&&!dsp.crystal&&!dsp.bauer&&!dsp.preamp?L"Bypass (1:1)":L"Enabled"},
        {L"DSP rate / precision", rate + L" / Float64"},
        {L"10-band equalizer", dsp.equalizer?L"On / IIR2":L"Off"},
        {L"EQ 31 / 63 / 125 / 250 / 500",bandText(0)},
        {L"EQ 1 / 2 / 4 / 8 / 16 kHz",bandText(5)},
        {L"Preamp",std::to_wstring(dsp.preamp)+L" dB"},
        {L"Crystalizer",dsp.crystal?Fixed(dsp.crystal/10.,1)+L" / FIR2":L"Off"},
        {L"Bauer BS2B",dsp.bauer?L"On / headphone crossfeed":L"Off"},
        {L"BS2B feed / cutoff",Fixed(dsp.feed/10.,1)+L" dB / "+Number(dsp.cutoff)+L" Hz"},
        {L"Parameter ramp", L"Up to 20 ms / packet"}
    });
    v.output = std::wstring(L"WINDOWS OUTPUT | WAVEOUT | ") + (cfg.outputBits == 32 ? L"FLOAT32 DIRECT" : L"FLOAT32 \u2192 PCM16");
    v.detail = rate + L" / " + (cfg.outputBits == 32 ? L"32 Bit Float" : L"16 Bit PCM") + L" / Stereo";
    if (!open) { v.output = L"WINDOWS OUTPUT | WAVEOUT NOT OPEN"; v.detail = L"Requested: " + v.detail; }
    else v.dataRate = Fixed(cfg.sampleRate * cfg.outputBits * 2 / 1000.0, 1) + L" kbit/s";
    return v;
}
} // namespace audio_info
