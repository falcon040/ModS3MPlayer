// Visualization-only normalization: never modify the audible stereo signal.
#include "../src/openmpt_s3m_scope_gain.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <algorithm>

int main() {
    OpenMPTS3MScopeGain gain;
    std::array<std::int16_t, 4*32> samples{};
    for (std::size_t frame = 0; frame < 32; ++frame) {
        samples[4*frame+0] = frame & 1 ? 900 : -900;
        samples[4*frame+1] = frame & 1 ? 2400 : -2400;
        samples[4*frame+2] = 0;
        samples[4*frame+3] = frame & 1 ? 24000 : -24000;
    }
    const auto original = samples;
    for (int block = 0; block < 8; ++block) {
        if (block) samples = original;
        gain.Process(samples.data(), 32);
    }
    if (std::abs(static_cast<int>(samples[0])) <= std::abs(static_cast<int>(original[0])) * 2) {
        std::cerr << "Weak channel not visibly amplified\n"; return 1;
    }
    if (std::abs(static_cast<int>(samples[1])) <= std::abs(static_cast<int>(original[1])) * 2) {
        std::cerr << "Second weak channel not visibly amplified\n"; return 2;
    }
    for (std::size_t i=0;i<32;i++) {
        if (samples[i*4+2] != 0) { std::cerr<<"Silent lane no longer silent\n"; return 3; }
        if (samples[i*4+3] != original[i*4+3]) { std::cerr<<"Loud lane distorted\n"; return 4; }
    }
    std::array<std::int16_t,4*32> silent{};
    gain.Process(silent.data(),32);
    if (std::any_of(silent.begin(),silent.end(),[](auto x){return x!=0;})) return 5;
    std::cout << "S3M-only scope gain OK; weak lanes > 2x, silence stays silent\n";
    return 0;
}
