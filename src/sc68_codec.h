#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;
struct Sc68TrackInfo {
    std::wstring title, author, format, replay;
    unsigned songs=0, defaultSong=1;
    std::vector<int> tracks; // logical UI subsong -> physical SC68 track (Amiga omitted)
    std::vector<double> durations;
    std::vector<std::wstring> systems, soundChips, replayers;
    double Duration(unsigned sub) const {return sub && sub<=durations.size()?durations[sub-1]:0;}
    std::vector<std::wstring> Metadata() const;
};
bool ReadSc68InfoMemory(const std::vector<uint8_t>&,Sc68TrackInfo&);
bool ReadSc68Info(const std::wstring&,Sc68TrackInfo&);
bool PlaySc68Memory(const std::vector<uint8_t>&,unsigned,std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
bool PlaySc68(const std::wstring&,unsigned,std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
