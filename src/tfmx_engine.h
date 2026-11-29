#pragma once
#include "tfmx_archive.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
class WaveOutSink;
struct AmigaTuneInfo;
// Internal synthetic playlist entries identify a tune within a .lha archive.
std::wstring TfmxTrackPath(const std::wstring& archive, size_t index);
bool TfmxSplitPath(const std::wstring& encoded, std::wstring& archive,size_t& index);
bool TfmxIsTrack(const std::wstring& path);
std::wstring TfmxTitle(const std::wstring& track);
// Full metadata for the currently selected archived TFMX tune.
// In particular, this reports the decoder's actual voice count.
bool ReadTfmxTrackInfo(const std::wstring& track, AmigaTuneInfo& info);
std::vector<std::wstring> TfmxMetadata(const std::wstring& track);
unsigned TfmxSubtuneCount(const std::wstring& track);
bool TfmxExpand(const std::wstring& source, std::vector<std::wstring>& result);
bool PlayTfmx(const std::wstring& track,unsigned subtuneIndex,
              const std::atomic_bool& cancel,WaveOutSink& audio,
              std::wstring& error,std::atomic<uint64_t>& totalFrames);
