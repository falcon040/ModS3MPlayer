#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;
struct MikModTrackInfo {
    std::wstring title, format;
    unsigned channels=0;
    std::vector<std::wstring> metadata;
};
bool ReadMikModInfoMemory(const std::vector<uint8_t>&,const std::wstring&,MikModTrackInfo&);
bool ReadMikModInfo(const std::wstring&,MikModTrackInfo&);
bool PlayMikModMemory(const std::vector<uint8_t>&,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
bool PlayMikMod(const std::wstring&,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
