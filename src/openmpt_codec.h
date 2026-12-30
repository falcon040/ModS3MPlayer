#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
#include <functional>
class WaveOutSink;
// Optional read-only notification from the successfully initialized module.
using OpenMPTPlaybackInfo = std::function<void(const std::wstring& format, unsigned channels, bool opl)>;

// libopenmpt 0.8.10 is built from the bundled source as a static library.
// This adapter accepts the same RAM payload as the NSP decoder.
bool PlayOpenMPTMemory(const std::vector<std::uint8_t>& input,
                       const std::atomic_bool& cancel, WaveOutSink& audio,
                       std::wstring& error, std::atomic<std::uint64_t>& totalFrames,
                       const OpenMPTPlaybackInfo& info = {});
bool PlayOpenMPT(const std::wstring& path, const std::atomic_bool& cancel,
                 WaveOutSink& audio, std::wstring& error,
                 std::atomic<std::uint64_t>& totalFrames,
                       const OpenMPTPlaybackInfo& info = {});

// Silent MOD duration probe for UADE; zero means unavailable.
double ProbeOpenMPTModDuration(const std::vector<std::uint8_t>& input,
                               const std::atomic_bool& cancel);

struct OpenMPTExtraInfo {
    std::wstring title, format, type;
    unsigned channels=0;
    std::vector<std::wstring> metadata;
};
bool ReadOpenMPTExtraInfoMemory(const std::vector<uint8_t>&,OpenMPTExtraInfo&);
bool ReadOpenMPTExtraInfo(const std::wstring&,OpenMPTExtraInfo&);
