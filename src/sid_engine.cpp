#include "sid_engine.h"
#include "resid_backend.h"
#include "fastsid_backend.h"
#include "frodo_backend.h"
#include "audio_waveout.h"
#include "sid_oversampling.h"
#include "sid_memory_compat.h"
#include "configurable_downsampler.h"

// The original C64 CPU/SID emulation is from the supplied libsidplay-1.36.58.
// Its legacy POSIX device frontend is intentionally excluded from this build.
#include "sidtune.h"
#include "emucfg.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// Visualization hook inside the existing SID mixer (no extra emulation pass).
void SidScopeAttach(std::int16_t* out, unsigned frames) noexcept;
void SidScopeDetach() noexcept;

namespace {
constexpr uint32_t kSidDefaultDurationSec = 300; // fallback: 5:00
constexpr uint32_t kSidBlockFrames = 2048;  // WaveOutSink packet size in stereo frames
constexpr size_t kMaxSidFileBytes = 65536U + 2U + 0x7cU;

uint16_t BigEndian16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

bool ValidatePsid(const std::vector<uint8_t>& file, std::wstring& error) {
    // The supplied legacy decoder supports PSID version 1/2, but not modern
    // RSID or PSID version 3/4 (multiple SID chips).
    if (file.size() < 0x76 || file.size() > kMaxSidFileBytes ||
        std::memcmp(file.data(), "PSID", 4) != 0) {
        error = L"Nur PSID-V1/V2-Dateien werden von diesem SID-Decoder unterstützt.";
        return false;
    }
    const uint16_t version = BigEndian16(file.data() + 4);
    const uint16_t dataOffset = BigEndian16(file.data() + 6);
    const uint16_t loadAddr = BigEndian16(file.data() + 8);
    const uint16_t songCount = BigEndian16(file.data() + 14);
    const uint16_t defaultSong = BigEndian16(file.data() + 16);
    const uint32_t minimumOffset = version == 1 ? 0x76U : 0x7cU;
    if ((version != 1 && version != 2) || dataOffset < minimumOffset ||
        dataOffset >= file.size() || songCount == 0 || songCount > 256 ||
        defaultSong == 0 || defaultSong > songCount) {
        error = L"Ungültiger oder nicht unterstützter PSID-Header.";
        return false;
    }
    const size_t extraLoad = loadAddr == 0 ? 2 : 0;
    if (file.size() - dataOffset <= extraLoad ||
        file.size() - dataOffset - extraLoad > 65536U) {
        error = L"Ungültige SID-Datenlänge oder C64-Ladeadresse.";
        return false;
    }
    return true;
}
// File format is determined from its contents rather than its suffix.
// A DAT may contain a complete PSID tune or be the raw half of a legacy
// SIDPLAY two-file tune with a sibling .sid/.inf description.
bool ReadSmallFile(const std::filesystem::path& file, size_t maxBytes,
                   std::vector<uint8_t>& bytes) {
    std::ifstream stream(file, std::ios::binary | std::ios::ate);
    if (!stream) return false;
    const std::streamoff length = stream.tellg();
    if (length <= 0 || static_cast<uint64_t>(length) > maxBytes) return false;
    stream.seekg(0);
    bytes.resize(static_cast<size_t>(length));
    return static_cast<bool>(stream.read(reinterpret_cast<char*>(bytes.data()),
                                         static_cast<std::streamsize>(length)));
}

bool IsAsciiSidInfo(const std::vector<uint8_t>& bytes) {
    static constexpr char signature[] = "SIDPLAY INFOFILE";
    if (bytes.size() < sizeof(signature) - 1 ||
        std::memcmp(bytes.data(), signature, sizeof(signature) - 1) != 0)
        return false;
    // The old parser would accept a partial description. Require every
    // essential field before passing untrusted data into it.
    const std::string text(bytes.begin(), bytes.end());
    for (const char* field : {"ADDRESS=", "SONGS=", "SPEED=", "NAME=",
                              "AUTHOR=", "COPYRIGHT="}) {
        if (text.find(field) == std::string::npos) return false;
    }
    return true;
}

bool IsAmigaSidInfo(const std::vector<uint8_t>& bytes) {
    // Preliminary Amiga Workbench .info signature: magic E310, version 0001.
    return bytes.size() >= 92 && bytes[0] == 0xE3 && bytes[1] == 0x10 &&
           bytes[2] == 0 && bytes[3] == 1;
}

bool LoadSidTune(const std::wstring& path, sidTune& tune,
                 std::wstring& error) {
    const std::filesystem::path input(path);
    std::vector<uint8_t> bytes;
    if (!ReadSmallFile(input, kMaxSidFileBytes, bytes)) {
        error = L"SID-/DAT-Datei konnte nicht gelesen werden oder ist zu groß.";
        return false;
    }

    if (bytes.size() >= 4 && std::memcmp(bytes.data(), "PSID", 4) == 0) {
        if (!ValidatePsid(bytes, error)) return false;
        if (tune.load(bytes.data(), static_cast<udword>(bytes.size()))) return true;
        error = L"SID-/DAT-Musikdaten sind ungültig.";
        return false;
    }

    // Only DAT files are eligible for the legacy two-file form.  Other
    // extensions and unrelated DAT content must not be interpreted as audio.
    std::wstring extension = input.extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(static_cast<wint_t>(ch))); });
    if (extension != L".dat") {
        error = L"Nur PSID-v1/v2-Musikdaten werden unterstützt.";
        return false;
    }

    for (const wchar_t* ext : {L".sid", L".SID", L".inf", L".INF",
                               L".info", L".INFO"}) {
        std::filesystem::path companion = input;
        companion.replace_extension(ext);
        if (companion == input) continue;
        std::vector<uint8_t> description;
        if (!ReadSmallFile(companion, 64U * 1024U, description)) continue;
        const bool ascii = IsAsciiSidInfo(description);
        if (!ascii && !IsAmigaSidInfo(description)) continue;
        // Append the terminator needed by the legacy ASCII line parser.
        const size_t length = description.size();
        description.push_back(0);
        if (tune.loadPaired(bytes.data(), static_cast<udword>(bytes.size()),
                            description.data(), static_cast<udword>(length), ascii))
            return true;
    }
    error = L"DAT ist keine PSID-Datei und hat keine gültige SIDPLAY-Beschreibung (.sid/.inf).";
    return false;
}

// SIDPLAY/PSID text is single-byte, traditionally Latin-1 or Windows-1252.
// Decode it without relying on the user's Windows ANSI code page, preserving
// umlauts in the pop-up even when the process locale is different.
std::wstring SidText(const char* str) {
    if (!str) return {};
    static constexpr wchar_t cp1252Extra[32] = {
        0x20ac, 0x0081, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,
        0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008d, 0x017d, 0x008f,
        0x0090, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
        0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x009d, 0x017e, 0x0178
    };
    std::wstring value;
    for (size_t i = 0; i < 80 && str[i] != '\0'; ++i) {
        const unsigned char byte = static_cast<unsigned char>(str[i]);
        wchar_t ch = byte >= 0x80 && byte <= 0x9f
            ? cp1252Extra[byte - 0x80] : static_cast<wchar_t>(byte);
        if (ch < 32 || (ch >= 127 && ch <= 159)) ch = L' ';
        value.push_back(ch);
    }
    const size_t start = value.find_first_not_of(L' ');
    if (start == std::wstring::npos) return {};
    const size_t last = value.find_last_not_of(L' ');
    return value.substr(start, last - start + 1);
}

bool LoadSidMemory(const std::vector<uint8_t>& bytes, sidTune& tune,
                   std::wstring& error, const std::vector<uint8_t>* companion) {
    if (bytes.size() >= 4 && std::memcmp(bytes.data(), "PSID", 4) == 0) {
        if (!ValidatePsid(bytes, error)) return false;
        if (tune.load(bytes.data(), static_cast<udword>(bytes.size()))) return true;
        error = L"SID-/DAT-Musikdaten sind ungültig.";
        return false;
    }
    // Legacy SIDPLAY DAT + SID/INF companions can live in the same ZIP.
    // The old parser needs a trailing NUL for an ASCII description.
    if (companion && !companion->empty() && bytes.size() <= kMaxSidFileBytes) {
        const bool ascii = IsAsciiSidInfo(*companion);
        if (ascii || IsAmigaSidInfo(*companion)) {
            auto description = *companion;
            description.push_back(0);
            if (tune.loadPaired(bytes.data(), static_cast<udword>(bytes.size()),
                                description.data(),
                                static_cast<udword>(companion->size()), ascii)) return true;
        }
    }
    error = L"ZIP-SID benötigt PSID v1/v2 oder eine passende DAT-/SIDPLAY-Beschreibung.";
    return false;
}


// Match the existing Frodo playback policy, including unknown/ANY metadata.
unsigned FrodoModel(const sidTuneInfo& info) noexcept {
    return info.sidModel == SIDTUNE_SIDMODEL_8580 ? 8580u : 6581u;
}

std::vector<std::wstring> SidMetadataFromTune(sidTune& tune) {
    sidTuneInfo info{};
    if (!tune || !tune.getInfo(info)) return {};
    std::vector<std::wstring> lines;
    const auto addText = [&](const wchar_t* label, const char* data) {
        std::wstring value = SidText(data);
        if (!value.empty()) lines.push_back(std::wstring(label) + value);
    };
    addText(L"Titel: ", info.nameString);
    addText(L"Komponist: ", info.authorString);
    addText(L"Copyright: ", info.copyrightString);
    if (info.songs > 0) {
        lines.push_back(L"Subtunes: " + std::to_wstring(info.songs));
        if (info.songs > 1 && info.startSong >= 1 && info.startSong <= info.songs)
            lines.push_back(L"Start-Subtune: " + std::to_wstring(info.startSong));
    }
    switch (info.clock) {
        case SIDTUNE_CLOCK_PAL:  lines.push_back(L"Takt: PAL 50 Hz"); break;
        case SIDTUNE_CLOCK_NTSC: lines.push_back(L"Takt: NTSC 60 Hz"); break;
        case SIDTUNE_CLOCK_ANY:  lines.push_back(L"Takt: PAL / NTSC"); break;
        default: break;
    }
    switch (info.sidModel) {
        case SIDTUNE_SIDMODEL_6581: lines.push_back(L"SID-Chip: 6581"); break;
        case SIDTUNE_SIDMODEL_8580: lines.push_back(L"SID-Chip: 8580"); break;
        case SIDTUNE_SIDMODEL_ANY:  lines.push_back(L"SID-Chip: 6581 / 8580"); break;
        default: break;
    }
    return lines;
}
}  // namespace

bool ReadSidSubsongInfo(const std::wstring& path, SidSubsongInfo& out) {
    out = {};
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    std::wstring error;
    if (!LoadSidTune(path, tune, error)) return false;
    sidTuneInfo info{};
    if (!tune || !tune.getInfo(info) || info.songs < 1 || info.songs > 256 ||
        info.startSong < 1 || info.startSong > info.songs) return false;
    out.count = static_cast<uint16_t>(info.songs);
    out.startSong = static_cast<uint16_t>(info.startSong);
    out.frodoModel = FrodoModel(info);
    out.ntsc = info.clock == SIDTUNE_CLOCK_NTSC;
    return true;
}

std::string ReadSidSongTitle(const std::wstring& path) {
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    std::wstring ignored;
    if (!LoadSidTune(path, tune, ignored)) return {};
    sidTuneInfo info{};
    if (!tune.getInfo(info) || !info.nameString) return {};
    // Historical SIDPLAY metadata uses short single-byte strings.
    return std::string(info.nameString).substr(0, 80);
}


std::vector<std::wstring> ReadSidMetadataLines(const std::wstring& path) {
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    std::wstring error;
    if (!LoadSidTune(path, tune, error)) return {};
    return SidMetadataFromTune(tune);
}

namespace {
bool PlaySidLoaded(sidTune& tune, const std::atomic_bool& cancel,
                   WaveOutSink& audio, std::wstring& error,
                   std::atomic<uint64_t>& totalFrames,
                   SidClockMode clockMode, uint16_t subSong, SidBackend backend) {
    sidTuneInfo info{};
    if (!tune || !tune.getInfo(info)) {
        error = L"SID-Header oder C64-Musikdaten ungültig.";
        return false;
    }
    // Select exactly the UI-requested 1-based subtune, or the file's default.
    // Do not rely on the legacy library silently clamping out-of-range values.
    const uint16_t chosenSong = subSong == 0
        ? static_cast<uint16_t>(info.startSong) : subSong;
    if (info.songs < 1 || chosenSong < 1 || chosenSong > info.songs) {
        error = L"SID-Subsong-Nummer ist außerhalb des gültigen Bereichs.";
        return false;
    }
    emuEngine emulator;
    if (!emulator) { error = L"SID-Emulator konnte nicht initialisiert werden."; return false; }
    emuConfig config{};
    emulator.getConfig(config);
    // SID/DAT: synthesize at the selected 2x/4x/8x internal rate.
    const AudioSettings settings = audio.Settings();
    config.frequency = settings.MixerRate();
    config.bitsPerSample = SIDEMU_16BIT;
    config.sampleFormat = SIDEMU_SIGNED_PCM;
    config.channels = SIDEMU_STEREO;
    config.volumeControl = SIDEMU_FULLPANNING;
    // sidEmuInitializeSong honors PSID clock flags when not forced.
    // Forcing PAL/NTSC sets the C64 clock AND the VBI replay rate. CIA-timed
    // tunes keep their own timer-driven replay rate (legacy emulation).
    config.forceSongSpeed = (clockMode != SidClockMode::Auto);
    if (clockMode == SidClockMode::PAL) config.clockSpeed = SIDTUNE_CLOCK_PAL;
    else if (clockMode == SidClockMode::NTSC) config.clockSpeed = SIDTUNE_CLOCK_NTSC;
    std::unique_ptr<ResidPlayback> resid;
    std::unique_ptr<FastSidPlayback> fastsid;
    std::unique_ptr<FrodoPlayback> frodo;
    const bool nativeFloat = backend == SidBackend::ReSID || backend == SidBackend::Frodo;
    if (backend == SidBackend::ReSID) {
        // No legacy amplification scan: reSID uses its own chip gain.
        // PlaySID software samples are decoded during playback.
        config.digiPlayerScans = 0;
        resid = std::make_unique<ResidPlayback>(info.sidModel == SIDTUNE_SIDMODEL_8580);
    }
    if (backend == SidBackend::FastSID) {
        config.digiPlayerScans = 0;
        fastsid = std::make_unique<FastSidPlayback>(info.sidModel == SIDTUNE_SIDMODEL_8580);
    }
    if (backend == SidBackend::Frodo) {
        config.digiPlayerScans = 0;
        frodo = std::make_unique<FrodoPlayback>(FrodoModel(info) == 8580u, &cancel);
    }
    if (!emulator.setConfig(config) ||
        !sidEmuInitializeSong(emulator, tune, chosenSong)) {
        if (cancel.load()) return false;
        error = frodo && frodo->Failed()
            ? L"Frodo: SID-INIT fehlgeschlagen (Schutzgrenze)."
            : L"SID-Song konnte nicht initialisiert werden.";
        return false;
    }
    if (cancel.load()) return false;
    if (frodo && frodo->Failed()) { error=L"Frodo: SID-INIT fehlgeschlagen (Schutzgrenze)."; return false; }

    // No EOF is encoded in PSID/DAT. The legacy SID library reserves a song
    // length field, but it is normally zero. Honor a positive value if provided,
    // otherwise play for five minutes before Playlist / Loop-One takes over.
    // Re-read info after initialization, when the selected subtune is known.
    sidTuneInfo playingInfo{};
    const uint32_t durationSeconds = tune.getInfo(playingInfo) &&
        playingInfo.lengthInSeconds > 0 ?
        static_cast<uint32_t>(playingInfo.lengthInSeconds) : kSidDefaultDurationSec;
    const uint64_t lengthFrames = uint64_t{durationSeconds} * settings.sampleRate;
    totalFrames.store(lengthFrames, std::memory_order_release);
    if (!audio.Open(error)) return false;

    ConfigurableDownsampler downsampler(settings, backend != SidBackend::Sidplay);
    if (settings.resampler && backend != SidBackend::Sidplay) downsampler.SetOutputFade(settings.sampleRate/50U,0,true);
    std::array<int16_t, kSidBlockFrames * 8 * 2> oversampled{};
    std::array<float, kSidBlockFrames * 2> stereo{};
    std::vector<float> precise(nativeFloat?kSidBlockFrames*8*2:0);
    std::array<int16_t, kSidBlockFrames * 4> wave{};
    std::vector<int16_t> highScopes(kSidBlockFrames * 8 * 4);
    uint64_t framesDone = 0;
    bool good = true;
    while (!cancel.load() && framesDone < lengthFrames) {
        const unsigned frames = static_cast<unsigned>(
            std::min<uint64_t>(kSidBlockFrames, lengthFrames - framesDone));
        const unsigned highFrames = frames * settings.oversampling;
        SidScopeAttach(highScopes.data(), highFrames);
        if(nativeFloat)gResidFloatCapture={oversampled.data(),precise.data(),highFrames*2};
        struct ClearCapture { ~ClearCapture(){gResidFloatCapture={};} } clearCapture;
        if (framesDone == 0) {
            const auto compatibility = FillFirstSidBlockWithCompatibility(
                emulator, tune, config, chosenSong, oversampled.data(), highFrames);
            if (compatibility == SidMemoryModeResult::RestoreFailed) {
                error = L"SID-Emulator konnte den ursprünglichen Speichermodus nicht wiederherstellen.";
                good = false;
                SidScopeDetach();
                break;
            }
        } else {
            sidEmuFillBuffer(emulator, tune, oversampled.data(),
                             highFrames * 2U * sizeof(int16_t));
        }
        SidScopeDetach();
        if (cancel.load()) { good = false; break; }
        if (frodo && frodo->Failed()) { error=L"Frodo: SID-PLAY fehlgeschlagen (Schutzgrenze)."; return false; }
        // Stateful FIR low-pass + selectable integer decimation. Keep the sample count exactly
        // synchronized with the existing 44.1-kHz duration and waveOut clock.
        gResidFloatCapture={};
        const auto written=nativeFloat?downsampler.Process(precise.data(),highFrames,stereo.data()):downsampler.Process(oversampled.data(),highFrames,stereo.data());
        if (written != frames) {
            error = L"SID-Oversampling: unerwartete PCM-Blocklänge.";
            good = false;
            break;
        }
        // The reSID analogue filters/DACs can produce a startup transient.
        // Fade the first 20 ms of the FINAL PCM, not the chip registers or
        // FIR input: no pre-roll, skipped samples, extra latency or change
        // to the ongoing emulation. Use the same gain for mid and side to
        // preserve the mono reference and stereo balance.
        if (backend != SidBackend::Sidplay && !settings.resampler) {
            const uint64_t fadeFrames = settings.sampleRate / 50U;
            for (unsigned i = 0; i < frames && framesDone + i < fadeFrames; ++i) {
                const double t = double(framesDone + i) / double(fadeFrames - 1);
                const double gain = t * t * (3.0 - 2.0 * t); // smoothstep
                stereo[2U * i] *= static_cast<float>(gain);
                stereo[2U * i + 1] *= static_cast<float>(gain);
            }
        }
        // The mixer captured three individual SID oscillator outputs at
        // the true high-rate clock. Box-decimate them for visualization only.
        // The 4th lane is deliberately silent for the 3-voice 6581/8580.
        for (unsigned i = 0; i < frames; ++i) {
            for (unsigned ch = 0; ch < 3; ++ch) {
                int32_t sum = 0;
                for (unsigned k = 0; k < settings.oversampling; ++k)
                    sum += highScopes[(i * settings.oversampling + k) * 4 + ch];
                wave[4U * i + ch] = static_cast<int16_t>(
                    sum / static_cast<int32_t>(settings.oversampling));
            }
            wave[4U * i + 3] = 0;
        }
        audio.WriteChannelSamples(wave.data(), frames, 3);
        if (!audio.WriteFloat(stereo.data(), frames)) {
            good = false;
            break;
        }
        framesDone += frames;
    }
    if (!cancel.load() && good) good = audio.Drain();
    if (!cancel.load() && !good) {
        error = audio.LastError();
        if (error.empty()) error = L"SID-Audioausgabe wurde unterbrochen.";
    }
    // Audio device stays open; the shared pump continues with idle PCM.
    return good && !cancel.load();
}

} // namespace

bool PlaySid(const std::wstring& path, const std::atomic_bool& cancel,
             WaveOutSink& audio, std::wstring& error,
             std::atomic<uint64_t>& totalFrames, SidClockMode clockMode,
             uint16_t subSong, SidBackend backend) {
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    if (!LoadSidTune(path, tune, error) || cancel.load()) return false;
    return PlaySidLoaded(tune, cancel, audio, error, totalFrames, clockMode, subSong, backend);
}

bool ReadSidSubsongInfoMemory(const std::vector<uint8_t>& bytes,
                              SidSubsongInfo& out,
                              const std::vector<uint8_t>* companion) {
    out = {};
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    std::wstring error;
    if (!LoadSidMemory(bytes, tune, error, companion)) return false;
    sidTuneInfo info{};
    if (!tune || !tune.getInfo(info) || info.songs < 1 || info.songs > 256 ||
        info.startSong < 1 || info.startSong > info.songs) return false;
    out.count = static_cast<uint16_t>(info.songs);
    out.startSong = static_cast<uint16_t>(info.startSong);
    out.frodoModel = FrodoModel(info);
    out.ntsc = info.clock == SIDTUNE_CLOCK_NTSC;
    return true;
}

std::string ReadSidSongTitleMemory(const std::vector<uint8_t>& bytes,
                                  const std::vector<uint8_t>* companion) {
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    std::wstring error;
    if (!LoadSidMemory(bytes, tune, error, companion)) return {};
    sidTuneInfo info{};
    return tune.getInfo(info) && info.nameString
        ? std::string(info.nameString).substr(0, 80) : std::string{};
}

std::vector<std::wstring> ReadSidMetadataLinesMemory(const std::vector<uint8_t>& bytes,
                                                      const std::vector<uint8_t>* companion) {
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    std::wstring error;
    return LoadSidMemory(bytes, tune, error, companion)
        ? SidMetadataFromTune(tune) : std::vector<std::wstring>{};
}

bool PlaySidMemory(const std::vector<uint8_t>& bytes, const std::atomic_bool& cancel,
                   WaveOutSink& audio, std::wstring& error,
                   std::atomic<uint64_t>& totalFrames, SidClockMode clockMode,
                   uint16_t subSong,
                   const std::vector<uint8_t>* companion, SidBackend backend) {
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    if (!LoadSidMemory(bytes, tune, error, companion) || cancel.load()) return false;
    return PlaySidLoaded(tune, cancel, audio, error, totalFrames, clockMode, subSong, backend);
}
