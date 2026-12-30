#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

class WaveOutSink;

// SID clock selection. Auto uses the file metadata; unknown clock defaults to
// PAL in the legacy emulator. A manual selection overrides the clock.
enum class SidClockMode { Auto = 0, PAL = 1, NTSC = 2 };
enum class SidBackend { Sidplay, ReSID, FastSID, Frodo };

// Validated subtune range from the SAME loader used by PlaySid (includes
// PSID-v1/v2 and legacy .dat + .sid/.inf pairs). Numbers are 1-based.
struct SidSubsongInfo {
    uint16_t count = 0;
    uint16_t startSong = 0;
    bool ntsc = false; // effective clock in Auto mode
    unsigned frodoModel = 0; // effective MOS model (6581/8580), 0 if not loaded
};
bool ReadSidSubsongInfo(const std::wstring& path, SidSubsongInfo& out);

// Playback for legacy PlaySID PSID v1/v2 and SIDPLAY DAT tunes. This core is not thread safe;
// the player calls it only from the one active playback worker.
bool PlaySid(const std::wstring& path, const std::atomic_bool& cancel,
             WaveOutSink& audio, std::wstring& error,
             std::atomic<uint64_t>& totalFrames, SidClockMode clockMode,
             uint16_t subSong = 0, SidBackend backend = SidBackend::Sidplay); // 0 = song's declared start subtune

// Returns CP1252/Latin-1-style metadata for a supported SID/DAT file;
// empty string means unknown title or invalid format.
std::string ReadSidSongTitle(const std::wstring& path);

// Compact metadata lines for the existing glass popup. Supported PSID v1/v2
// and legacy SIDPLAY DAT pairs share the exact same tune loader as playback.
// Unknown/empty fields are omitted; no guessed PAL/NTSC metadata is shown.
std::vector<std::wstring> ReadSidMetadataLines(const std::wstring& path);

// PSID v1/v2 and optionally paired SIDPLAY DAT+SID/INF extracted into RAM.
bool ReadSidSubsongInfoMemory(const std::vector<uint8_t>& bytes, SidSubsongInfo& out,
                              const std::vector<uint8_t>* companion = nullptr);
std::string ReadSidSongTitleMemory(const std::vector<uint8_t>& bytes,
                                  const std::vector<uint8_t>* companion = nullptr);
std::vector<std::wstring> ReadSidMetadataLinesMemory(const std::vector<uint8_t>& bytes,
                                                      const std::vector<uint8_t>* companion = nullptr);
bool PlaySidMemory(const std::vector<uint8_t>& bytes, const std::atomic_bool& cancel,
                   WaveOutSink& audio, std::wstring& error,
                   std::atomic<uint64_t>& totalFrames, SidClockMode clockMode,
                   uint16_t subSong = 0,
                   const std::vector<uint8_t>* companion = nullptr,
                   SidBackend backend = SidBackend::Sidplay);
