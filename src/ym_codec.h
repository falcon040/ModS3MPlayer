#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;
struct YmTrackInfo {
    std::wstring title, author, comment, format;
    uint32_t frames=0, frameRate=0, clock=0, loopFrame=0;
    unsigned channels=3;
    double mixDuration=0;
    double DurationSeconds() const noexcept {
        return frameRate ? double(frames)/frameRate : mixDuration;
    }
};
bool ReadYmInfoMemory(const std::vector<uint8_t>& bytes, YmTrackInfo& info);
bool ReadYmInfo(const std::wstring& path, YmTrackInfo& info);
bool PlayYmMemory(const std::vector<uint8_t>& bytes, std::atomic_bool& cancel,
                  WaveOutSink& audio, std::wstring& error, std::atomic<uint64_t>& totalFrames);
bool PlayYm(const std::wstring& path, std::atomic_bool& cancel,
            WaveOutSink& audio, std::wstring& error, std::atomic<uint64_t>& totalFrames);

// Validate using the existing StSound parser and unpack with bounded LHA.
bool PrepareAtariYm(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& raw, YmTrackInfo& info);
