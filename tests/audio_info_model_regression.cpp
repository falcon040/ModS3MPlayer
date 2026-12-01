// Portable test of the exact information model used by the popup.
#include "../src/audio_info_model.h"
#include "../src/configurable_downsampler.h"
#include <cassert>
#include <iostream>
using namespace audio_info;
static std::wstring RowValue(const std::vector<Row>& rows, const wchar_t* label) {
    for (const auto& row : rows) if (row.label == label) return row.value;
    assert(false); return {};
}
static unsigned Height(const std::vector<Row>& rows) {
    unsigned h = 0;
    for (const auto& row : rows) h += row.value.empty() ? 29 : 24;
    return h;
}
static void CheckLayout(const View& v) {
    std::vector<std::wstring> left, right;
    for (const auto& row : v.left) if (row.value.empty()) left.push_back(row.label);
    for (const auto& row : v.right) if (row.value.empty()) right.push_back(row.label);
    assert(left.size()==3 && left[0]==L"RENDER PATH" && (left[1]==L"FIR DOWNSAMPLING" || left[1]==L"SOXR RESAMPLING") && left[2]==L"AUDIO BUFFER");
    assert(right.size() == 2 && right[0].find(L"PROCESSING | ") == 0 && right[1] == L"DSP | AUDACIOUS / BS2B");
    assert(v.left.size() >= 15 && v.left.size() <= 19 && v.right.size() == 16);
    assert(Height(v.left) <= 471 && Height(v.right) == 394);
}
int main() {
    assert(BuildLabel("Nov 27 2026", "20:48:59") == L"Build 261127.2048");
    assert(BuildLabel("Jan  1 2027", "00:00:00") == L"Build 270101.0000");
    assert(BuildLabel("Dec 31 2099", "23:59:59") == L"Build 991231.2359");
    assert(BuildLabel("??? ?? ????", "??:??:??") == L"Build unknown");
    const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    for (unsigned i=0; i<12; ++i) {
        const std::string date = std::string(months[i]) + "  9 2026";
        const std::wstring month = (i<9 ? L"0" : L"") + std::to_wstring(i+1);
        assert(BuildLabel(date, "07:05:09") == L"Build 26" + month + L"09.0705");
    }
    assert(BuildLabel(__DATE__, __TIME__).size() == 17);
    unsigned count = 0;
    for (const std::wstring codec : {L"NSP MOD", L"OpenMPT", L"UADE", L"FC intern", L"TFMX intern", L"Sidplay", L"reSID", L"FastSID", L"StSound", L"SidplayFP", L"AtariAudio ST/STE", L"AtariAudio YM", L"Game Music Emu", L"VGM", L"ASAP", L"MikMod", L"SC68", L"Frodo"})
        for (unsigned rate : {44100u,48000u}) for (unsigned bits : {16u,32u}) for (unsigned os : {2u,4u,8u}) {
            AudioSettings cfg{rate,os,bits};
            auto v = Build(cfg,codec,true,L"Playback",50,100,12,2,6,2048);
            CheckLayout(v);
            assert(v.title == L"Audio Engine Infos");
            const unsigned factor = os;
            AudioSettings effective{rate,factor,bits,os};
            ConfigurableDownsampler actual(effective);
            assert(RowValue(v.left,L"Render rate") == Number(rate*factor)+L" Hz");
            assert(RowValue(v.left,L"Quality / Taps") == std::wstring(os==2?L"Standard":os==4?L"High":L"Ultra")+L" / "+std::to_wstring(actual.Taps()));
            assert(RowValue(v.left,L"Rendering / Conv.") == (codec==L"UADE"||codec==L"NSP MOD"||codec==L"OpenMPT"||codec==L"reSID"||codec==L"SidplayFP"||codec==L"VGM"||codec==L"ASAP"||codec==L"MikMod"||codec==L"SC68"||codec==L"Frodo"||codec.rfind(L"AtariAudio",0)==0?L"Float32":L"PCM16 \u2192 Float32"));
            if(codec==L"ASAP"||codec==L"MikMod") assert(RowValue(v.right,L"Waveform")==L"PCM16 / voice groups");
            if(codec==L"MikMod") assert(RowValue(v.left,L"HQ mixer rate")==Number(rate*os*4)+L" Hz");
            assert(RowValue(v.left,L"Oversampling") == std::to_wstring(os)+L"x");
            assert(RowValue(v.left,L"Block size") == (bits==16?L"8.192 Bytes max.":L"16.384 Bytes max."));
            assert(v.output.find(bits==16?L"PCM16":L"DIRECT") != std::wstring::npos);
            assert(v.detail.find(bits==16?L"16 Bit PCM":L"32 Bit Float") != std::wstring::npos);
            assert(v.dataRate==Fixed(rate*bits*2/1000.0,1)+L" kbit/s");
            auto changed=Build(cfg,codec,true,L"Paused",17,112,20,2,6,2048);
            assert(!(v==changed));
            assert(RowValue(changed.right,L"Stereo / Volume")==L"17 / 112 %");
            assert(RowValue(changed.left,L"FIFO / Prebuffer")==L"20 / 2 Blocks");
            auto failed=Build(cfg,codec,false,L"Idle / selected",50,100,12,2,6,2048);
            assert(failed.output==L"WINDOWS OUTPUT | WAVEOUT NOT OPEN" && failed.dataRate.empty());
            assert(failed.detail.find(L"Requested:")==0);
            ++count;
        }
    for(unsigned filter=0;filter<3;++filter){AudioSettings cfg{};cfg.atariAnalogFilter=filter;
        auto v=Build(cfg,L"AtariAudio ST/STE",true,L"Playback",50,100,12,2,6,2048);
        assert(RowValue(v.left,L"YM analog filter")== (filter==0?L"Unfiltered":filter==1?L"STF":L"PWM"));}
    for(unsigned chips=1;chips<=3;++chips) for(unsigned rate:{44100u,48000u}) for(unsigned bits:{16u,32u}) for(unsigned os:{2u,4u,8u}) {
        auto v=Build(AudioSettings{rate,os,bits},L"SidplayFP",true,L"Playback",50,100,12,2,6,2048,chips);
        assert(RowValue(v.left,L"SID stereo")== (chips==1?L"V1+3 L / V2 R":L"Native multi-SID"));
        assert(RowValue(v.right,L"Waveform")== (chips==1?L"PCM16 / 3 DAC voices":L"PCM16 stereo mix"));
    }
    unsigned frodoCases=0;
    for (unsigned model : {0u,6581u,8580u}) for(unsigned rate:{44100u,48000u})
        for(unsigned bits:{16u,32u}) for(unsigned os:{2u,4u,8u}) for(unsigned rs:{0u,1u}) {
            AudioSettings cfg{rate,os,bits}; cfg.resampler=rs;
            auto v=Build(cfg,L"Frodo",true,L"Playback",50,100,12,2,6,2048,0,{},model);
            CheckLayout(v);
            assert(RowValue(v.left,L"SID chip")== (model==8580?L"MOS 8580":model==6581?L"MOS 6581":L"--"));
            assert(RowValue(v.left,L"SID filter / stereo")==L"Float64 / V1+3 L, V2 R");
            for(const auto& row:v.left) assert(row.value.find(L"YM2149")==std::wstring::npos);
            auto sc=Build(cfg,L"SC68",true,L"Playback",50,100,12,2,6,2048,0,{},model);
            assert(RowValue(sc.left,L"Chip / DMA")==L"YM2149 BLEP / STE DMA");
            ++frodoCases;
        }
    std::cout<<frodoCases<<" Frodo chip display configurations OK\n";
    auto idle=Build({},L"",true,L"No track",50,100,12,2,6,2048);
    assert(RowValue(idle.left,L"Rendering / Conv.")==L"No decoder");
    assert(RowValue(idle.left,L"Render rate")==L"--");
    assert(RowValue(idle.left,L"Quality / Taps")==L"--");
    assert(idle.status==L"No track");
    CheckLayout(idle);
    assert(Height(idle.left)==375 && Height(idle.right)==394);
    // Previously the right column was 495 logical pixels tall.
    assert(495-std::max(Height(idle.left),Height(idle.right))==101);
    auto standard=Build({},L"OpenMPT",true,L"Playback",50,100,12,2,6,2048);
    assert(RowValue(standard.left,L"Ratio / Delay")==L"4:1 / 0.907 ms");
    assert(standard==Build({},L"OpenMPT",true,L"Playback",50,100,12,2,6,2048));
    // The popup describes the selected setting and playback state, not
    // samples already queued at the hardware endpoint.
    unsigned dspCases=0;
    for(unsigned rate:{44100u,48000u}) for(unsigned bits:{16u,32u}) for(unsigned os:{2u,4u,8u})
        for(unsigned resampler:{0u,1u}) for(unsigned quality:{4u,5u,6u,7u}) for(unsigned phase:{0u,25u,50u})
            for(bool eq:{false,true}) for(bool bs:{false,true}) for(int cr:{0,15,30,100}) {
                AudioSettings cfg{rate,os,bits};cfg.resampler=resampler;cfg.soxrQuality=quality;cfg.soxrPhase=phase;
                audio_dsp::Settings dsp;dsp.equalizer=eq;dsp.bands[0]=3;dsp.bauer=bs;dsp.crystal=cr;
                auto v=Build(cfg,L"MikMod",true,L"Playback",50,100,12,2,6,2048,0,dsp);
                CheckLayout(v);
                assert(RowValue(v.right,L"Mode (setting)")==(!eq&&!bs&&!cr?L"Bypass (1:1)":L"Enabled"));
                assert(RowValue(v.right,L"10-band equalizer")== (eq?L"On / IIR2":L"Off"));
                assert(RowValue(v.right,L"Bauer BS2B")== (bs?L"On / headphone crossfeed":L"Off"));
                assert(RowValue(v.right,L"Crystalizer")== (cr?Fixed(std::min(cr,30)/10.,1)+L" / FIR2":L"Off"));
                if(resampler){assert(RowValue(v.left,L"Quality / Precision")==std::to_wstring(16+4*(quality-3))+L" bit / Float64");assert(RowValue(v.left,L"Phase")== (phase==50?L"Linear":phase==25?L"Intermediate":L"Minimum"));}
                ++dspCases;
            }
    std::cout<<dspCases<<" DSP and resampler information configurations OK\n";
    std::cout<<count<<" codec/settings combinations; 36 additional SidplayFP chip-count configurations\n";
}
