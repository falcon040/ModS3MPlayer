#pragma once
// Shared SID/DAT and MOD/S3M: 176400-Hz stereo PCM -> 44100-Hz stereo PCM (4:1).
// A 161-tap normalized Blackman-windowed sinc FIR removes high-frequency
// content before decimation.  Filtering is continuous across PCM blocks.
// The external waveOut device remains 44100 Hz / 16-bit / stereo.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

class Sid4xDownsampler final {
public:
    static constexpr unsigned kFactor = 4;
    static constexpr size_t kTaps = 161;

    // Output must have space for ceil((inputFrames + 3) / 4) stereo frames.
    // The returned count is always the exact number of written stereo frames.
    size_t Process(const int16_t* input, size_t inputFrames, int16_t* output) noexcept {
        if (!input || !output) return 0;
        const auto& kernel = Coefficients();
        size_t produced = 0;
        for (size_t frame = 0; frame < inputFrames; ++frame) {
            history_[writeIndex_][0] = input[frame * 2];
            history_[writeIndex_][1] = input[frame * 2 + 1];
            if (++writeIndex_ == kTaps) writeIndex_ = 0;
            if (++phase_ != kFactor) continue;
            phase_ = 0;

            double left = 0.0, right = 0.0;
            size_t at = writeIndex_; // index after most recently stored frame
            for (size_t tap = 0; tap < kTaps; ++tap) {
                if (at == 0) at = kTaps;
                --at;
                left += kernel[tap] * history_[at][0];
                right += kernel[tap] * history_[at][1];
            }
            output[produced * 2] = Saturate(left);
            output[produced * 2 + 1] = Saturate(right);
            ++produced;
        }
        return produced;
    }

private:
    // 19.4 kHz cutoff; transition band fits below the 22.05 kHz output
    // Nyquist limit, avoiding aliasing of ultrasonic SID oscillator content.
    static const std::array<double, kTaps>& Coefficients() {
        static const std::array<double, kTaps> kernel = [] {
            std::array<double, kTaps> values{};
            constexpr double pi = 3.1415926535897932384626433832795;
            constexpr double cutoff = 19400.0 / 176400.0;
            constexpr double center = (kTaps - 1) / 2.0;
            double sum = 0.0;
            for (size_t i = 0; i < kTaps; ++i) {
                const double t = static_cast<double>(i) - center;
                const double sinc = t == 0.0 ? 2.0 * cutoff
                    : std::sin(2.0 * pi * cutoff * t) / (pi * t);
                const double angle = 2.0 * pi * static_cast<double>(i) /
                                     static_cast<double>(kTaps - 1);
                const double blackman = 0.42 - 0.5 * std::cos(angle) +
                                        0.08 * std::cos(2.0 * angle);
                values[i] = sinc * blackman;
                sum += values[i];
            }
            for (double& value : values) value /= sum;
            return values;
        }();
        return kernel;
    }

    static int16_t Saturate(double sample) noexcept {
        const long rounded = std::lround(sample);
        return static_cast<int16_t>(std::clamp(rounded, -32768L, 32767L));
    }

    std::array<std::array<int16_t, 2>, kTaps> history_{};
    size_t writeIndex_ = 0;
    unsigned phase_ = 0;
};
