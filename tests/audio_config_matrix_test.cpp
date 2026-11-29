// Standalone validation for the six selectable configurations.
#include "../src/configurable_downsampler.h"
#include "../src/tracker_oversampling.h"
#include "../src/amiga_oversampling.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <array>
int main() {
    constexpr double pi = 3.14159265358979323846;
    for (unsigned outputHz : {44100u, 48000u}) {
        for (unsigned factor : {2u, 4u, 8u}) {
            AudioSettings cfg{outputHz, factor};
            assert(cfg.Valid() && cfg.MixerRate() == outputHz * factor);
            const size_t lowFrames = outputHz / 5;
            const size_t inputFrames = lowFrames * factor;
            std::vector<int16_t> input(inputFrames * 2);
            for (size_t i = 0; i < inputFrames; ++i) {
                const double t = static_cast<double>(i) / cfg.MixerRate();
                input[2*i] = static_cast<int16_t>(10000 * std::sin(2*pi*1200*t));
                input[2*i+1] = static_cast<int16_t>(8000 * std::cos(2*pi*1500*t));
            }
            ConfigurableDownsampler whole(cfg), chunks(cfg);
            std::vector<int16_t> a(lowFrames*2), b(lowFrames*2);
            const size_t n = whole.Process(input.data(), inputFrames, a.data());
            assert(n == lowFrames);
            size_t at = 0, out = 0;
            while(at < inputFrames) {
                const size_t count = std::min<size_t>(173, inputFrames-at);
                out += chunks.Process(input.data()+2*at,count,b.data()+2*out);
                at += count;
            }
            assert(out == n && a == b);
            double sum=0;
            for(size_t i=outputHz/40; i<lowFrames; ++i)
                sum += static_cast<double>(a[2*i])*a[2*i];
            const double rms=std::sqrt(sum/(lowFrames-outputHz/40));
            assert(rms>6500 && rms<8000);
            // Check upper-band attenuation at all configurations.
            for(size_t i=0; i<inputFrames; ++i) {
                double t=static_cast<double>(i)/cfg.MixerRate();
                input[2*i]=static_cast<int16_t>(10000*std::sin(2*pi*(outputHz*0.72)*t));
                input[2*i+1]=0;
            }
            ConfigurableDownsampler filter(cfg);
            filter.Process(input.data(),inputFrames,a.data());
            double alias=0;
            for(size_t i=outputHz/40;i<lowFrames;++i)
                alias+=static_cast<double>(a[2*i])*a[2*i];
            alias=std::sqrt(alias/(lowFrames-outputHz/40));
            assert(alias<200);
            // Both PCM consumers must accept this factor/rate.
            Amiga4xDownsampler amiga(cfg);
            assert(amiga.Process(input.data(), inputFrames, a.data())==lowFrames);
            Tracker4xOutput tracker(cfg);
            std::vector<unsigned char> audio;
            auto write=[&](const unsigned char* p,unsigned bytes) {audio.insert(audio.end(),p,p+bytes);return true;};
            at=0;
            while(at<inputFrames) {
                size_t take=std::min<size_t>(1024,inputFrames-at);
                assert(tracker.PushStereo(reinterpret_cast<const unsigned char*>(input.data()+2*at),
                    static_cast<unsigned>(take*4),write));
                at+=take;
            }
            assert(tracker.FlushStereo(write));
            assert(audio.size()==lowFrames*4);
            std::printf("%u Hz / %ux: frames=%zu RMS=%.0f alias=%.1f OK\n",
                        outputHz,factor,n,rms,alias);
        }
    }
}
