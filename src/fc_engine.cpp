#include "fc_engine.h"
#include "audio_waveout.h"
#include "amiga_oversampling.h"
#include "../fc/tfmxaudiodecoder.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;
constexpr size_t kMaxFileBytes = 32 * 1024 * 1024;
constexpr size_t kMaxPackedBytes = 64 * 1024 * 1024;
struct DecoderDeleter { void operator()(void* p) const { if (p) tfmxdec_delete(p); } };
using DecoderHandle = std::unique_ptr<void, DecoderDeleter>;

std::wstring WideInfo(const char* s) {
    if (!s || !*s) return {};
    size_t len = 0;
    while (len < 2048 && s[len]) ++len;
    if (len == 0 || len == 2048) return {};
    // Metadata in the library can also be UTF-8 (e.g. TFMX-MOD containers).
    int codepage = CP_UTF8;
    int count = MultiByteToWideChar(codepage, MB_ERR_INVALID_CHARS, s,
                                    static_cast<int>(len), nullptr, 0);
    if (count == 0) {
        codepage = 1252;
        count = MultiByteToWideChar(codepage, 0, s, static_cast<int>(len), nullptr, 0);
    }
    if (count <= 0) return {};
    std::wstring text(static_cast<size_t>(count), L' ');
    if (!MultiByteToWideChar(codepage, codepage == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0,
                             s, static_cast<int>(len), text.data(), count)) return {};
    for (wchar_t& c : text) if (c < 32 || c == 127) c = L' ';
    return text;
}

bool ReadMusic(const std::wstring& path, std::vector<uint8_t>& data) {
    std::ifstream f(fs::path(path), std::ios::binary | std::ios::ate);
    if (!f) return false;
    const std::streamoff size = f.tellg();
    if (size < 16 || size > static_cast<std::streamoff>(kMaxFileBytes)) return false;
    data.resize(static_cast<size_t>(size));
    f.seekg(0);
    return static_cast<bool>(f.read(reinterpret_cast<char*>(data.data()), size));
}

std::string DecoderPath(const std::wstring& path) {
    // libtfmxaudiodecoder uses fopen/ifstream with narrow filenames for optional
    // external sample files. Use the active Windows code page for those paths.
    const int n = WideCharToMultiByte(CP_ACP, 0, path.c_str(), -1,
                                     nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string ansi(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_ACP, 0, path.c_str(), -1,
                        ansi.data(), n, nullptr, nullptr);
    ansi.pop_back();
    return ansi;
}

bool InitMemory(const std::vector<uint8_t>& data, DecoderHandle& dec,
                unsigned subtune, const std::wstring& path = {}) {
    if (data.size() < 16 || data.size() > kMaxPackedBytes ||
        data.size() > std::numeric_limits<uint32_t>::max()) return false;
    dec.reset(tfmxdec_new());
    if (!dec) return false;
    if (!path.empty()) {
        const std::string narrow = DecoderPath(path);
        if (!narrow.empty()) tfmxdec_set_path(dec.get(), narrow.c_str());
    }
    // The library's own decoder chain examines actual bytes: Huelsbeck TFMX,
    // Hippel's FC/SMOD/FC14/TFMX/COSO/MCMD and Dynamic Synthesizer.
    if (!tfmxdec_init(dec.get(), const_cast<uint8_t*>(data.data()),
                      static_cast<uint32_t>(data.size()), 0)) {
        dec.reset();
        return false;
    }
    const unsigned count = static_cast<unsigned>(std::max(1, tfmxdec_songs(dec.get())));
    if (subtune >= count) { dec.reset(); return false; }
    if (subtune && !tfmxdec_reinit(dec.get(), static_cast<int>(subtune))) {
        dec.reset(); return false;
    }
    return true;
}

void ReadInfo(const DecoderHandle& dec, AmigaTuneInfo& info) {
    info.songs = static_cast<unsigned>(std::max(1, tfmxdec_songs(dec.get())));
    info.voices = static_cast<unsigned>(std::max(0, tfmxdec_voices(dec.get())));
    info.format = WideInfo(tfmxdec_format_name(dec.get()));
    info.title = WideInfo(tfmxdec_get_title(dec.get()));
    info.artist = WideInfo(tfmxdec_get_artist(dec.get()));
    info.game = WideInfo(tfmxdec_get_game(dec.get()));
    info.durationMs = tfmxdec_duration(dec.get());
}

bool PlayLoaded(DecoderHandle& dec, const std::atomic_bool& cancel,
                WaveOutSink& audio, std::wstring& error,
                std::atomic<uint64_t>& totalFrames) {
    if (cancel.load()) return false;
    // Real selectable oversampling: Paula synthesizes 2, 4 or 8 distinct
    // PCM samples per output sample, rather than interpolating low-rate audio.
    // The decoder's song sequencer keeps its musical tempo when the mixer
    // frequency changes. Every Amiga format uses this one playback path.
    const AudioSettings settings = audio.Settings();
    tfmxdec_mixer_init(dec.get(), settings.MixerRate(), 16, 2, 0, 75);
    tfmxdec_set_loop_mode(dec.get(), 0);
    const uint32_t ms = tfmxdec_duration(dec.get());
    const uint64_t outputRate = settings.sampleRate;
    const uint64_t maxFrames = ms
        ? std::clamp((static_cast<uint64_t>(ms) * outputRate + 999) / 1000,
                     outputRate, outputRate * 60 * 45)
        : outputRate * 300;
    // GUI clock counts OUTPUT frames, not high-rate mixer samples.
    totalFrames.store(maxFrames, std::memory_order_release);
    if (!audio.Open(error)) return false;

    constexpr unsigned kOutputBlockFrames = 1024;
    constexpr unsigned kInputBlockFrames = kOutputBlockFrames * 8; // maximum selectable factor
    // Native 16-bit interleaved input; normalized float stereo after FIR.
    // Keep the resampler across ALL blocks so FIR history is continuous.
    std::array<int16_t, kInputBlockFrames * 2> highRateStereo{};
    std::array<float, kOutputBlockFrames * 2> stereo{};
    std::array<int16_t, kOutputBlockFrames * 4> waveChannels{};
    std::array<int16_t, kInputBlockFrames * 4> highScopes{};
    const unsigned actualVoices = std::max(1, tfmxdec_voices(dec.get()));
    Amiga4xDownsampler downsampler(settings);
    uint64_t produced = 0;
    bool ok = true;
    while (!cancel.load() && produced < maxFrames) {
        if (tfmxdec_song_end(dec.get())) break;
        const unsigned count = static_cast<unsigned>(
            std::min<uint64_t>(kOutputBlockFrames, maxFrames - produced));
        const unsigned highFrames = count * settings.oversampling;
        highScopes.fill(0);
        tfmxdec_set_scope(dec.get(), highScopes.data(), highFrames);
        tfmxdec_buffer_fill(dec.get(), highRateStereo.data(), highFrames * 4);
        tfmxdec_set_scope(dec.get(), nullptr, 0);
        const size_t lowFrames = downsampler.Process(highRateStereo.data(), highFrames,
                                                     stereo.data());
        if (lowFrames != count) {
            error = L"Amiga-Oversampling: unerwartete PCM-Blocklaenge.";
            ok = false;
            break;
        }
        // Actual Paula voices captured alongside the stereo mixer, without
        // advancing any sample generator twice. Group voices in fours for
        // songs with more than four voices (e.g. the TFMX 7-voice mode).
        for (size_t i = 0; i < lowFrames; ++i)
            for (size_t ch = 0; ch < 4; ++ch) {
                int32_t sum = 0;
                for (unsigned k = 0; k < settings.oversampling; ++k)
                    sum += highScopes[(i * settings.oversampling + k) * 4 + ch];
                waveChannels[i * 4 + ch] = static_cast<int16_t>(
                    sum / static_cast<int32_t>(settings.oversampling));
            }
        audio.WriteChannelSamples(waveChannels.data(), static_cast<unsigned>(lowFrames),
                                  std::min(4u, actualVoices <= 4 ? actualVoices : (actualVoices + 3) / 4));
        if (!audio.WriteFloat(stereo.data(), static_cast<unsigned>(lowFrames))) {
            ok = false;
            break;
        }
        produced += lowFrames;
    }
    if (!cancel.load() && ok) {
        totalFrames.store(produced, std::memory_order_release);
        ok = audio.Drain();
    }
    if (!cancel.load() && !ok && error.empty()) error = audio.LastError();
    // Audio device stays open; the shared pump continues with idle PCM.
    return !cancel.load() && ok;
}

std::wstring DurationText(uint32_t ms) {
    const unsigned s = (ms + 500) / 1000;
    return std::to_wstring(s / 60) + L":" + (s % 60 < 10 ? L"0" : L"") +
           std::to_wstring(s % 60);
}
} // namespace

std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>& mdat,
                                 const std::vector<uint8_t>& smpl) {
    if (mdat.empty() || smpl.empty() ||
        mdat.size() + smpl.size() > kMaxPackedBytes - 64) return {};
    // libtfmxaudiodecoder's TFMXDecoder::isMerged() parses this exact header.
    const std::string header = "TFMXPAK " + std::to_string(mdat.size()) + " " +
                               std::to_string(smpl.size()) + " >>>";
    std::vector<uint8_t> data;
    data.reserve(header.size() + mdat.size() + smpl.size());
    data.insert(data.end(), header.begin(), header.end());
    data.insert(data.end(), mdat.begin(), mdat.end());
    data.insert(data.end(), smpl.begin(), smpl.end());
    return data;
}

bool ProbeAmigaMemory(const std::vector<uint8_t>& bytes, AmigaTuneInfo& info) {
    info = {};
    try {
        DecoderHandle dec;
        if (!InitMemory(bytes, dec, 0)) return false;
        ReadInfo(dec, info);
        return true;
    } catch (...) { return false; }
}

bool IsAmigaTrack(const std::wstring& path) {
    // A playlist scan should not run the decoder's full song-length dry-run.
    // tfmxdec_detect() only checks for supported Amiga format structures.
    // A positive match is checked again by the full decoder when selected.
    try {
        std::vector<uint8_t> data;
        if (!ReadMusic(path, data) || data.size() > std::numeric_limits<uint32_t>::max())
            return false;
        DecoderHandle dec(tfmxdec_new());
        return dec && tfmxdec_detect(dec.get(), data.data(),
                                     static_cast<uint32_t>(data.size())) != 0;
    } catch (...) { return false; }
}

bool ReadAmigaTrackInfo(const std::wstring& path, AmigaTuneInfo& info) {
    // One full initialization supplies both the subtune count and title.
    // Before this, the UI initialized the same tune independently for
    // IsAmigaTrack(), AmigaSubtunes(), AmigaTitle() and again on playback.
    info = {};
    try {
        std::vector<uint8_t> data;
        DecoderHandle dec;
        if (!ReadMusic(path, data) || !InitMemory(data, dec, 0, path)) return false;
        ReadInfo(dec, info);
        if (info.title.empty()) info.title = WideInfo(tfmxdec_get_name(dec.get()));
        return true;
    } catch (...) { return false; }
}

unsigned AmigaSubtunes(const std::wstring& path) {
    try {
        std::vector<uint8_t> data;
        DecoderHandle dec;
        if (!ReadMusic(path, data) || !InitMemory(data, dec, 0, path)) return 0;
        return static_cast<unsigned>(std::max(1, tfmxdec_songs(dec.get())));
    } catch (...) { return 0; }
}

std::wstring AmigaTitle(const std::wstring& path) {
    try {
        std::vector<uint8_t> data;
        DecoderHandle dec;
        if (ReadMusic(path, data) && InitMemory(data, dec, 0, path)) {
            std::wstring title = WideInfo(tfmxdec_get_title(dec.get()));
            if (!title.empty()) return title;
            title = WideInfo(tfmxdec_get_name(dec.get()));
            if (!title.empty()) return title;
        }
    } catch (...) {}
    return fs::path(path).stem().wstring();
}

std::vector<std::wstring> AmigaMetadataFromInfo(const AmigaTuneInfo& info) {
    // Display cached metadata: opening the info popup must not replay the
    // entire song merely to calculate its length a second time.
    std::vector<std::wstring> lines;
    if (!info.format.empty()) lines.push_back(info.format);
    if (!info.title.empty()) lines.push_back(info.title);
    if (!info.artist.empty()) lines.push_back(info.artist);
    if (!info.game.empty()) lines.push_back(info.game);
    lines.push_back(L"Subtunes: " + std::to_wstring(info.songs));
    if (info.durationMs) lines.push_back(L"Laufzeit: " + DurationText(info.durationMs));
    return lines;
}

std::vector<std::wstring> AmigaMetadata(const std::wstring& path) {
    AmigaTuneInfo info;
    return ReadAmigaTrackInfo(path, info) ? AmigaMetadataFromInfo(info)
                                          : std::vector<std::wstring>{};
}

bool PlayAmigaMemory(const std::vector<uint8_t>& bytes, unsigned subtuneIndex,
                     const std::atomic_bool& cancel, WaveOutSink& audio,
                     std::wstring& error, std::atomic<uint64_t>& totalFrames) {
    try {
        DecoderHandle dec;
        if (!InitMemory(bytes, dec, subtuneIndex)) {
            error = L"Amiga-Modul oder Subtune ungültig.";
            return false;
        }
        return PlayLoaded(dec, cancel, audio, error, totalFrames);
    } catch (...) { audio.Stop(); error = L"Fehler bei der Amiga-Decodierung."; return false; }
}

bool PlayAmigaTrack(const std::wstring& path, unsigned subtuneIndex,
                    const std::atomic_bool& cancel, WaveOutSink& audio,
                    std::wstring& error, std::atomic<uint64_t>& totalFrames) {
    try {
        std::vector<uint8_t> data;
        DecoderHandle dec;
        if (!ReadMusic(path, data) || !InitMemory(data, dec, subtuneIndex, path)) {
            error = L"Amiga-Modul oder Subtune ungültig oder Sampledatei fehlt.";
            return false;
        }
        return PlayLoaded(dec, cancel, audio, error, totalFrames);
    } catch (...) { audio.Stop(); error = L"Fehler bei der Amiga-Decodierung."; return false; }
}

uint32_t ProbeAmigaDurationMs(const std::vector<uint8_t>& bytes,
                             unsigned subtuneIndex, const std::atomic_bool& cancel,
                             const std::wstring& diskPath) {
    if (cancel.load()) return 0;
    try {
        DecoderHandle dec;
        if (!InitMemory(bytes, dec, subtuneIndex, diskPath) || cancel.load()) return 0;
        return tfmxdec_duration(dec.get());
    } catch (...) { return 0; }
}
