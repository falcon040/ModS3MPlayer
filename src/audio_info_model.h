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
inline View Build(AudioSettings cfg, const std::wstring& decoder, bool open,
                  const std::wstring& state, unsigned stereo, unsigned volume,
                  unsigned fifo, unsigned prebuffer, unsigned buffers, unsigned frames, unsigned sidChips=0, audio_dsp::Settings dsp={}, unsigned frodoModel=0) {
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
    if (decoder==L"MikMod") v.left.insert(v.left.begin()+4, Row{L"HQ mixer rate",Number(render.MixerRate()*4)+L" Hz"});
    if (decoder==L"SC68") v.left.insert(v.left.begin()+4, Row{L"Chip / DMA",L"YM2149 BLEP / STE DMA"});
    if (decoder==L"Frodo") {
        v.left.insert(v.left.begin()+4, Row{L"SID chip", frodoModel==8580 ? L"MOS 8580" : frodoModel==6581 ? L"MOS 6581" : L"--"});
        v.left.insert(v.left.begin()+5, Row{L"SID filter / stereo", L"Float64 / V1+3 L, V2 R"});
    }
    if (decoder.rfind(L"AtariAudio",0)==0) {
        v.left.insert(v.left.begin()+4, decoder==L"AtariAudio ST/STE" ? Row{L"Chip / DMA",L"YM ABC / 8-byte FIFO / LMC"} : Row{L"Decoder mix",L"ABC / tracker stereo; MIX1 mono"});
        v.left.insert(v.left.begin()+5, {L"YM analog filter", cfg.atariAnalogFilter==1?L"STF":cfg.atariAnalogFilter==2?L"PWM":L"Unfiltered"});
        if (decoder==L"AtariAudio ST/STE") {
            v.left.insert(v.left.begin()+6, {L"PSG / CPU clock", L"2.000 / 8.021 MHz"});
            v.left.insert(v.left.begin()+7, {L"YM / LMC", L"Legacy avg / 118 Hz & 8.44 kHz"});
        }
    }
    if (decoder==L"SidplayFP") {
        v.left.insert(v.left.begin()+4, {L"Chip resampling", render.oversampling==8 ? L"Single-pass SINC" : L"Two-pass SINC"});
        v.left.insert(v.left.begin()+5, {L"SID stereo", sidChips==1?L"V1+3 L / V2 R":sidChips>1?L"Native multi-SID":L"--"});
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
