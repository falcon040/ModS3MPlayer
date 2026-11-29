#pragma once
// MOD/S3M configurable output stage. The tracker mixes at outputHz *
// oversampling (2x/4x/8x); a streaming FIR decimates into waveOut PCM.
//
// The stream state, output-block assembly and 4-channel oscilloscope clock
// survive calls and pattern/tick boundaries. No samples are intentionally
// skipped at the beginning, and incomplete final waveOut blocks are flushed.

#include "configurable_downsampler.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

class Tracker4xOutput final {
public:
    explicit Tracker4xOutput(AudioSettings settings = {})
        : settings_(settings), filter_(settings) {}
    static constexpr unsigned kInputHz = 176400;
    static constexpr unsigned kOutputHz = 44100;
    static constexpr size_t kOutputBlockBytes = 8192;
    static constexpr size_t kMaxInputBytes = 8192;  // dacio_win.c writer block
    static constexpr size_t kChannels = 4;

    // The writer must accept 4-byte-aligned blocks <= 8192 bytes. It returns
    // false on a stopped audio device or other write failure.
    template <class WriteFn>
    bool PushStereo(const unsigned char* bytes, unsigned length, WriteFn&& writer) {
        if (!bytes || !length || length > kMaxInputBytes || (length % 4) != 0)
            return false;
        std::memcpy(source_.data(), bytes, length);
        const size_t lowFrames = filter_.Process(source_.data(), length / 4,
                                                 filtered_.data());
        const unsigned char* pcm = reinterpret_cast<const unsigned char*>(filtered_.data());
        size_t remaining = lowFrames * 4;
        while (remaining) {
            const size_t take = remaining < kOutputBlockBytes - pendingBytes_
                ? remaining : kOutputBlockBytes - pendingBytes_;
            std::memcpy(pending_.data() + pendingBytes_, pcm, take);
            pendingBytes_ += take;
            pcm += take;
            remaining -= take;
            if (pendingBytes_ == kOutputBlockBytes) {
                if (!writer(pending_.data(), static_cast<unsigned>(pendingBytes_)))
                    return false;
                pendingBytes_ = 0;
            }
        }
        return true;
    }

    template <class WriteFn>
    bool FlushStereo(WriteFn&& writer) {
        if (!pendingBytes_) return true;
        if (!writer(pending_.data(), static_cast<unsigned>(pendingBytes_)))
            return false;
        pendingBytes_ = 0;
        return true;
    }

    // Native float PCM path: input blocks contain pairs of IEEE floats.
    // Preserve the old 2048-frame software-packet size, regardless of bits.
    template<class WriteFn>
    bool PushFloat(const unsigned char* bytes, unsigned length, WriteFn&& writer) {
        if (!bytes || !length || length > kMaxInputBytes || length % 8) return false;
        std::memcpy(floatSource_.data(), bytes, length);
        const size_t lowFrames = filter_.Process(floatSource_.data(), length / 8, floatFiltered_.data());
        for (size_t i = 0; i < lowFrames; ++i) {
            floatPending_[2*floatPendingFrames_] = floatFiltered_[2*i];
            floatPending_[2*floatPendingFrames_+1] = floatFiltered_[2*i+1];
            if (++floatPendingFrames_ == 2048) {
                if (!writer(floatPending_.data(), 2048)) return false;
                floatPendingFrames_ = 0;
            }
        }
        return true;
    }
    template<class WriteFn>
    bool FlushFloat(WriteFn&& writer) {
        if (!floatPendingFrames_) return true;
        if (!writer(floatPending_.data(), static_cast<unsigned>(floatPendingFrames_))) return false;
        floatPendingFrames_ = 0;
        return true;
    }

    // The 4 oscilloscope channels use the chosen internal sample clock.
    // Average each decimation group for display at the output rate.
    // A simple box average is sufficient for the *visualization only*; the
    // audible stereo uses the higher-quality FIR above.
    template <class ChannelFn>
    void PushChannels(const int16_t* samples, unsigned frames, ChannelFn&& output) {
        if (!samples || !frames) return;
        size_t ready = 0;
        for (unsigned frame = 0; frame < frames; ++frame) {
            for (size_t ch = 0; ch < kChannels; ++ch)
                channelSum_[ch] += samples[frame * kChannels + ch];
            if (++channelPhase_ != settings_.oversampling) continue;
            channelPhase_ = 0;
            for (size_t ch = 0; ch < kChannels; ++ch) {
                channelBlock_[ready * kChannels + ch] =
                    static_cast<int16_t>(channelSum_[ch] / static_cast<int32_t>(settings_.oversampling));
                channelSum_[ch] = 0;
            }
            if (++ready == kChannelBlockFrames) {
                output(channelBlock_.data(), static_cast<unsigned>(ready));
                ready = 0;
            }
        }
        if (ready) output(channelBlock_.data(), static_cast<unsigned>(ready));
    }

private:
    static constexpr size_t kChannelBlockFrames = 512;
    AudioSettings settings_;
    ConfigurableDownsampler filter_;
    // 8192 input bytes -> 2048 high-rate stereo frames -> <=512 low-rate
    // stereo frames. The arrays intentionally have extra capacity.
    std::array<int16_t, kMaxInputBytes / 2> source_{};
    std::array<int16_t, kMaxInputBytes / 2> filtered_{};
    std::array<unsigned char, kOutputBlockBytes> pending_{};
    size_t pendingBytes_ = 0;
    std::array<float, kMaxInputBytes / sizeof(float)> floatSource_{}, floatFiltered_{};
    std::array<float, 4096> floatPending_{};
    size_t floatPendingFrames_ = 0;
    std::array<int32_t, kChannels> channelSum_{};
    unsigned channelPhase_ = 0;
    std::array<int16_t, kChannelBlockFrames * kChannels> channelBlock_{};
};
