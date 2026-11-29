#include "../src/sid_oversampling.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

// This file is a standalone C++17 regression test, not part of the Windows app.
// Build: g++ -O2 -std=c++17 tests/sid_oversampling_test.cpp -o sid_oversampling_test

static double rms(const std::vector<int16_t>& data, size_t skipFrames = 256) {
    double sum = 0.0;
    size_t count = 0;
    for (size_t i = skipFrames * 2; i < data.size(); i += 2) {
        const double v = data[i];
        sum += v * v;
        ++count;
    }
    return std::sqrt(sum / static_cast<double>(count));
}

static std::vector<int16_t> signal(double freq, double amplitude = 13000.0) {
    constexpr size_t inputFrames = 176400 / 2;
    constexpr double pi = 3.14159265358979323846;
    std::vector<int16_t> samples(inputFrames * 2);
    for (size_t i = 0; i < inputFrames; ++i) {
        const double x = 2.0 * pi * freq * static_cast<double>(i) / 176400.0;
        samples[2 * i] = static_cast<int16_t>(std::lround(amplitude * std::sin(x)));
        samples[2 * i + 1] = static_cast<int16_t>(std::lround(amplitude * std::cos(x)));
    }
    return samples;
}

int main() {
    // Across any sequence of (including odd-sized) input blocks, output must
    // be identical to a single continuous input stream.
    auto source = signal(1500.0);
    std::vector<int16_t> once(source.size() / 4);
    Sid4xDownsampler one;
    const size_t onceFrames = one.Process(source.data(), source.size() / 2, once.data());
    assert(onceFrames == source.size() / 8);
    Sid4xDownsampler chunks;
    std::vector<int16_t> many(once.size());
    size_t consumed = 0, produced = 0;
    while (consumed < source.size() / 2) {
        const size_t take = std::min<size_t>(7 + (consumed % 113),
                                              source.size() / 2 - consumed);
        produced += chunks.Process(source.data() + consumed * 2, take,
                                   many.data() + produced * 2);
        consumed += take;
    }
    assert(produced == onceFrames);
    assert(many == once);

    // ~1 kHz is in the passband: the FIR must not attenuate it appreciably.
    const double pass = rms(once);
    assert(pass > 8800.0 && pass < 9600.0);

    // >22.05 kHz must not fold (alias) back into the audible 44.1-kHz output.
    Sid4xDownsampler stop;
    auto ultrasonic = signal(33000.0);
    std::vector<int16_t> filtered(ultrasonic.size() / 4);
    assert(stop.Process(ultrasonic.data(), ultrasonic.size() / 2,
                        filtered.data()) == filtered.size() / 2);
    const double aliased = rms(filtered);
    assert(aliased < pass * 0.001); // better than -60 dB at 33 kHz

    // Do not swap channels: independent L/R signals must remain separate.
    Sid4xDownsampler stereo;
    std::vector<int16_t> constant(4000 * 2);
    for (size_t i = 0; i < 4000; ++i) {
        constant[2*i] = 8000;
        constant[2*i + 1] = -4000;
    }
    std::vector<int16_t> output(1000 * 2);
    assert(stereo.Process(constant.data(), 4000, output.data()) == 1000);
    for (size_t i = 200; i < 1000; ++i) {
        assert(std::abs(output[i*2] - 8000) <= 2);
        assert(std::abs(output[i*2 + 1] + 4000) <= 2);
    }
    std::printf("SID 4x FIR: continuous blocks OK, 1.5kHz RMS %.1f, 33kHz alias RMS %.3f\n",
                pass, aliased);
}
