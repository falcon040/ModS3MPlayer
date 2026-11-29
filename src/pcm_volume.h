#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Apply player volume to little-endian signed 16-bit interleaved PCM.
// 0% = mute, 100% = bit-exact passthrough, 120% = +20% linear gain.
// Saturating arithmetic prevents signed wraparound when boosting loud audio.
namespace pcm_volume {
inline void Apply(char* pcm, std::size_t bytes, int percent) noexcept {
    if (!pcm || bytes == 0) return;
    percent = std::clamp(percent, 0, 120);
    if (percent == 100) return; // Preserve the original waveform exactly.
    if (percent == 0) {
        std::memset(pcm, 0, bytes);
        return;
    }
    for (std::size_t i = 0; i + 1 < bytes; i += 2) {
        const unsigned low = static_cast<unsigned char>(pcm[i]);
        const unsigned high = static_cast<unsigned char>(pcm[i + 1]);
        const int raw = static_cast<int>(low | (high << 8));
        const int sample = raw < 0x8000 ? raw : raw - 0x10000;
        const int multiplied = sample * percent; // <= 32768 * 120, safe in int32
        const int rounded = multiplied >= 0 ? (multiplied + 50) / 100
                                           : -((-multiplied + 50) / 100);
        const int safe = std::clamp(rounded, -32768, 32767);
        const auto encoded = static_cast<std::uint16_t>(safe);
        pcm[i] = static_cast<char>(encoded & 0xffu);
        pcm[i + 1] = static_cast<char>(encoded >> 8);
    }
}
} // namespace pcm_volume
