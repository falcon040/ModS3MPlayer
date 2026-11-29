#pragma once
// Visualization-only automatic gain for quiet OpenMPT/S3M tracker voices.
// NSP/MOD/XM PCM and visualization are untouched. No effect on sound output.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

class OpenMPTS3MScopeGain final {
public:
    void Process(std::int16_t* interleaved, std::size_t frames) noexcept {
        if (!interleaved || frames == 0) return;
        std::array<int, 4> peaks{};
        for (std::size_t i = 0; i < frames; ++i)
            for (std::size_t ch = 0; ch < 4; ++ch)
                peaks[ch] = std::max(peaks[ch], std::abs(static_cast<int>(interleaved[i * 4 + ch])));
        // Keep large waveforms unchanged. Make quiet but valid samples visible
        // without amplifying near-silence or producing unbounded gain.
        for (std::size_t ch = 0; ch < 4; ++ch) {
            if (peaks[ch] < 64) continue; // avoid pumping silence / quantization noise
            const float requested = std::clamp(16000.0f / static_cast<float>(peaks[ch]), 1.0f, 4.0f);
            if (requested < gains_[ch]) gains_[ch] = requested; // fast reduction on peaks
            else gains_[ch] += (requested - gains_[ch]) * 0.35f; // smooth increase
        }
        for (std::size_t i = 0; i < frames; ++i)
            for (std::size_t ch = 0; ch < 4; ++ch) {
                const float v = static_cast<float>(interleaved[i * 4 + ch]) * gains_[ch];
                interleaved[i * 4 + ch] = static_cast<std::int16_t>(std::clamp(
                    std::lround(v), -32768L, 32767L));
            }
    }
private:
    std::array<float, 4> gains_{{1.0f, 1.0f, 1.0f, 1.0f}};
};
