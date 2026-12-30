#include "audio_waveout.h"
#include "stereo_mono_mix.h"
#include "soxr_stream.h"
#ifdef _WIN32
#include <mmreg.h>
#endif
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <cmath>

WaveOutSink::~WaveOutSink() { Close(); }

std::wstring WaveOutSink::WinmmError(MMRESULT code) {
    wchar_t message[MAXERRORLENGTH]{};
    if (waveOutGetErrorTextW(code, message, MAXERRORLENGTH) == MMSYSERR_NOERROR)
        return message;
    return L"Windows Audiofehler " + std::to_wstring(code);
}

bool WaveOutSink::Open(std::wstring& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shuttingDown_) return false;
    if (output_) {
        if (deviceFailed_) { error = lastError_; return false; }
        return true; // Never reopen the sound device between tracks.
    }
    completed_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!completed_) {
        error = lastError_ = L"Das Audioereignis konnte nicht erstellt werden.";
        return false;
    }
    WAVEFORMATEX format{};
    format.wFormatTag = settings_.outputBits == 32 ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = settings_.sampleRate;
    format.wBitsPerSample = static_cast<unsigned short>(settings_.outputBits);
    format.nBlockAlign = static_cast<unsigned short>(settings_.OutputFrameBytes());
    format.nAvgBytesPerSec = settings_.sampleRate * format.nBlockAlign;
    const MMRESULT result = waveOutOpen(&output_, WAVE_MAPPER, &format,
                                        reinterpret_cast<DWORD_PTR>(completed_), 0,
                                        CALLBACK_EVENT);
    if (result != MMSYSERR_NOERROR) {
        error = lastError_ = L"Audioausgabe nicht verfügbar: " + WinmmError(result);
        output_ = nullptr;
        CloseHandle(completed_);
        completed_ = nullptr;
        return false;
    }
    for (auto& block : buffers_) {
        block.header = {};
        block.header.lpData = block.pcm.data();
        block.prepared = false;
    }
    // Start the always-on stream immediately: the very first driver start
    // carries idle PCM, never a song's first note.
    try {
        pump_ = std::thread(&WaveOutSink::Pump, this);
    } catch (...) {
        waveOutClose(output_);
        output_ = nullptr;
        CloseHandle(completed_);
        completed_ = nullptr;
        error = lastError_ = L"Audio-Ausgabethread konnte nicht gestartet werden.";
        return false;
    }
    return true;
}

bool WaveOutSink::Reconfigure(AudioSettings requested, std::wstring& error) {
    if (!requested.Valid()) { error = L"Ungueltige Audioeinstellung."; return false; }
#ifndef MODS3M_ENABLE_SOXR
    if(requested.resampler) {error=L"SoXR ist in diesem Build nicht enthalten.";return false;}
#endif
    bool deviceReady;
    { std::lock_guard<std::mutex> lock(mutex_); deviceReady = output_ && !deviceFailed_; }
    if (requested.sampleRate == settings_.sampleRate &&
        requested.oversampling == settings_.oversampling &&
        requested.outputBits == settings_.outputBits &&
        requested.atariAnalogFilter == settings_.atariAnalogFilter &&
        requested.resampler == settings_.resampler && requested.soxrQuality == settings_.soxrQuality &&
        requested.soxrPhase == settings_.soxrPhase && deviceReady) return true;
    // Only the configuration operation may restart waveOut. Normal track
    // changes still preserve the continuous device stream.
    if (requested.sampleRate != settings_.sampleRate ||
        requested.outputBits != settings_.outputBits || !deviceReady) {
        Close();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            settings_ = requested;
            shuttingDown_ = false;
            deviceFailed_ = false;
            cancelled_ = false;
            paused_ = false;
            draining_ = false;
            playbackStarted_ = false;
            trackActive_ = false;
            generation_ = 0;
            writtenFrames_ = submittedFrames_ = completedFrames_ = 0;
            deviceFramesSubmitted_ = deviceFramesCompleted_ = deviceFramesPlayed_ = 0;
            spectrumHistory_.Reset(0);
            dsp_.Reset();
            channelFramesWritten_ = 0;
            visualGains_.fill(1.0f);
            pending_.clear();
            lastError_.clear();
        }
        return Open(error);
    }
    settings_.oversampling = requested.oversampling; // pump reads sampleRate concurrently
    settings_.firQualityFactor = requested.firQualityFactor;
    settings_.atariAnalogFilter = requested.atariAnalogFilter;
    settings_.resampler = requested.resampler;
    settings_.soxrQuality = requested.soxrQuality;
    settings_.soxrPhase = requested.soxrPhase;
    return true;
}

void WaveOutSink::PrepareForPlayback() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++generation_;
        dsp_.Reset();
        spectrumHistory_.Reset(deviceFramesSubmitted_);
        pending_.clear();
        cancelled_ = false;
        paused_ = false;
        draining_ = false;
        playbackStarted_ = false;
        trackActive_ = true;
        writtenFrames_ = 0;
        submittedFrames_ = 0;
        completedFrames_ = 0;
        channelFramesWritten_ = 0;
        visualGains_.fill(1.0f);
        if (!deviceFailed_) lastError_.clear();
        // Do not touch output_, completed_, device frame counters or queued
        // WAVEHDRs: keeping the endpoint alive is the entire purpose here.
    }
    changed_.notify_all();
}

bool WaveOutSink::Write(const unsigned char* data, unsigned length) {
    if (!data || length == 0 || length > kFramesPerBlock * 4 || length % 4 != 0) return false;
    std::array<float, kFramesPerBlock * 2> samples{};
    for (unsigned i = 0; i < length / 2; ++i) {
        const unsigned raw = unsigned(data[2*i]) | (unsigned(data[2*i+1]) << 8);
        const int value = raw < 32768 ? int(raw) : int(raw) - 65536;
        samples[i] = static_cast<float>(value) / 32768.0f;
    }
    return WriteFloat(samples.data(), length / 4);
}

bool WaveOutSink::WriteFloat(const float* data, unsigned frames) {
    if (!data || !frames || frames > kFramesPerBlock) return false;
#ifdef MODS3M_ENABLE_SOXR
    if (settings_.resampler) {
        auto* stream=SoxrStream::Active();
        if (!stream || stream->Failed()) {
            std::lock_guard<std::mutex> lock(mutex_);
            if(lastError_.empty()&&!cancelled_) lastError_=L"SoXR: Resampler nicht verfügbar.";
            return false;
        }
        const unsigned skip=stream->SkipPrefix(frames);
        if (skip==frames) {
            std::lock_guard<std::mutex> lock(mutex_);
            return !shuttingDown_&&!deviceFailed_&&!cancelled_&&trackActive_&&output_&&lastError_.empty();
        }
        data+=skip*2;frames-=skip;
    }
#endif
    return EnqueueFloat(data,frames);
}

bool WaveOutSink::EnqueueFloat(const float* data, unsigned frames) {
    if (!data || !frames || frames > kFramesPerBlock) return false;
#ifdef MODS3M_ENABLE_SOXR
    if (settings_.resampler && SoxrStream::Active() && SoxrStream::Active()->MixedScopes()) {
        std::array<int16_t,kFramesPerBlock*4> scopes{};
        for(unsigned i=0;i<frames;++i) for(unsigned c=0;c<2;++c)
            scopes[i*4+c]=static_cast<int16_t>(std::clamp(std::isfinite(data[i*2+c])?data[i*2+c]*32768.f:0.f,-32768.f,32767.f));
        StoreChannelSamples(scopes.data(),frames,2);
    }
#endif
    std::unique_lock<std::mutex> lock(mutex_);
    changed_.wait(lock, [this] {
        return shuttingDown_ || deviceFailed_ || cancelled_ || !trackActive_ || !lastError_.empty() ||
               pending_.size() < softwareQueueBlocks_;
    });
    if (shuttingDown_ || deviceFailed_ || cancelled_ || !trackActive_ || !output_ || !lastError_.empty())
        return false;
    Packet packet;
    packet.frames = frames;
    std::copy_n(data, frames * 2, packet.data.data());
    pending_.push_back(std::move(packet));
    writtenFrames_ += frames;
    lock.unlock();
    changed_.notify_all();
    return true;
}

void WaveOutSink::Pump() {
    // Exactly this thread owns waveOutWrite and header unpreparation. The
    // decoder threads only provide PCM to pending_, never operate the device.
#ifdef _WIN32
    // Prevent a busy compiler (or other normal-priority CPU workload) from
    // starving the device feeder. Best effort; do not change process-wide
    // priority or use TIME_CRITICAL, which could starve other system threads.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#endif
    for (;;) {
        HANDLE event = nullptr;
        bool didWork = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (shuttingDown_ || deviceFailed_) break;
            if (!output_) break;
            event = completed_;
            for (auto& block : buffers_) {
                if (block.prepared) {
                    if (!(block.header.dwFlags & WHDR_DONE)) continue;
                    const uint64_t deviceFrameEnd = block.deviceFrameStart +
                        block.header.dwBufferLength / settings_.OutputFrameBytes();
                    if (waveOutUnprepareHeader(output_, &block.header, sizeof(WAVEHDR)) !=
                        MMSYSERR_NOERROR) continue;
                    block.prepared = false;
                    // Independent of GUI visibility, track changes and WinMM's
                    // 32-bit cursor: a completed buffer is an absolute device
                    // position, including idle audio.
                    deviceFramesCompleted_ = std::max(deviceFramesCompleted_, deviceFrameEnd);
                    didWork = true;
                    if (block.generation == generation_ && block.songFrames)
                        completedFrames_ = std::max(completedFrames_,
                            block.songFrameStart + block.songFrames);
                }

                bool sendMusic = false;
                if (trackActive_ && !cancelled_ && !paused_) {
                    if (!playbackStarted_ &&
                        (pending_.size() >= kStartQueueBlocks || draining_))
                        playbackStarted_ = true;
                    sendMusic = playbackStarted_ && !pending_.empty() &&
                                deviceFramesSubmitted_ >= settings_.sampleRate / 2;
                }
                Packet packet;
                packet.frames = kFramesPerBlock;
                block.generation = 0;
                block.songFrames = 0;
                block.songFrameStart = 0;
                const float gain = static_cast<float>(volumePercent_.load(std::memory_order_relaxed)) / 100.0f;
                if (sendMusic) {
                    packet = std::move(pending_.front());
                    pending_.pop_front();
                    const int mono = stereoMonoPercent_.load(std::memory_order_relaxed);
                    stereo_mono_mix::ApplyFloat(packet.data.data(), packet.frames, mono);
                    dsp_.Apply(packet.data.data(), packet.frames, settings_.sampleRate, dspSettings_);
                    block.generation = generation_;
                    block.songFrameStart = submittedFrames_;
                    block.songFrames = packet.frames;
                    submittedFrames_ += block.songFrames;
                } else {
                    // Same near-silent continuous endpoint signal as before.
                    for (unsigned frame = 0; frame < packet.frames; ++frame) {
                        const float idle = ((deviceFramesSubmitted_ + frame) & 1ULL)
                            ? 4.0f/32768.0f : -4.0f/32768.0f;
                        packet.data[2*frame] = packet.data[2*frame+1] = idle;
                    }
                }
                // Final conversion happens only here, after the float mixer
                // and gain. Both endpoints receive finite, bounded samples.
                for (unsigned i = 0; i < packet.frames * 2; ++i) {
                    const float sample = packet.data[i] * gain;
                    const float v = std::isfinite(sample) ? std::clamp(sample, -1.0f, 1.0f) : 0.0f;
                    if (settings_.outputBits == 32) {
                        std::memcpy(block.pcm.data() + i * sizeof(float), &v, sizeof(float));
                    } else {
                        const int q = static_cast<int>(std::lround(v * 32768.0f));
                        const uint16_t u = static_cast<uint16_t>(std::clamp(q, -32768, 32767));
                        block.pcm[2*i] = static_cast<char>(u & 0xffu);
                        block.pcm[2*i+1] = static_cast<char>(u >> 8);
                    }
                }
                const unsigned bytes = packet.frames * settings_.OutputFrameBytes();
                block.deviceFrameStart = deviceFramesSubmitted_;
                block.header = {};
                block.header.lpData = block.pcm.data();
                block.header.dwBufferLength = bytes;
                MMRESULT result = waveOutPrepareHeader(output_, &block.header, sizeof(WAVEHDR));
                if (result == MMSYSERR_NOERROR) {
                    block.prepared = true;
                    result = waveOutWrite(output_, &block.header, sizeof(WAVEHDR));
                    if (result != MMSYSERR_NOERROR) {
                        waveOutUnprepareHeader(output_, &block.header, sizeof(WAVEHDR));
                        block.prepared = false;
                    }
                }
                if (result != MMSYSERR_NOERROR) {
                    lastError_ = L"Windows-Audiopuffer: " + WinmmError(result);
                    deviceFailed_ = true;
                    trackActive_ = false;
                    pending_.clear();
                    break;
                }
                spectrumHistory_.Capture(deviceFramesSubmitted_, block.pcm.data(),
                    packet.frames, settings_.OutputFrameBytes(), sendMusic);
                deviceFramesSubmitted_ += packet.frames;
                didWork = true;
            }
        }
        if (didWork) changed_.notify_all();
        // Signalled on completion, but also poll to accommodate buggy drivers.
        WaitForSingleObject(event, didWork ? 5 : 15);
    }
    changed_.notify_all();
}

bool WaveOutSink::Drain() {
#ifdef MODS3M_ENABLE_SOXR
    if (settings_.resampler) {
        auto* stream=SoxrStream::Active();
        if (stream && !stream->Finish([this](const float* pcm,unsigned frames){return EnqueueFloat(pcm,frames);})) {
            std::lock_guard<std::mutex> lock(mutex_);
            if(lastError_.empty()&&!cancelled_) lastError_=L"SoXR: Restpuffer konnte nicht ausgegeben werden.";
            return false;
        }
    }
#endif
    std::unique_lock<std::mutex> lock(mutex_);
    if (shuttingDown_ || cancelled_ || !trackActive_ || !output_) return false;
    draining_ = true; // Start even a tune shorter than two PCM blocks.
    lock.unlock();
    changed_.notify_all();
    lock.lock();
    changed_.wait(lock, [this] {
        return shuttingDown_ || deviceFailed_ || cancelled_ || !trackActive_ || !lastError_.empty() ||
               (pending_.empty() && completedFrames_ >= writtenFrames_);
    });
    return !shuttingDown_ && !cancelled_ && trackActive_ && lastError_.empty();
}

void WaveOutSink::SetPaused(bool paused) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        paused_ = paused;
        // waveOutPause would stop the endpoint and reintroduce the startup
        // problem. The pump plays idle PCM while decoding is paused.
    }
    changed_.notify_all();
}

void WaveOutSink::SetStereoMonoPercent(int percent) noexcept {
    stereoMonoPercent_.store(std::clamp(percent, 0, 100), std::memory_order_relaxed);
}

void WaveOutSink::SetDspSettings(audio_dsp::Settings settings) {
    settings.Validate();
    std::lock_guard<std::mutex> lock(mutex_);
    dspSettings_=settings;
}

void WaveOutSink::SetVolumePercent(int percent) noexcept {
    volumePercent_.store(std::clamp(percent, 0, 120), std::memory_order_relaxed);
}

void WaveOutSink::SetSoftwareQueueBlocks(unsigned blocks) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        softwareQueueBlocks_ = std::clamp(blocks,
            kMinSoftwareQueueBlocks, kMaxSoftwareQueueBlocks);
        // Never discard already decoded PCM when decreasing the limit.
        // Write() simply waits until the queued block count drops below it.
    }
    changed_.notify_all();
}

unsigned WaveOutSink::SoftwareQueueBlocks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return softwareQueueBlocks_;
}

void WaveOutSink::Stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cancelled_ = true;
        trackActive_ = false;
        paused_ = false;
        draining_ = false;
        pending_.clear();
        // Do not call waveOutReset: the stream must stay active on transitions.
        // Up to six already submitted blocks can still finish (~279 ms at 44.1 kHz).
    }
    changed_.notify_all();
}

void WaveOutSink::Close() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        shuttingDown_ = true;
        cancelled_ = true;
        trackActive_ = false;
        pending_.clear();
    }
    changed_.notify_all();
    if (completed_) SetEvent(completed_);
    if (pump_.joinable()) pump_.join();
    std::lock_guard<std::mutex> lock(mutex_);
    if (output_) {
        waveOutReset(output_); // ONLY on program shutdown.
        for (auto& block : buffers_) {
            if (block.prepared) {
                waveOutUnprepareHeader(output_, &block.header, sizeof(WAVEHDR));
                block.prepared = false;
            }
        }
        waveOutClose(output_);
        output_ = nullptr;
    }
    if (completed_) {
        CloseHandle(completed_);
        completed_ = nullptr;
    }
}

bool WaveOutSink::IsOpen() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return output_ != nullptr && !deviceFailed_;
}

bool WaveOutSink::HasMusicFrames() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return writtenFrames_ != 0;
}

std::wstring WaveOutSink::LastError() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lastError_;
}

namespace {
constexpr uint64_t kCursorPeriod = uint64_t{1} << 32;

// Map a wrapping position to the only possible value in the known queue
// interval. Unlike a delta accumulator this also works on the first read
// after any number of wraps, or after a skipped/invalid position report.
bool ResolveDevicePosition(uint64_t raw, uint64_t period, uint64_t first,
                           uint64_t last, uint64_t& position) noexcept {
    if (raw >= period || first > last) return false;
    const uint64_t remainder = first % period;
    const uint64_t delta = raw >= remainder ? raw - remainder
                                          : period - remainder + raw;
    if (delta > last - first) return false;
    position = first + delta;
    return true;
}
}

void WaveOutSink::ReadDevicePositionLocked() const {
    if (!output_) return;

    // At most six device blocks can be outstanding, regardless of software
    // FIFO size. Completed headers provide a tighter independent lower bound.
    constexpr uint64_t maxQueued = uint64_t{kBufferCount} * kFramesPerBlock;
    static_assert(spectrum::kHistoryFrames >= maxQueued + spectrum::kFftSize,
                  "FFT history must hold all queued frames and one played window");
    const uint64_t last = deviceFramesSubmitted_;
    const uint64_t first = std::min(last, std::max(deviceFramesCompleted_,
        last > maxQueued ? last - maxQueued : uint64_t{0}));
    // If the driver fails, returns an unsupported type or gives a position
    // inconsistent with the queue, use only confirmed/conservatively played
    // frames. Never feed unplayed PCM to the FFT or let the cursor go stale.
    uint64_t played = first;
    uint64_t resolved = 0;
    const uint64_t frameBytes = settings_.OutputFrameBytes();

    MMTIME cursor{};
    cursor.wType = TIME_SAMPLES;
    if (waveOutGetPosition(output_, &cursor, sizeof(cursor)) == MMSYSERR_NOERROR) {
        switch (cursor.wType) {
        case TIME_SAMPLES: {
            const uint64_t raw = static_cast<uint32_t>(cursor.u.sample);
            // Prefer a genuine 32-bit sample counter. Some drivers can
            // expose samples derived from a wrapping byte counter instead.
            if (ResolveDevicePosition(raw, kCursorPeriod, first, last, resolved) ||
                ResolveDevicePosition(raw, kCursorPeriod / frameBytes, first, last, resolved))
                played = resolved;
            break;
        }
        case TIME_BYTES:
            if (ResolveDevicePosition(static_cast<uint32_t>(cursor.u.cb) / frameBytes,
                                      kCursorPeriod / frameBytes, first, last, resolved))
                played = resolved;
            break;
        case TIME_MS: {
            // Recover the epoch in milliseconds BEFORE converting to frames.
            // Converting the wrapped raw milliseconds to uint32_t frames loses
            // the actual millisecond wrap period (especially at 44.1 kHz).
            const uint64_t rate = settings_.sampleRate;
            const uint64_t firstMs = first * 1000 / rate;
            const uint64_t lastMs = (last * 1000 + rate - 1) / rate;
            if (ResolveDevicePosition(static_cast<uint32_t>(cursor.u.ms),
                                      kCursorPeriod, firstMs, lastMs, resolved))
                played = std::clamp(resolved * rate / 1000, first, last);
            break;
        }
        default: break;
        }
    }
    deviceFramesPlayed_ = std::clamp(std::max(deviceFramesPlayed_, played), first, last);
}

bool WaveOutSink::WaveOutFramePositionLocked(uint64_t& frames) const {
    if (!output_ || cancelled_ || !trackActive_) return false;
    ReadDevicePositionLocked();
    uint64_t played = completedFrames_;
    for (const auto& block : buffers_) {
        if (!block.prepared || !block.songFrames || block.generation != generation_) continue;
        if (deviceFramesPlayed_ <= block.deviceFrameStart) continue;
        const uint64_t advanced = std::min<uint64_t>(block.songFrames,
            deviceFramesPlayed_ - block.deviceFrameStart);
        played = std::max(played, block.songFrameStart + advanced);
    }
    frames = std::min(played, writtenFrames_);
    return true;
}

double WaveOutSink::PlaybackSeconds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    uint64_t frames = 0;
    if (!WaveOutFramePositionLocked(frames)) return 0.0;
    return static_cast<double>(frames) / static_cast<double>(settings_.sampleRate);
}

void WaveOutSink::WriteChannelSamples(const int16_t* interleaved, unsigned frames,
                                      unsigned activeChannels) {
#ifdef MODS3M_ENABLE_SOXR
    if (settings_.resampler && SoxrStream::Active() && SoxrStream::Active()->MixedScopes()) return;
#endif
    StoreChannelSamples(interleaved,frames,activeChannels);
}
void WaveOutSink::StoreChannelSamples(const int16_t* interleaved, unsigned frames, unsigned activeChannels) {
    if (!interleaved || !frames) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (cancelled_ || !trackActive_) return;
    waveformChannels_ = std::clamp(activeChannels, 1u, 4u);
    // Scope-only automatic level adjustment. Keep the speaker PCM untouched.
    // Per-lane gain improves quiet codecs, but ignores near-silence to avoid
    // making quantization noise look like a playing instrument.
    std::array<int, 4> peaks{};
    for (unsigned i = 0; i < frames; ++i)
        for (size_t ch = 0; ch < 4; ++ch)
            peaks[ch] = std::max(peaks[ch], std::abs(static_cast<int>(interleaved[i * 4 + ch])));
    for (size_t ch = 0; ch < 4; ++ch) {
        if (peaks[ch] < 48) continue;
        const float target = std::clamp(14500.0f / static_cast<float>(peaks[ch]), 1.0f, 8.0f);
        if (target < visualGains_[ch]) visualGains_[ch] = target;
        else visualGains_[ch] += (target - visualGains_[ch]) * 0.28f;
    }
    for (unsigned i = 0; i < frames; ++i) {
        const size_t frame = static_cast<size_t>((channelFramesWritten_ + i) % kWaveformRingFrames);
        for (size_t ch = 0; ch < 4; ++ch) {
            const float value = interleaved[i * 4 + ch] * visualGains_[ch];
            const int quantized = static_cast<int>(value + (value >= 0 ? 0.5f : -0.5f));
            channelRing_[frame * 4 + ch] = static_cast<int16_t>(std::clamp(quantized, -32768, 32767));
        }
    }
    channelFramesWritten_ += frames;
}

ChannelWaveformSnapshot WaveOutSink::GetChannelWaveformSnapshot() const {
    ChannelWaveformSnapshot view;
    std::lock_guard<std::mutex> lock(mutex_);
    view.activeChannels = waveformChannels_;
    uint64_t played = 0;
    if (!WaveOutFramePositionLocked(played)) return view;
    played = std::min(played, channelFramesWritten_);
    const uint64_t required = kOscilloscopeFrames + kTriggerSearchFrames + 1;
    if (played < required) return view;
    const uint64_t earliest = (channelFramesWritten_ > kWaveformRingFrames)
                                  ? channelFramesWritten_ - kWaveformRingFrames : 0;
    const uint64_t probe = played - required;
    if (probe < earliest) return view;
    const auto sampleAt = [this](uint64_t frame, size_t channel) -> int16_t {
        const size_t slot = static_cast<size_t>(frame % kWaveformRingFrames);
        return channelRing_[slot * ChannelWaveformSnapshot::kChannels + channel];
    };
    for (size_t ch = 0; ch < ChannelWaveformSnapshot::kChannels; ++ch) {
        uint64_t trigger = probe;
        for (uint64_t f = probe + 1; f <= probe + kTriggerSearchFrames; ++f) {
            if (sampleAt(f - 1, ch) <= 0 && sampleAt(f, ch) > 0) {
                trigger = f;
                break;
            }
        }
        for (size_t x = 0; x < ChannelWaveformSnapshot::kPoints; ++x) {
            const uint64_t index = trigger + x * (kOscilloscopeFrames - 1) /
                                                      (ChannelWaveformSnapshot::kPoints - 1);
            view.samples[ch][x] = static_cast<float>(sampleAt(index, ch)) / 32768.0f;
        }
    }
    view.valid = true;
    return view;
}

// The copy is protected by the audio mutex; the FFT itself runs on the UI thread.
spectrum::Snapshot WaveOutSink::GetSpectrumSnapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!output_ || deviceFailed_ || cancelled_ || paused_ || !trackActive_) return {};
    ReadDevicePositionLocked();
    return spectrumHistory_.Read(deviceFramesPlayed_, deviceFramesSubmitted_,
                                 settings_.sampleRate, settings_.OutputFrameBytes());
}
