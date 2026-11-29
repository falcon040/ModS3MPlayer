#pragma once
#include <cstdint>
#include <string>
#include <vector>

// TFMX tunes may be an mdat/smpl pair, or a standalone module recognized
// by libtfmxaudiodecoder. LHA archives can contain both kinds of entries.
// When smpl is empty, mdat holds the complete standalone module bytes.
struct TfmxTune {
    std::vector<uint8_t> mdat;
    std::vector<uint8_t> smpl;
    std::wstring name;
    std::vector<std::wstring> information;
    std::vector<unsigned> subtunes; // TFMX song-table slots, zero-based
};

bool ListTfmxTunes(const std::wstring& path, std::vector<TfmxTune>& tunes,
                   std::wstring& error, bool includeContents = true);
