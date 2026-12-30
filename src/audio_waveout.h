#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <mmsystem.h>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include "audio_settings.h"
#include "spectrum_analyzer.h"
#include "audio_dsp.h"

// Four separately captured tracker channels, aligned to the actual playback
// cursor (not to the decoder's ahead-of-time write cursor).
struct ChannelWaveformSnapshot {
    static constexpr size_t kChannels = 4;
    static constexpr size_t kPoints = 128;
    std::array<std::array<float, kPoints>, kChannels> samples{};
    bool valid = false;
    unsigned activeChannels = 4; // count of actual decoded signals (1..4)
};

// One waveOut device for the lifetime of the current output configuration. A dedicated pump feeds
// near-silent PCM when idle; it never closes, pauses, or resets the device
// during song changes. Decoders enqueue PCM without owning the device.
class WaveOutSink final {
public:
    WaveOutSink() = default;
    ~WaveOutSink();
    WaveOutSink(const WaveOutSink&) = delete;
    WaveOutSink& operator=(const WaveOutSink&) = delete;

    // Called on the UI thread once per selection, after the previous decoder
    // worker has stopped. Does NOT re-open/reset the Windows audio device.
    void PrepareForPlayback();
    // Idempotent; called once on WM_CREATE and by decoders as a fallback.
    bool Open(std::wstring& error);
    // Must be called after the previous decoder thread has stopped.
    bool Reconfigure(AudioSettings requested, std::wstring& error);
    AudioSettings Settings() const noexcept { return settings_; }
    // Reports an already opened stream, not a capability query.
    bool IsOpen() const;
    // Legacy 16-bit adapter (tests/clients); live decoders enqueue float frames.
    bool Write(const unsigned char* data, unsigned length);
    bool WriteFloat(const float* data, unsigned frames);
    bool Drain();
    void SetPaused(bool paused);
    void SetStereoMonoPercent(int percent) noexcept;
    void SetDspSettings(audio_dsp::Settings settings);
    void SetVolumePercent(int percent) noexcept;
    // Shared limits for the software FIFO and its UI slider.
    static constexpr unsigned kMinSoftwareQueueBlocks = 4;
    static constexpr unsigned kMaxSoftwareQueueBlocks = 20;
    static constexpr unsigned kDefaultSoftwareQueueBlocks = 12;
    // Live-adjustable software FIFO capacity, 4..20 whole PCM blocks.
    // This is independent of the (small) song-start prebuffer.
    void SetSoftwareQueueBlocks(unsigned blocks);
    unsigned SoftwareQueueBlocks() const;
    // Cancel ONLY the current song. The audio pump keeps the device running.
    void Stop();
    // Shutdown only, at player destruction (not at the end of a song).
    void Close();
    std::wstring LastError() const;
    bool HasMusicFrames() const; // excludes idle and SoXR transport frames
    double PlaybackSeconds() const;
    void WriteChannelSamples(const int16_t* interleaved, unsigned frames,
                             unsigned activeChannels = 4);
    ChannelWaveformSnapshot GetChannelWaveformSnapshot() const;
    spectrum::Snapshot GetSpectrumSnapshot() const;

public:
    // Read-only geometry for the technical audio information window.
    static constexpr unsigned kFramesPerBlock = 2048;
    static constexpr unsigned kBlockSize = kFramesPerBlock * 2 * sizeof(float);
    // Build tools can briefly occupy every CPU core. Keep a larger reservoir
    // of already decoded audio for the Windows device (6 * ~43-46 ms).
    static constexpr unsigned kBufferCount = 6;
    // Keep song changes responsive: 2 blocks are ~85-93 ms of audio.
    // The separate six device buffers absorb short scheduling stalls.
    static constexpr unsigned kStartQueueBlocks = 2;

private:
    friend struct WaveOutSinkLongRunTest; // deterministic long-run regression
    struct Packet {
        std::array<float, kFramesPerBlock * 2> data{};
        unsigned frames = 0;
    };
    struct Block {
        std::array<char, kBlockSize> pcm{};
        WAVEHDR header{};
        bool prepared = false;
        unsigned songFrames = 0;
        uint64_t songFrameStart = 0;
        uint64_t deviceFrameStart = 0;
        uint64_t generation = 0;
    };
    std::array<Block, kBufferCount> buffers_{};
    std::deque<Packet> pending_;
    // Guarded by mutex_: concurrent Write() and UI slider changes are safe.
    unsigned softwareQueueBlocks_ = kDefaultSoftwareQueueBlocks;
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    std::thread pump_;
    HWAVEOUT output_ = nullptr;
    HANDLE completed_ = nullptr;
    bool shuttingDown_ = false;
    bool deviceFailed_ = false;
    bool cancelled_ = false;
    bool paused_ = false;
    bool draining_ = false;
    bool playbackStarted_ = false;
    bool trackActive_ = false;
    uint64_t generation_ = 0;
    uint64_t writtenFrames_ = 0; // only this song, no idle audio
    uint64_t submittedFrames_ = 0;
    uint64_t completedFrames_ = 0;
    uint64_t deviceFramesSubmitted_ = 0; // continuous, including idle PCM
    uint64_t deviceFramesCompleted_ = 0; // confirmed by WHDR_DONE, including idle PCM
    mutable uint64_t deviceFramesPlayed_ = 0; // monotonic, bounded by the device queue
    std::atomic<int> stereoMonoPercent_{50};
    audio_dsp::Settings dspSettings_{}; // mutex_ only
    audio_dsp::Processor dsp_; // pump / mutex_ only
    std::atomic<int> volumePercent_{100}; // retained across songs, 0..120
    std::wstring lastError_;
    AudioSettings settings_{}; // UI writes only after worker thread terminates

    static constexpr size_t kWaveformRingFrames = 65536;
    static constexpr uint64_t kOscilloscopeFrames = 1024;
    static constexpr uint64_t kTriggerSearchFrames = 384;
    std::array<int16_t, kWaveformRingFrames * ChannelWaveformSnapshot::kChannels> channelRing_{};
    uint64_t channelFramesWritten_ = 0;
    spectrum::History spectrumHistory_;
    unsigned waveformChannels_ = 4;
    std::array<float, 4> visualGains_{{1.0f, 1.0f, 1.0f, 1.0f}};

    void StoreChannelSamples(const int16_t*,unsigned,unsigned);
    bool EnqueueFloat(const float* data, unsigned frames);
    void Pump();
    void ReadDevicePositionLocked() const;
    bool WaveOutFramePositionLocked(uint64_t& frames) const;
    static std::wstring WinmmError(MMRESULT code);
};
