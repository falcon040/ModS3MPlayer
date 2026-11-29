#pragma once
// Amiga (Future Composer, TFMX, Hippel/COSO, SMOD, MCMD, DNS) output path.
// The Paula mixer synthesizes stereo PCM at outputHz * 2/4/8, then
// this stateful FIR decimates to 44100 or 48000 Hz for waveOut.
// Keep one instance for the whole song: resetting at buffer boundaries would
// cause clicks and corrupt the filter's frequency response.

#include "sid_oversampling.h"
#include "configurable_downsampler.h"
#include <cstddef>
#include <cstdint>

class Amiga4xDownsampler final {
public:
    explicit Amiga4xDownsampler(AudioSettings settings = {}) : fir_(settings) {}
    static constexpr unsigned kOutputRate = 44100;
    static constexpr unsigned kOversampling = Sid4xDownsampler::kFactor;
    static constexpr unsigned kMixerRate = kOutputRate * kOversampling;

    // Buffers contain signed 16-bit interleaved stereo samples.
    // The source mixer is called with an exact multiple of four frames.
    // The return value is measured in OUTPUT stereo frames (not samples).
    size_t Process(const int16_t* highRateStereo, size_t highRateFrames,
                   int16_t* outputStereo) noexcept {
        return fir_.Process(highRateStereo, highRateFrames, outputStereo);
    }

    size_t Process(const int16_t* highRateStereo, size_t highRateFrames,
                   float* outputStereo) noexcept {
        return fir_.Process(highRateStereo, highRateFrames, outputStereo);
    }
private:
    ConfigurableDownsampler fir_;
};
