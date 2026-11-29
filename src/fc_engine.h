#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

class WaveOutSink;

// All formats recognized by libtfmxaudiodecoder-1.0.17 are supported.
// Format detection uses the decoder on actual file bytes, never its suffix.
struct AmigaTuneInfo {
    unsigned songs = 0; // For legacy SMOD modules, zero from decoder means one.
    unsigned voices = 0; // Actual emulated Amiga voices, not stereo output channels.
    std::wstring format, title, artist, game;
    uint32_t durationMs = 0;
};

// Fast, shallow content detection for bulk playlist scanning. The decoder
// verifies a candidate fully when it is selected for playback.
bool IsAmigaTrack(const std::wstring& path);
// Read metadata and subtune count together with one full decoder init.
bool ReadAmigaTrackInfo(const std::wstring& path, AmigaTuneInfo& info);
unsigned AmigaSubtunes(const std::wstring& path);
std::wstring AmigaTitle(const std::wstring& path);
std::vector<std::wstring> AmigaMetadata(const std::wstring& path);
std::vector<std::wstring> AmigaMetadataFromInfo(const AmigaTuneInfo& info);
bool PlayAmigaTrack(const std::wstring& path, unsigned subtuneIndex,
                    const std::atomic_bool& cancel, WaveOutSink& audio,
                    std::wstring& error, std::atomic<uint64_t>& totalFrames);

// Classic LHA archives contain separate mdat.* / smpl.* files. This method
// constructs the documented TFMXPAK wrapper in RAM (no temporary files).
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>& mdat,
                                 const std::vector<uint8_t>& smpl);
bool ProbeAmigaMemory(const std::vector<uint8_t>& bytes,
                      AmigaTuneInfo& info);
bool PlayAmigaMemory(const std::vector<uint8_t>& bytes,
                     unsigned subtuneIndex, const std::atomic_bool& cancel,
                     WaveOutSink& audio, std::wstring& error,
                     std::atomic<uint64_t>& totalFrames);

// Silent duration probe for the selected zero-based Amiga subtune.
// A disk path is optional, for decoders needing external samples.
uint32_t ProbeAmigaDurationMs(const std::vector<uint8_t>& bytes,
                             unsigned subtuneIndex, const std::atomic_bool& cancel,
                             const std::wstring& diskPath = {});
