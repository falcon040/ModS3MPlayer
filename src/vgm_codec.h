#pragma once
#include "gme_codec.h"
// Shared track-info structure; no dependency on GME playback implementation.
bool ReadVgmInfoMemory(const std::vector<uint8_t>&,const std::wstring&,GmeTrackInfo&);
bool ReadVgmInfo(const std::wstring&,GmeTrackInfo&);
bool PlayVgmMemory(const std::vector<uint8_t>&,const std::wstring&,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
bool PlayVgm(const std::wstring&,const std::atomic_bool&,WaveOutSink&,std::wstring&,std::atomic<uint64_t>&);
