#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
class WaveOutSink;

// Logical channel count is optional; Paula always has four hardware voices.
struct UadeTrackMetadata {
    std::wstring format, replayer, module;
    unsigned channels = 0;
    int minSubsong = -1, maxSubsong = -1, currentSubsong = -1;
    bool formatReported = false;
    std::vector<std::wstring> extra;
};
using UadeMetadataCallback = std::function<void(const UadeTrackMetadata&)>;


bool PlayUADEMemory(const std::vector<uint8_t>& bytes, const std::wstring& filename,
                    unsigned selectedSubsong, const std::atomic_bool& cancel,
                    WaveOutSink& audio, std::wstring& error,
                    std::atomic<uint64_t>& totalFrames,
                    const UadeMetadataCallback& metadata = {});
bool PlayUADEFile(const std::wstring& file, unsigned selectedSubsong,
                  const std::atomic_bool& cancel, WaveOutSink& audio,
                  std::wstring& error, std::atomic<uint64_t>& totalFrames,
                    const UadeMetadataCallback& metadata = {});

// Existing native TFMX playlist entries may be MDAT/SMPL disk pairs or
// synthetic {TFMX}:N|archive paths; load their companion into UADE's RAM VFS.
bool PlayUADETfmx(const std::wstring& path, unsigned selectedSubsong,
                  const std::atomic_bool& cancel, WaveOutSink& audio,
                  std::wstring& error, std::atomic<uint64_t>& totalFrames,
                    const UadeMetadataCallback& metadata = {});
