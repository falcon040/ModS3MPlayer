#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;
struct AtariTrackInfo {
    std::wstring title, author, format, year, ripper, converter;
    unsigned songs=1, defaultSong=1, clock=0, tickRate=0;
    std::vector<double> durations;
    double Duration(unsigned sub) const { return sub>0 && sub<=durations.size()?durations[sub-1]:0; }
    std::vector<std::wstring> Metadata() const;
};
bool ReadAtariInfoMemory(const std::vector<uint8_t>& bytes,bool ym,AtariTrackInfo& info);
bool ReadAtariInfo(const std::wstring& path,bool ym,AtariTrackInfo& info);
bool PlayAtariMemory(const std::vector<uint8_t>& bytes,bool ym,unsigned sub,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total);
bool PlayAtari(const std::wstring& path,bool ym,unsigned sub,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& total);
