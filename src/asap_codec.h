#pragma once
#include "gme_codec.h"
struct AsapSamples { std::vector<uint8_t> d15,d8; };
struct AsapTrackInfo : GmeTrackInfo { unsigned defaultSong=1; };
bool ReadAsapInfoMemory(const std::vector<uint8_t>&,const std::wstring&,AsapTrackInfo&,const AsapSamples* = nullptr);
bool ReadAsapInfo(const std::wstring&,AsapTrackInfo&);
bool PlayAsapMemory(const std::vector<uint8_t>&,const std::wstring&,unsigned,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&,const AsapSamples* = nullptr);
bool PlayAsap(const std::wstring&,unsigned,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
