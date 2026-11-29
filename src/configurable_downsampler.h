#pragma once
#include "audio_settings.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <memory>
#include "soxr_stream.h"

// Streaming Blackman-windowed FIR lowpass and integer-factor decimator.
// Normalized float input/output, double-precision coefficients and sums.
// Quality follows the requested oversampling, even if UADE caps its clock.
class ConfigurableDownsampler final {
public:
    explicit ConfigurableDownsampler(AudioSettings config = {}, bool /*preserveStereoMid*/ = false)
        : factor_(config.Valid() ? config.oversampling : 4),
          taps_(config.Valid() ? config.FirTaps() : AudioSettings{}.FirTaps()),
          kernel_(taps_), history_(taps_ * 2, 0) {
#ifdef MODS3M_ENABLE_SOXR
        if (config.Valid() && config.resampler) {
            soxr_ = std::make_unique<SoxrStream>(config);
            return;
        }
#endif
        constexpr double pi = 3.14159265358979323846;
        const double cutoff = (config.sampleRate == 48000 ? 21000.0 : 19400.0) /
                              static_cast<double>(config.Valid() ? config.MixerRate() : AudioSettings{}.MixerRate());
        const double center = static_cast<double>(taps_ - 1) / 2.0;
        double sum = 0;
        for (size_t i = 0; i < taps_; ++i) {
            const double t = static_cast<double>(i) - center;
            const double sinc = t == 0.0 ? 2.0 * cutoff
                : std::sin(2.0 * pi * cutoff * t) / (pi * t);
            const double angle = 2.0 * pi * static_cast<double>(i) /
                                 static_cast<double>(taps_ - 1);
            const double blackman = 0.42 - 0.5 * std::cos(angle) +
                                    0.08 * std::cos(2.0 * angle);
            kernel_[i] = sinc * blackman;
            sum += kernel_[i];
        }
        for (double& v : kernel_) v /= sum;
    }

    void SetOutputFade(unsigned frames, uint64_t length=0, bool smooth=false) noexcept {
#ifdef MODS3M_ENABLE_SOXR
        if(soxr_) soxr_->SetFade(frames,length,smooth);
#else
        (void)frames; (void)length; (void)smooth;
#endif
    }
    void SetMixedScopes() noexcept {
#ifdef MODS3M_ENABLE_SOXR
        if(soxr_) soxr_->SetMixedScopes();
#endif
    }
    size_t Taps() const noexcept { return taps_; }
    size_t Process(const float* input, size_t frames, float* output) noexcept {
        return ProcessImpl(input, frames, output);
    }
    size_t Process(const int16_t* input, size_t frames, float* output) noexcept {
        return ProcessImpl(input, frames, output);
    }
    // Compatibility adapter for standalone legacy PCM tests. Playback never
    // uses this overload: quantization is done only at the WaveOut boundary.
    size_t Process(const int16_t* input, size_t frames, int16_t* output) noexcept {
        return ProcessImpl(input, frames, output);
    }
private:
    static float Normalize(float v) noexcept { return v; }
    static float Normalize(int16_t v) noexcept { return static_cast<float>(v) / 32768.0f; }
    static void Store(float& out, double v) noexcept { out = static_cast<float>(v); }
    static void Store(int16_t& out, double v) noexcept {
        out = static_cast<int16_t>(std::lround(std::clamp(v * 32768.0, -32768.0, 32767.0)));
    }
    template<class Input, class Output>
    size_t ProcessImpl(const Input* input, size_t frames, Output* output) noexcept {
#ifdef MODS3M_ENABLE_SOXR
        if(soxr_) return soxr_->Process(input,frames,output);
#endif
        if (!input || !output) return 0;
        size_t produced = 0;
        for (size_t frame = 0; frame < frames; ++frame) {
            history_[index_*2] = Normalize(input[frame*2]);
            history_[index_*2+1] = Normalize(input[frame*2+1]);
            if (++index_ == taps_) index_ = 0;
            if (++phase_ != factor_) continue;
            phase_ = 0;
            double left = 0, right = 0;
            size_t at = index_;
            for (size_t tap = 0; tap < taps_; ++tap) {
                if (at == 0) at = taps_;
                --at;
                left += kernel_[tap] * history_[at*2];
                right += kernel_[tap] * history_[at*2+1];
            }
            // Linear L/R filtering preserves their common mid without any
            // intermediate integer rounding or clipping of the side signal.
            Store(output[produced*2], left);
            Store(output[produced*2+1], right);
            ++produced;
        }
        return produced;
    }
#ifdef MODS3M_ENABLE_SOXR
    std::unique_ptr<SoxrStream> soxr_;
#endif
    unsigned factor_;
    size_t taps_;
    std::vector<double> kernel_;
    std::vector<float> history_;
    size_t index_ = 0;
    unsigned phase_ = 0;
};
