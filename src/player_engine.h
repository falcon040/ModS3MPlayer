#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;

// True only when playback reached the end normally. A user Stop is not an error.
bool PlayModule(const std::wstring& path,
                const std::atomic_bool& cancel,
                WaveOutSink& audio,
                std::wstring& error,
                std::atomic<uint64_t>& totalFrames);

// Play a module directly from a ZIP member; no filesystem access.
bool PlayModuleMemory(const std::vector<uint8_t>& bytes,
                      const std::atomic_bool& cancel, WaveOutSink& audio,
                      std::wstring& error, std::atomic<uint64_t>& totalFrames);
