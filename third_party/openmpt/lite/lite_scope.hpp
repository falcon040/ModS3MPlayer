#pragma once
// Four visual lanes fed by actual pre-master MOD/S3M/XM tracker channels for the player's scope.
// Only the rendering worker thread installs a capture buffer. The normal
// mixed stereo path does not use or depend on this visualization hook.
#include "soundlib/Mixer.h"
#include "../../../include/voice_scope_mapping.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace OpenMPTLiteScope {
struct Capture {
    std::int16_t* samples = nullptr; // interleaved 4 channels, caller zeroes it
    std::size_t capacity = 0;        // high-rate frames
    std::size_t offset = 0;
    // Map physical tracker channels to their ordinal among enabled channels.
    // 1..4 voices: one waveform per voice. 5+ voices: groups 1-4, 5-8,
    // 9-12, 13-16 -> lanes 1..4; subsequent groups wrap around.
    const std::vector<int>* channelOrdinals = nullptr;
    unsigned voiceCount = 0;

    int DisplaySlot(unsigned trackerChannel) const noexcept {
        if (!channelOrdinals || trackerChannel >= channelOrdinals->size()) return -1;
        const int ordinal = (*channelOrdinals)[trackerChannel];
        if (ordinal < 0) return -1;
        return voice_scope_slot(static_cast<unsigned>(ordinal), voiceCount);
    }

    void Record(unsigned channel, const OpenMPT::mixsample_t* before,
                const OpenMPT::mixsample_t* after, std::size_t frames) noexcept {
        if (!samples || !before || !after || channel >= 4 ||
            offset >= capacity) return;
        const std::size_t available = std::min(frames, capacity - offset);
        for (std::size_t i = 0; i < available; ++i) {
            // Capture only the contribution of this tracker channel.
            // OpenMPT's integer mixer uses signed 5.27 fixed-point PCM.
            // The previous divisor (8192) made the visual signal about half
            // as strong as the stereo PCM conversion (4096), so the OpenMPT
            // oscilloscope appeared much quieter than NSP at equal volume.
            // Use the PCM scale for *visualization only*. This does NOT
            // change the mixer, audible output, or the hardware volume.
            const std::int64_t left = static_cast<std::int64_t>(after[2*i]) - before[2*i];
            const std::int64_t right = static_cast<std::int64_t>(after[2*i+1]) - before[2*i+1];
            const std::int64_t mono = (left + right) / 4096;
            const std::size_t index = (offset + i)*4 + channel;
            const std::int64_t combined = static_cast<std::int64_t>(samples[index]) + mono;
            samples[index] = static_cast<std::int16_t>(
                std::clamp<std::int64_t>(combined, -32768, 32767));
        }
    }
};
inline thread_local Capture* active = nullptr;
} // namespace OpenMPTLiteScope
