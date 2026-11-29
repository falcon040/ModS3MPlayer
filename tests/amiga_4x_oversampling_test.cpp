// Standalone, portable Amiga oversampling regression test:
// Build: g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic
// tests/amiga_4x_oversampling_test.cpp -o amiga_4x_oversampling_test
#include "../src/amiga_oversampling.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
constexpr double kPi = 3.14159265358979323846;

std::vector<int16_t> MakeStereo(size_t frames, double leftHz, double rightHz) {
    std::vector<int16_t> pcm(frames * 2);
    for (size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / Amiga4xDownsampler::kMixerRate;
        pcm[i * 2] = static_cast<int16_t>(std::lround(12000.0 * std::sin(2.0 * kPi * leftHz * t)));
        pcm[i * 2 + 1] = static_cast<int16_t>(std::lround(8000.0 * std::cos(2.0 * kPi * rightHz * t)));
    }
    return pcm;
}

std::vector<int16_t> Convert(const std::vector<int16_t>& high, size_t chunkFrames) {
    Amiga4xDownsampler downsampler;
    std::vector<int16_t> low(high.size() / 4 + 8);
    const size_t inputFrames = high.size() / 2;
    size_t inputAt = 0;
    size_t outputAt = 0;
    while (inputAt < inputFrames) {
        const size_t count = std::min(chunkFrames, inputFrames - inputAt);
        outputAt += downsampler.Process(high.data() + inputAt * 2, count,
                                        low.data() + outputAt * 2);
        inputAt += count;
    }
    low.resize(outputAt * 2);
    return low;
}

double Rms(const std::vector<int16_t>& pcm, size_t offset = 256) {
    long double sum = 0.0;
    size_t count = 0;
    for (size_t i = offset; i < pcm.size() / 2; ++i) {
        const long double value = pcm[i * 2];
        sum += value * value;
        ++count;
    }
    return std::sqrt(static_cast<double>(sum / count));
}
} // namespace

int main() {
    static_assert(Amiga4xDownsampler::kMixerRate == 176400);
    static_assert(Amiga4xDownsampler::kOutputRate == 44100);
    static_assert(Amiga4xDownsampler::kOversampling == 4);
    // Arbitrary block boundaries must preserve the FIR delay and sample data.
    const auto high = MakeStereo(176400, 1800.0, 4100.0);
    const auto single = Convert(high, 176400);
    const auto perBlock = Convert(high, 4096);
    const auto oddBlocks = Convert(high, 113);
    assert(single == perBlock && perBlock == oddBlocks);
    assert(single.size() == 44100U * 2);
    const double passband = Rms(single);
    assert(passband > 7900.0 && passband < 9000.0);
    // The opposite channel must retain its own signal, not be swapped/collapsed.
    long double rightEnergy = 0;
    for (size_t i = 256; i < single.size() / 2; ++i)
        rightEnergy += static_cast<long double>(single[i * 2 + 1]) * single[i * 2 + 1];
    assert(rightEnergy > 1.0e10L);
    // Ultrasonic energy must be removed before 44.1-kHz decimation.
    const auto ultrasonic = Convert(MakeStereo(176400, 33000.0, 34000.0), 4096);
    const double alias = Rms(ultrasonic);
    assert(alias < passband * 0.001);
    // The GUI duration is ALWAYS counted in 44.1-kHz output frames.
    const auto partial = Convert(MakeStereo(997, 600.0, 800.0), 73);
    assert(partial.size() / 2 == 997 / 4);
    std::printf("Amiga 4x FIR OK: 176400 -> 44100 Hz, %zu frames, pass RMS %.1f, alias RMS %.3f\n",
                single.size() / 2, passband, alias);
}
