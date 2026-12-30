#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;
struct GmeTrackInfo {
    std::wstring title, format, system, soundChips;
    unsigned songs=0, voices=0;
    std::vector<unsigned> lengths;
    std::vector<std::wstring> metadata;
};
bool ReadGmeInfoMemory(const std::vector<uint8_t>&,const std::wstring&,GmeTrackInfo&);
bool ReadGmeInfo(const std::wstring&,GmeTrackInfo&);
bool PlayGmeMemory(const std::vector<uint8_t>&,const std::wstring&,unsigned,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
bool PlayGme(const std::wstring&,unsigned,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
