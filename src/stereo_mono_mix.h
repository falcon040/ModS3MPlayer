#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

// Blend each channel with a percentage of the *opposite* channel, leaving
// 0% untouched. A constant-sum normalization prevents clipping/volume growth:
// outL = (100*L + percent*R)/(100+percent)
// outR = (100*R + percent*L)/(100+percent).
// Thus 50% means L+0.5R / R+0.5L (with level compensation), while 100%
// is exactly the arithmetic mono average in both speakers.
namespace stereo_mono_mix {
inline void ApplyFloat(float* pcm, std::size_t frames, int amountPercent) noexcept {
    if (!pcm || amountPercent <= 0) return;
    const float mix = static_cast<float>(std::min(amountPercent, 100)) / 100.0f;
    const float inv = 1.0f / (1.0f + mix);
    for (std::size_t i = 0; i < frames; ++i) {
        const float l = pcm[i*2], r = pcm[i*2+1];
        pcm[i*2] = (l + mix * r) * inv;
        pcm[i*2+1] = (r + mix * l) * inv;
    }
}
inline int32_t DivRoundNearest(int32_t value, int32_t divisor) noexcept {
    return value >= 0 ? (value + divisor / 2) / divisor
                      : -((-value + divisor / 2) / divisor);
}

inline void Apply(char* pcm, std::size_t length, int amountPercent) noexcept {
    if (!pcm || amountPercent <= 0) return;  // bit-exact stereo bypass
    const int mix = std::min(amountPercent, 100);
    const int divisor = 100 + mix;
    for (std::size_t i = 0; i + 3 < length; i += 4) {
        const auto byte = [&](std::size_t j) -> uint16_t {
            return static_cast<unsigned char>(pcm[j]);
        };
        const auto left = static_cast<int16_t>(byte(i) | (byte(i + 1) << 8));
        const auto right = static_cast<int16_t>(byte(i + 2) | (byte(i + 3) << 8));
        const int32_t l = DivRoundNearest(100 * static_cast<int32_t>(left) +
                                         mix * static_cast<int32_t>(right), divisor);
        const int32_t r = DivRoundNearest(100 * static_cast<int32_t>(right) +
                                         mix * static_cast<int32_t>(left), divisor);
        const uint16_t lu = static_cast<uint16_t>(static_cast<int16_t>(l));
        const uint16_t ru = static_cast<uint16_t>(static_cast<int16_t>(r));
        pcm[i] = static_cast<char>(lu & 0xffu);
        pcm[i + 1] = static_cast<char>(lu >> 8);
        pcm[i + 2] = static_cast<char>(ru & 0xffu);
        pcm[i + 3] = static_cast<char>(ru >> 8);
    }
}
} // namespace stereo_mono_mix
