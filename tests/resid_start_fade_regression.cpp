// Linux: use the same source list and options as resid_adapter_regression.
// Compares actual player PCM against the unmodified decoder + FIR reference.
#include "../src/sid_engine.h"
#include "../src/audio_waveout.h"
#include "../src/resid_backend.h"
#include "../src/configurable_downsampler.h"
#include "../src/sid_memory_compat.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
namespace {
constexpr unsigned n = 2048;
std::atomic_bool* stop;
std::vector<float> samples;
std::vector<uint8_t> load(const char* name) {
    std::ifstream f(name, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
std::vector<float> reference(const std::vector<uint8_t>& bytes, AudioSettings s, bool useResid) {
    sidTune tune(bytes.data(), static_cast<udword>(bytes.size()));
    sidTuneInfo info{}; assert(tune.getInfo(info));
    emuEngine emulator;
    emuConfig cfg{}; emulator.getConfig(cfg);
    cfg.frequency=s.MixerRate(); cfg.bitsPerSample=SIDEMU_16BIT;
    cfg.sampleFormat=SIDEMU_SIGNED_PCM; cfg.channels=SIDEMU_STEREO;
    cfg.volumeControl=SIDEMU_FULLPANNING; cfg.forceSongSpeed=false;
    std::unique_ptr<ResidPlayback> resid;
    if(useResid) {
        cfg.digiPlayerScans=0;
        resid=std::make_unique<ResidPlayback>(info.sidModel==SIDTUNE_SIDMODEL_8580);
    }
    assert(emulator.setConfig(cfg) && sidEmuInitializeSong(emulator,tune,info.startSong));
    ConfigurableDownsampler fir(s,useResid);
    std::vector<int16_t> high(n*s.oversampling*2); std::vector<float> pcm(n*4);
    assert(FillFirstSidBlockWithCompatibility(emulator,tune,cfg,info.startSong,high.data(),n*s.oversampling)!=SidMemoryModeResult::RestoreFailed);
    assert(fir.Process(high.data(),n*s.oversampling,pcm.data())==n);
    sidEmuFillBuffer(emulator,tune,high.data(),static_cast<udword>(high.size()*2));
    assert(fir.Process(high.data(),n*s.oversampling,pcm.data()+n*2)==n);
    return pcm;
}
}
WaveOutSink::~WaveOutSink() = default;
bool WaveOutSink::Reconfigure(AudioSettings s,std::wstring&) {settings_=s;return true;}
bool WaveOutSink::Open(std::wstring&) {return true;}
bool WaveOutSink::WriteFloat(const float* pcm,unsigned frames) {
    assert(frames==n);
    samples.insert(samples.end(),pcm,pcm+frames*2);
    if(samples.size()==n*4) stop->store(true);
    return true;
}
void WaveOutSink::WriteChannelSamples(const int16_t*,unsigned frames,unsigned ch) {assert(frames==n && ch==3);}
bool WaveOutSink::Drain() {assert(false);return false;}
std::wstring WaveOutSink::LastError() const {return {};}
int main(int argc,char** argv) {
    WaveOutSink sink; std::wstring error; std::atomic_bool cancel{false};
    std::atomic<uint64_t> duration{0}; stop=&cancel;
    std::vector<std::vector<uint8_t>> tunes{load("examples/Commando.sid"), load("examples/Lightforce.sid")};
    for(int i=1;i<argc;++i) tunes.push_back(load(argv[i]));
    unsigned cases=0; int worstBefore=0,worstAfter=0;
    for(unsigned rate:{44100u,48000u}) for(unsigned os:{2u,4u,8u}) {
        AudioSettings s{rate,os}; assert(sink.Reconfigure(s,error));
        for(bool resid:{true,false}) for(const auto& tune:tunes) {
            assert(!tune.empty());
            const auto raw=reference(tune,s,resid);
            cancel=false; duration=0; samples.clear(); error.clear();
            assert(!PlaySidMemory(tune,cancel,sink,error,duration,SidClockMode::Auto,0,nullptr,resid?SidBackend::ReSID:SidBackend::Sidplay));
            assert(cancel && error.empty() && samples.size()==raw.size() && !gResidHooks);
            if(resid) {
                const auto fade=rate/50u;
                assert(samples[0]==0 && samples[1]==0);
                for(unsigned i=0;i<fade;++i) {
                    const double t=double(i)/double(fade-1),g=t*t*(3-2*t);
                    for(unsigned ch=0;ch<2;++ch) {
                        assert(std::abs(double(samples[i*2+ch])-double(raw[i*2+ch])*g)<=1.0e-7);
                        if(i<rate/500u) {
                            worstBefore=std::max(worstBefore,std::abs(int(raw[i*2+ch]*32768.0f)));
                            worstAfter=std::max(worstAfter,std::abs(int(samples[i*2+ch]*32768.0f)));
                        }
                    }
                }
                assert(std::equal(samples.begin()+2*fade, samples.end(), raw.begin()+2*fade));
            } else assert(samples==raw);
            ++cases;
        }
    }
    std::cout<<cases<<" start/switch cases; reSID PCM identical after 20ms, Sidplay identical throughout. First 2ms max amplitude: "<<worstBefore<<" -> "<<worstAfter<<"\n";
}
