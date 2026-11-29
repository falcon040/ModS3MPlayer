// Linux: same SID/reSID source list as resid_playback_regression.cpp.
#include "../src/resid_backend.h"
#include "../sid/emucfg.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

// Each voice must be predominantly on its assigned side, even when it is
// routed through the analog filter. Ignore the initial DC settling interval.
int main() {
    for (bool model8580 : {false, true}) {
        for (bool filtered : {false, true}) {
            for (unsigned ch = 0; ch < 3; ++ch) {
                emuEngine engine;
                ResidPlayback resid(model8580);
                emuConfig cfg{};
                engine.getConfig(cfg);
                cfg.frequency = 176400;
                cfg.bitsPerSample = SIDEMU_16BIT;
                cfg.sampleFormat = SIDEMU_SIGNED_PCM;
                cfg.channels = SIDEMU_STEREO;
                cfg.volumeControl = SIDEMU_FULLPANNING;
                cfg.digiPlayerScans = 0;
                assert(engine.setConfig(cfg) && engine.reset());
                auto write = [](unsigned reg, unsigned value) {
                    gResidHooks->write(reg, value);
                    gResidHooks->cpuStep(2); // includes MOS8580 write pipeline
                };
                const unsigned base = ch * 7;
                write(base, 0);
                write(base + 1, 0x20);
                write(base + 5, 0);
                write(base + 6, 0xf0);
                write(base + 4, 0x21); // sawtooth and gate
                write(0x15, 7);
                write(0x16, 0xd0);
                write(0x17, filtered ? (1u << ch) : 0);
                write(0x18, filtered ? 0x1f : 0x0f);
                constexpr unsigned n = 40000, skip = 10000;
                std::vector<int16_t> pcm(n * 2);
                std::vector<float> precise(n*2);
                gResidFloatCapture={pcm.data(),precise.data(),n*2};
                gResidHooks->render(pcm.data(), n);
                gResidFloatCapture={};
                unsigned fractional=0;
                for(unsigned i=0;i<n*2;++i){const double v=precise[i]*32768.;assert(std::isfinite(v)&&v>=-32768&&v<=32767);assert(std::abs(v-pcm[i])<=3);fractional+=v!=std::round(v);}
                assert(fractional>0);
                double sum[2]{}, sq[2]{};
                for (unsigned i = skip; i < n; ++i) {
                    for (unsigned j = 0; j < 2; ++j) {
                        const double v = pcm[2*i+j];
                        sum[j] += v;
                        sq[j] += v*v;
                    }
                }
                auto rms = [&](unsigned j) {
                    const double mean = sum[j] / (n-skip);
                    return std::sqrt(sq[j] / (n-skip) - mean*mean);
                };
                const double left = rms(0), right = rms(1);
                assert(ch == 1 ? right > left*1.3 : left > right*1.3);
                std::cout << (model8580 ? "8580" : "6581") << " filter="
                          << filtered << " voice=" << ch+1 << " L/R RMS="
                          << left << '/' << right << '\n';
            }
        }
    }
}
