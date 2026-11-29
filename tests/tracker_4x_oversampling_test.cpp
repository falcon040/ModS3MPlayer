#include "../src/tracker_oversampling.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

static std::vector<unsigned char> MakeStereo(unsigned frames, double hzL, double hzR) {
    std::vector<unsigned char> result(static_cast<size_t>(frames) * 4);
    constexpr double pi = 3.14159265358979323846;
    for (unsigned i = 0; i < frames; ++i) {
        int16_t pair[2] = {
            static_cast<int16_t>(std::lround(12000 * std::sin(2 * pi * hzL * i / 176400.0))),
            static_cast<int16_t>(std::lround(9000 * std::sin(2 * pi * hzR * i / 176400.0)))
        };
        std::memcpy(result.data() + static_cast<size_t>(i) * 4, pair, 4);
    }
    return result;
}
static std::vector<unsigned char> Decode(const std::vector<unsigned char>& input, unsigned chunk) {
    Tracker4xOutput converter;
    std::vector<unsigned char> result;
    const auto writer = [&result](const unsigned char* data, unsigned length) {
        result.insert(result.end(), data, data + length);
        return true;
    };
    size_t offset = 0;
    while (offset < input.size()) {
        const unsigned part = static_cast<unsigned>(std::min<size_t>(chunk, input.size() - offset));
        assert(part % 4 == 0);
        assert(converter.PushStereo(input.data() + offset, part, writer));
        offset += part;
    }
    assert(converter.FlushStereo(writer));
    return result;
}
static double Rms(const std::vector<unsigned char>& data, size_t skip = 200) {
    long double total = 0.0;
    size_t count = 0;
    for (size_t i = skip; i < data.size() / 4; ++i) {
        int16_t sample;
        std::memcpy(&sample, data.data() + i * 4, sizeof(sample));
        total += static_cast<long double>(sample) * sample;
        ++count;
    }
    return std::sqrt(static_cast<double>(total / count));
}
int main() {
    const auto input = MakeStereo(176400, 2000.0, 4400.0);
    const auto a = Decode(input, 8192);
    const auto b = Decode(input, 4 * 37);
    const auto c = Decode(input, 4 * 991);
    assert(a == b && b == c);
    assert(a.size() == 44100U * 4);
    const double level = Rms(a);
    assert(level > 7500 && level < 9200);
    const auto alias = Decode(MakeStereo(176400, 33000.0, 34000.0), 8192);
    const double noise = Rms(alias);
    assert(noise < level * 0.001); // 33-kHz alias below -60 dB
    // Any leftover low-rate samples are flushed even for very short songs.
    for (unsigned frames : {1U, 4U, 5U, 23U, 207U, 1001U}) {
        auto shortSource = MakeStereo(frames, 300.0, 450.0);
        auto actual = Decode(shortSource, static_cast<unsigned>(shortSource.size()));
        assert(actual.size() == (frames / 4) * 4);
    }
    // Regression for the old missing-song-start symptom: no 0.3-second
    // initial loss. An immediate nonzero signal must reach the output
    // within the FIR's sub-millisecond group delay.
    std::vector<unsigned char> instant(4000 * 4, 0);
    for (size_t i = 0; i < 4000; ++i) {
        const int16_t frame[2] = {12000, -6000};
        std::memcpy(instant.data() + i * 4, frame, 4);
    }
    const auto started = Decode(instant, 8192);
    size_t firstAudible = started.size() / 4;
    for (size_t i = 0; i < started.size() / 4; ++i) {
        int16_t left{};
        std::memcpy(&left, started.data() + i * 4, sizeof(left));
        if (std::abs(static_cast<int>(left)) > 100) {
            firstAudible = i;
            break;
        }
    }
    assert(firstAudible < 30); // <0.7 ms, nowhere near 300 ms

    // Four oscilloscope tracks should stay on the *output* 44.1-kHz clock,
    // across arbitrary tracker-tick boundaries that aren't multiples of 4.
    Tracker4xOutput captures;
    std::vector<int16_t> wave;
    std::array<int16_t, 997 * 4> channels{};
    for (size_t i = 0; i < 997; ++i) for (size_t cidx = 0; cidx < 4; ++cidx)
        channels[i * 4 + cidx] = static_cast<int16_t>(1000 + 1500 * cidx);
    const auto onWave = [&wave](const int16_t* pcm, unsigned frames) {
        wave.insert(wave.end(), pcm, pcm + static_cast<size_t>(frames) * 4);
    };
    captures.PushChannels(channels.data(), 303, onWave);
    captures.PushChannels(channels.data() + 303 * 4, 694, onWave);
    assert(wave.size() == (997 / 4) * 4);
    for (size_t i = 0; i < wave.size(); ++i)
        assert(wave[i] == static_cast<int16_t>(1000 + 1500 * (i % 4)));
    std::printf("MOD/S3M FIR 4x tests OK: %zu output frames, passband RMS %.1f; 33-kHz alias RMS %.4f\n",
                a.size() / 4, level, noise);
}
