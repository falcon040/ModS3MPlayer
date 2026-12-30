#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;
struct SidFpInfo {
    unsigned songs=0, startSong=0, chips=0, version=0;
    bool rsid=false, requiresBasicRom=false;
    std::wstring title, author, released, format, soundChips;
    bool ntsc=false;
    explicit operator bool() const noexcept { return songs != 0; }
    bool Playable() const noexcept { return songs != 0 && !requiresBasicRom; }
    std::vector<std::wstring> Metadata() const;
};
// Only complete PSID/RSID containers, never raw legacy DAT/INFO pairs.
SidFpInfo ReadSidFpInfoMemory(const std::vector<uint8_t>& bytes);
SidFpInfo ReadSidFpInfo(const std::wstring& path);
bool PlaySidFpMemory(const std::vector<uint8_t>& bytes, const std::atomic_bool& cancel,
                     WaveOutSink& audio, std::wstring& error, std::atomic<uint64_t>& totalFrames,
                     unsigned subSong=0);
bool PlaySidFp(const std::wstring& path, const std::atomic_bool& cancel,
               WaveOutSink& audio, std::wstring& error, std::atomic<uint64_t>& totalFrames,
               unsigned subSong=0);
