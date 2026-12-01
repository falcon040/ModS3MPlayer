#pragma once

// Validated, song-wide settings: the source decoders, FIR decimator and
// waveOut endpoint must use the same values for the entire playback pass.
struct AudioSettings {
    unsigned sampleRate = 44100;
    unsigned oversampling = 4;
    unsigned outputBits = 16;
    // Override only for a decoder with a capped mixer clock, if needed.
    // 0 means derive quality directly from the selected oversampling.
    unsigned firQualityFactor = 0;
    // AtariAudio YM analog output only: 0=unfiltered, 1=STF, 2=PWM.
    unsigned atariAnalogFilter = 0;
    // 0 = original Blackman, 1 = SoXR. SoXR precision recipe 4..7; phase 0/25/50.
    unsigned resampler = 0;
    unsigned soxrQuality = 6;
    unsigned soxrPhase = 50;
    constexpr unsigned FirQuality() const noexcept { return firQualityFactor ? firQualityFactor : oversampling; }
    constexpr unsigned FirTaps() const noexcept { return oversampling * (FirQuality() == 8 ? 160u : FirQuality() == 4 ? 80u : 40u) + 1; }
    constexpr unsigned OutputFrameBytes() const noexcept { return outputBits / 4; }
    constexpr unsigned MixerRate() const noexcept { return sampleRate * oversampling; }
    constexpr bool Valid() const noexcept {
        return (sampleRate == 44100 || sampleRate == 48000) &&
               (oversampling == 2 || oversampling == 4 || oversampling == 8) &&
               (outputBits == 16 || outputBits == 32) &&
               (firQualityFactor == 0 || firQualityFactor == 2 || firQualityFactor == 4 || firQualityFactor == 8) &&
               atariAnalogFilter <= 2 && resampler <= 1 && soxrQuality >= 4 && soxrQuality <= 7 &&
               (soxrPhase == 0 || soxrPhase == 25 || soxrPhase == 50);
    }
};
