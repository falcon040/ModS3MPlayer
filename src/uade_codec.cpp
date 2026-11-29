#include "uade_codec.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "openmpt_codec.h"
#include "fc_engine.h"
#include "codec_support.h"
#include "tfmx_archive.h"
#include "tfmx_engine.h"
#include "../third_party/uade/engine/uadeengine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <iterator>
#include <memory>
#include <vector>

namespace {
using Engine = std::unique_ptr<UADE_Engine, decltype(&UADE_Destroy)>;
constexpr std::size_t kMaxModuleBytes = 64u * 1024u * 1024u;
constexpr unsigned kFramesPerChunk = 2048; // one WaveOutSink packet (2048 frames)
constexpr uint64_t kEstimatedDurationSeconds = 4u * 60u;

// UADE supports at most 192 kHz. Do not alter the global user setting.
AudioSettings UADEMixerSettings(AudioSettings requested) noexcept {
    requested.firQualityFactor = requested.FirQuality();
    requested.oversampling = std::min(requested.oversampling, 4u);
    return requested;
}

std::wstring WidenError(const char* raw) {
    if (!raw || !*raw) return L"UADE: unbekannter Decoderfehler";
    const int n = MultiByteToWideChar(CP_UTF8, 0, raw, -1, nullptr, 0);
    if (n <= 1) return L"UADE: Decoderfehler";
    std::wstring result(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, raw, -1, result.data(), n);
    result.pop_back();
    return L"UADE: " + result;
}
std::string BasenameUtf8(const std::wstring& path) {
    // Filenames in the RAM-backed UADE VFS must not contain path separators.
    std::string name = std::filesystem::path(path).filename().u8string();
    if (name.empty() || name.size() > 880) return "song.mod";
    return name;
}
// Only the overlapping non-NSP decoders are consulted. A probe failure is
// not a UADE playback failure. Native subtunes are zero-based.
double ProbeDuration(const std::vector<uint8_t>& bytes, const std::wstring& filename,
                     unsigned subSong, const std::atomic_bool& cancel,
                     const std::wstring& diskPath = {}) {
    if (cancel.load()) return 0.0;
    try {
        if (CodecExtension(filename) == L".mod" && subSong <= 1) {
            const double seconds = ProbeOpenMPTModDuration(bytes, cancel);
            if (std::isfinite(seconds) && seconds > 0.0) return seconds;
        }
        if (cancel.load()) return 0.0;
        return ProbeAmigaDurationMs(bytes, subSong ? subSong - 1 : 0,
                                    cancel, diskPath) / 1000.0;
    } catch (...) { return 0.0; }
}
// Amiga replayer strings can contain Latin-1 and control bytes. Keep them
// bounded and printable; no assumption that old modules contain UTF-8.
std::wstring MetadataText(const char* text, size_t size) {
    std::wstring out;
    for (size_t i = 0; i < size && text[i]; ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c >= 32 && c != 127 && !(c >= 128 && c < 160)) out += wchar_t(c);
        else if (c == '\t') out += L' ';
    }
    const auto first = out.find_first_not_of(L" ");
    if (first == std::wstring::npos) return {};
    return out.substr(first, out.find_last_not_of(L" ") - first + 1);
}
unsigned NamedChannelCount(const std::wstring& label) {
    const auto lower = CodecLower(label);
    // Explicit replayer/format labels, e.g. ArtOfNoise (4ch), TFMX 7V.
    for (size_t i = 0; i < lower.size(); ++i) {
        if (lower[i] < L'0' || lower[i] > L'9') continue;
        unsigned n = 0;
        size_t j = i;
        while (j < lower.size() && lower[j] >= L'0' && lower[j] <= L'9') {
            n = std::min(1000u, n * 10 + unsigned(lower[j++] - L'0'));
        }
        while (j < lower.size() && (lower[j] == L' ' || lower[j] == L'-')) ++j;
        if (n > 0 && n <= 64 && (lower.compare(j, 2, L"ch") == 0 ||
            lower.compare(j, 5, L"voice") == 0 || lower.compare(j, 7, L"channel") == 0 ||
            ((n == 4 || n == 7 || n == 8) && lower.compare(j, 1, L"v") == 0 &&
             (j+1 == lower.size() || !std::iswalpha(lower[j+1]))))) return n;
        // Do not interpret the suffix of a longer number as a count.
        while (i+1 < lower.size() && lower[i+1] >= L'0' && lower[i+1] <= L'9') ++i;
    }
    return 0;
}
unsigned ModuleChannels(const UadeTrackMetadata& info, const uint8_t* bytes, size_t size) {
    if (auto n = NamedChannelCount(info.format)) return n;
    if (auto n = NamedChannelCount(info.replayer)) return n;
    const auto player = CodecLower(info.replayer);
    const auto format = CodecLower(info.format);
    if (player == L"protracker and family" || format.find(L"soundtracker") != std::wstring::npos ||
        format.find(L"noisetracker") != std::wstring::npos || format.find(L"protracker") != std::wstring::npos) {
        if (size >= 1084) {
            const auto* m = bytes + 1080;
            if (m[0] >= '1' && m[0] <= '9' && !std::memcmp(m+1,"CHN",3)) return m[0]-'0';
            if (m[0] >= '1' && m[0] <= '9' && m[1] >= '0' && m[1] <= '9' && !std::memcmp(m+2,"CH",2)) return (m[0]-'0')*10+m[1]-'0';
            if (!std::memcmp(m,"FLT8",4) || !std::memcmp(m,"OCTA",4) || !std::memcmp(m,"OKTA",4)) return 8;
            if (!std::memcmp(m,"M.K.",4) || !std::memcmp(m,"M!K!",4) || !std::memcmp(m,"N.T.",4) || !std::memcmp(m,"FLT4",4)) return 4;
        }
        if (format.find(L"soundtracker") != std::wstring::npos || format.find(L"noisetracker") != std::wstring::npos) return 4;
    }
    // Fixed four-voice formats (not a guess based on currently audible lanes).
    if (player == L"futurecomposer 1.3" || player == L"futurecomposer 1.4" ||
        player == L"sidmon 1.0" || player == L"sidmon 2.0" ||
        player == L"deltamusic 2.0" || player == L"deltamusic 1.0" ||
        player == L"soundmon 2.0" || player == L"soundmon 2.2" ||
        player == L"hippel-coso" || player == L"jochen hippel st" ||
        player == L"jochen hippel") return 4;
    return 0;
}
// Bounded RAM-based adaptations of UADE123 songinfo.c for custom credits,
// DeltaMusic 2 remarks and AHX title/instrument names. No disk extraction.
void AppendText(std::vector<std::wstring>& lines, const std::wstring& label,
                const uint8_t* bytes, size_t size, size_t offset) {
    if (offset >= size) return;
    const auto* start = bytes + offset;
    const auto* end = static_cast<const uint8_t*>(std::memchr(start, 0, std::min<size_t>(size-offset,4096)));
    if (!end) return;
    size_t pos = 0, length = static_cast<size_t>(end-start);
    bool first = true;
    while (pos < length && lines.size() < 80) {
        size_t next = pos;
        while (next < length && start[next] != '\r' && start[next] != '\n' && next-pos < 48) ++next;
        auto text = MetadataText(reinterpret_cast<const char*>(start+pos), next-pos);
        if (!text.empty()) { lines.push_back((first ? label : L"") + text); first = false; }
        pos = next;
        while (pos < length && (start[pos] == '\r' || start[pos] == '\n')) ++pos;
    }
}
uint32_t Be32(const uint8_t* p) { return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3]; }
std::vector<std::wstring> ModuleExtras(const UadeTrackMetadata& info, const uint8_t* bytes, size_t size) {
    std::vector<std::wstring> lines;
    const auto player = CodecLower(info.replayer);
    if (player == L"deltamusic 2.0") AppendText(lines,L"Kommentar: ",bytes,size,0x148);
    if (size >= 13 && (!std::memcmp(bytes,"THX",3) || !std::memcmp(bytes,"AHX",3))) {
        size_t at = (unsigned(bytes[4])<<8)|bytes[5];
        for (unsigned i=0; i<=bytes[12] && at<size; ++i) {
            AppendText(lines,i ? L"" : L"Songtitel: ",bytes,size,at);
            const auto* end = static_cast<const uint8_t*>(std::memchr(bytes+at,0,size-at));
            if (!end) break;
            at = static_cast<size_t>(end-bytes)+1;
        }
    }
    if (player == L"custom" && size >= 20 && Be32(bytes)==0x3f3) {
        const uint8_t signature[]={0x70,0xff,0x4e,0x75};
        const auto* h=std::search(bytes,bytes+size,std::begin(signature),std::end(signature));
        const size_t remaining=static_cast<size_t>(bytes+size-h);
        if (remaining>=16 && (!std::memcmp(h+4,"DELIRIUM",8)||!std::memcmp(h+4,"EPPLAYER",8))) {
            if (remaining>=21 && !std::memcmp(h+16,"$VER:",5)) AppendText(lines,L"Version: ",h,remaining,21);
            const size_t table=Be32(h+12);
            if (table>=16 && table<=remaining) for (size_t i=table; remaining-i>=8 && (i-table)/8<1024; i+=8) {
                const auto tag=Be32(h+i); if (!tag) break;
                if (tag==0x8000445a) AppendText(lines,L"Credits: ",h,remaining,Be32(h+i+4));
            }
        }
    }
    return lines;
}
UadeTrackMetadata DescribeModule(const UADE_Info& raw, const uint8_t* bytes, size_t size) {
    UadeTrackMetadata out;
    out.format=MetadataText(raw.format,sizeof raw.format);
    if (CodecLower(out.format).rfind(L"type:",0)==0) {
        out.format.erase(0,5);
        const auto at=out.format.find_first_not_of(L" ");
        out.format=at==std::wstring::npos ? L"" : out.format.substr(at);
    }
    out.replayer=MetadataText(raw.player,sizeof raw.player);
    out.module=MetadataText(raw.module,sizeof raw.module);
    out.formatReported=!out.format.empty();
    if (out.format.empty()) out.format=out.replayer;
    out.channels=ModuleChannels(out,bytes,size);
    out.minSubsong=raw.min_subsong; out.maxSubsong=raw.max_subsong; out.currentSubsong=raw.current_subsong;
    out.extra=ModuleExtras(out,bytes,size);
    return out;
}
bool Run(UADE_Engine* decoder, AudioSettings settings, unsigned subSong, double durationSeconds,
         const std::atomic_bool& cancel,
         WaveOutSink& audio, std::wstring& error, std::atomic<uint64_t>& totalFrames,
         const UadeMetadataCallback& metadata, const uint8_t* bytes, size_t size) {
    if (cancel.load(std::memory_order_relaxed)) return false;
    UADE_Info info{};
    if (UADE_GetInfo(decoder, &info) < 0) {
        error = WidenError(UADE_GetLastError(decoder));
        return false;
    }
    // Preserve the selected Amiga subtune where it is within UADE's range.
    // UADE permits zero-based as well as one-based subsong numbers.
    if (subSong > 0 && info.min_subsong >= 0) {
        const int requested = info.min_subsong + static_cast<int>(subSong - 1);
        if (requested >= info.min_subsong && requested <= info.max_subsong &&
            requested != info.current_subsong && UADE_SetSubsong(decoder, requested) < 0) {
            error = WidenError(UADE_GetLastError(decoder));
            return false;
        }
    }
    UADE_Info lastInfo{};
    bool publishedInfo = false;
    const auto publishInfo = [&] {
        if (!metadata || cancel.load()) return;
        UADE_Info now{};
        if (UADE_GetInfo(decoder, &now) < 0) return;
        if (publishedInfo && now.min_subsong == lastInfo.min_subsong &&
            now.max_subsong == lastInfo.max_subsong && now.current_subsong == lastInfo.current_subsong &&
            !std::strcmp(now.player,lastInfo.player) && !std::strcmp(now.module,lastInfo.module) &&
            !std::strcmp(now.format,lastInfo.format)) return;
        lastInfo = now; publishedInfo = true;
        metadata(DescribeModule(now,bytes,size));
    };
    publishInfo(); // first buffered block was decoded during Load; not yet audible
    if (!audio.Open(error)) return false;
    // An alternate decoder's duration is only an estimate for UADE. Never
    // use it as a playback limit. Fall back to four minutes if unavailable.
    const auto rate = settings.sampleRate;
    const double frames = durationSeconds * rate;
    const uint64_t estimate = std::isfinite(frames) && frames >= 0.5 &&
        frames < static_cast<double>(std::numeric_limits<int64_t>::max())
        ? static_cast<uint64_t>(std::llround(frames))
        : kEstimatedDurationSeconds * rate;
    totalFrames.store(estimate, std::memory_order_release);
    uint64_t renderedFrames = 0;
    ConfigurableDownsampler fir(settings);
    const unsigned factor = settings.oversampling;
    const unsigned highFrames = kFramesPerChunk * factor;
    std::vector<int16_t> highStereo(highFrames * 2);
    std::vector<int16_t> highScope(highFrames * 4);
    unsigned scopePhase = 0;
    std::array<int32_t, 4> scopeSums{};
    std::array<float, kFramesPerChunk * 2> stereo{};
    std::array<int16_t, kFramesPerChunk * 4> scope{};
    for (;;) {
        if (cancel.load(std::memory_order_relaxed)) return false;
        const int count = UADE_RenderWithScopes(decoder, highStereo.data(), highScope.data(), highFrames);
        if (count < 0) {
            error = WidenError(UADE_GetLastError(decoder));
            return false;
        }
        if (count == 0) break;
        publishInfo();
        if (cancel.load(std::memory_order_relaxed)) return false;
        const size_t outFrames = fir.Process(highStereo.data(), count, stereo.data());
        // Four genuine Paula signals, averaged separately from stereo PCM.
        // Keep both decimation phases across blocks, including short reads.
        size_t scopeFrames = 0;
        for (int i = 0; i < count; ++i) {
            for (size_t ch = 0; ch < 4; ++ch)
                scopeSums[ch] += highScope[i * 4 + ch];
            if (++scopePhase != factor) continue;
            scopePhase = 0;
            for (size_t ch = 0; ch < 4; ++ch) {
                scope[scopeFrames * 4 + ch] = static_cast<int16_t>(scopeSums[ch] / static_cast<int32_t>(factor));
                scopeSums[ch] = 0;
            }
            ++scopeFrames;
        }
        if (scopeFrames != outFrames) {
            error = L"UADE: Oszilloskop-Samplerate nicht synchron";
            return false;
        }
        if (!outFrames) continue;
        audio.WriteChannelSamples(scope.data(), static_cast<unsigned>(outFrames), 4);
        if (!audio.WriteFloat(stereo.data(), static_cast<unsigned>(outFrames))) {
            error = audio.LastError();
            if (error.empty()) error = L"UADE-Wiedergabe unterbrochen";
            return false;
        }
        renderedFrames += outFrames;
    }
    if (cancel.load(std::memory_order_relaxed)) return false;
    if (!audio.Drain()) {
        error = audio.LastError();
        if (error.empty()) error = L"UADE: Audiopuffer konnte nicht geleert werden";
        return false;
    }
    // Only a successful natural end establishes the actual song length.
    if (cancel.load(std::memory_order_relaxed)) return false;
    totalFrames.store(renderedFrames, std::memory_order_release);
    return true;
}

// The verified raw Hippel-ST TFMX rip is two bytes shorter than the
// Eagleplayer's required size. Restrict zero-padding to the known content,
// not the filename or all truncated TFMX files. The original stays intact.
bool NeedsHippelStTailRepair(const uint8_t* bytes, size_t size) noexcept {
    if (size != 12960 || std::memcmp(bytes, "TFMX", 4) != 0) return false;
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 0x100000001b3ULL;
    return hash == 0xe7f18e33af97771bULL;
}

// Try a virtual filename without changing the original module bytes. UADE
// permits only one engine at a time, so release a failed probe before retrying.
Engine LoadNamed(const uint8_t* bytes, size_t size, const std::string& name,
                 unsigned rate, std::wstring& error,
                 const uint8_t* samples = nullptr, size_t sampleSize = 0) {
    Engine engine(UADE_Create(rate), &UADE_Destroy);
    if (!engine) { error = L"UADE-Engine konnte nicht gestartet werden"; return engine; }
    if (samples && sampleSize) {
        const std::string companion = "smpl." + name.substr(5);
        if (UADE_AddMemoryFile(engine.get(), companion.c_str(), samples, sampleSize) < 0) {
            error = WidenError(UADE_GetLastError(engine.get()));
            engine.reset(); return engine;
        }
    }
    if (UADE_LoadMemory(engine.get(), bytes, size, name.c_str()) < 0) {
        error = WidenError(UADE_GetLastError(engine.get()));
        engine.reset();
    }
    return engine;
}

// Some SOC/SOG files are accepted by the nominal Amiga replayer, but
// immediately fail or render only silence. Check two seconds silently before
// committing to that replayer. The successful candidate is loaded afresh so
// the listener hears the complete song from frame zero.
bool HasEarlyAudio(UADE_Engine* engine, unsigned rate, const std::atomic_bool& cancel) {
    std::array<int16_t, 2048 * 2> pcm{};
    std::array<int16_t, 2048 * 4> scope{};
    unsigned frames = 0, changes = 0;
    int16_t left = 0, right = 0;
    while (frames < rate * 2 && !cancel.load()) {
        const int n = UADE_RenderWithScopes(engine, pcm.data(), scope.data(), 2048);
        if (n < 0) return false;
        if (!n) return changes >= 32;
        for (int i = 0; i < n; ++i) {
            if (frames + i >= rate / 2 &&
                (pcm[2*i] != left || pcm[2*i+1] != right)) ++changes;
            left = pcm[2*i]; right = pcm[2*i+1];
        }
        frames += static_cast<unsigned>(n);
    }
    return !cancel.load() && changes >= 32;
}
Engine LoadModule(const uint8_t* bytes, size_t size, const std::wstring& filename,
                  unsigned rate, const std::atomic_bool& cancel, std::wstring& error) {
    const auto original = BasenameUtf8(filename);
    const auto aliasPath = UadeAliasName(filename);
    const auto tag = UadeNameTag(filename);
    // The original Amiga decoder rejects this particular raw ST module.
    // Use the existing HST replayer with the verified, bounded RAM repair.
    if ((tag == L"sog" || tag == L"soc" || tag == L"hst") &&
        NeedsHippelStTailRepair(bytes, size)) {
        std::vector<uint8_t> repaired(bytes, bytes + size);
        repaired.resize(size + 2, 0);
        return LoadNamed(repaired.data(), repaired.size(),
                         tag == L"hst" ? original : BasenameUtf8(aliasPath), rate, error);
    }
    if (aliasPath.empty()) return LoadNamed(bytes, size, original, rate, error);
    const auto alias = BasenameUtf8(aliasPath);
    // HPC is an unregistered spelling of Hippel-COSO. SOC/SOG are registered
    // and can be legitimate Amiga files; preserve the original replayer if it works.
    if (tag == L"hpc") {
        auto engine = LoadNamed(bytes, size, alias, rate, error);
        if (engine || cancel.load()) return engine;
        error.clear();
        return LoadNamed(bytes, size, original, rate, error);
    }
    auto engine = LoadNamed(bytes, size, original, rate, error);
    if (engine && HasEarlyAudio(engine.get(), rate, cancel)) {
        engine.reset();
        if (cancel.load()) return engine;
        error.clear();
        engine = LoadNamed(bytes, size, original, rate, error);
        if (engine) return engine;
    }
    engine.reset();
    if (cancel.load()) return engine;
    error.clear();
    return LoadNamed(bytes, size, alias, rate, error);
}

// The ZIP importer stores TFMX MDAT/SMPL pairs in the native TFMXPAK format.
// Decode its bounded ASCII header; UADE itself needs the original two buffers.
bool SplitTfmxPak(const std::vector<uint8_t>& bytes, size_t& start, size_t& music, size_t& samples) {
    static constexpr char signature[] = "TFMXPAK ";
    if (bytes.size() < sizeof(signature) - 1 ||
        std::memcmp(bytes.data(), signature, sizeof(signature) - 1)) return false;
    size_t pos = sizeof(signature) - 1;
    const auto number = [&](size_t& out) {
        out = 0;
        const auto begin = pos;
        while (pos < bytes.size() && pos < 64 && bytes[pos] >= '0' && bytes[pos] <= '9') {
            const size_t digit = bytes[pos++] - '0';
            if (out > (kMaxModuleBytes - digit) / 10) return false;
            out = out * 10 + digit;
        }
        return pos > begin && out > 0 && pos < bytes.size() && bytes[pos++] == ' ';
    };
    if (!number(music) || !number(samples) || bytes.size() - pos < 3 ||
        std::memcmp(bytes.data() + pos, ">>>", 3)) return false;
    start = pos + 3;
    return music <= bytes.size() - start && samples == bytes.size() - start - music;
}

bool PlayMemory(const std::vector<uint8_t>& bytes, const std::wstring& filename,
                unsigned subSong, const std::atomic_bool& cancel,
                WaveOutSink& audio, std::wstring& error,
                std::atomic<uint64_t>& totalFrames, const std::wstring& diskPath,
                const UadeMetadataCallback& metadata) {
    if (bytes.empty() || bytes.size() > kMaxModuleBytes) {
        error = L"UADE: Datei leer oder groesser als 64 MiB";
        return false;
    }
    if (cancel.load(std::memory_order_relaxed)) return false;
    const double duration = ProbeDuration(bytes, filename, subSong, cancel, diskPath);
    if (cancel.load()) return false;
    // True emulator oversampling, not upsampling of already rendered PCM.
    const auto settings = UADEMixerSettings(audio.Settings());
    Engine engine(nullptr, &UADE_Destroy);
    size_t start = 0, music = 0, samples = 0;
    const bool packed = SplitTfmxPak(bytes, start, music, samples);
    if (packed) {
        std::string name = BasenameUtf8(filename);
        if (CodecLower(CodecBasename(filename)).rfind(L"mdat.", 0) != 0)
            name = "mdat." + name;
        engine = LoadNamed(bytes.data() + start, music, name, settings.MixerRate(), error,
                           bytes.data() + start + music, samples);
    } else {
        engine = LoadModule(bytes.data(), bytes.size(), filename, settings.MixerRate(), cancel, error);
    }
    if (!engine || cancel.load()) return false;
    return Run(engine.get(), settings, subSong, duration, cancel, audio, error, totalFrames,
               metadata, bytes.data() + (packed ? start : 0), packed ? music : bytes.size());
}
} // namespace

bool PlayUADEMemory(const std::vector<uint8_t>& bytes, const std::wstring& filename,
                    unsigned subSong, const std::atomic_bool& cancel,
                    WaveOutSink& audio, std::wstring& error,
                    std::atomic<uint64_t>& totalFrames, const UadeMetadataCallback& metadata) {
    return PlayMemory(bytes, filename, subSong, cancel, audio, error, totalFrames, {}, metadata);
}
bool PlayUADEFile(const std::wstring& file, unsigned subSong,
                  const std::atomic_bool& cancel, WaveOutSink& audio,
                  std::wstring& error, std::atomic<uint64_t>& totalFrames, const UadeMetadataCallback& metadata) {
    std::ifstream in(std::filesystem::path(file), std::ios::binary | std::ios::ate);
    if (!in) { error = L"UADE: Datei konnte nicht geoeffnet werden"; return false; }
    const auto n = in.tellg();
    if (n <= 0 || static_cast<uint64_t>(n) > kMaxModuleBytes) {
        error = L"UADE: ungueltige Dateigroesse"; return false;
    }
    std::vector<uint8_t> bytes(static_cast<std::size_t>(n));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(bytes.data()), n)) {
        error = L"UADE: Datei konnte nicht komplett gelesen werden"; return false;
    }
    return PlayMemory(bytes, file, subSong, cancel, audio, error, totalFrames, file, metadata);
}

// UADE needs the *original* paired files rather than the TFMXPAK container
// used by our native decoder. Register SMPL before loading MDAT; keep the
// entire operation in RAM for LHA archive entries as well as disk pairs.
bool PlayUADETfmx(const std::wstring& path, unsigned subSong,
                  const std::atomic_bool& cancel, WaveOutSink& audio,
                  std::wstring& error, std::atomic<uint64_t>& totalFrames, const UadeMetadataCallback& metadata) {
    std::wstring archive;
    size_t index = 0;
    if (!TfmxSplitPath(path, archive, index)) archive = path;
    std::vector<TfmxTune> tunes;
    if (!ListTfmxTunes(archive, tunes, error, true) || index >= tunes.size()) {
        if (error.empty()) error = L"UADE: TFMX-Datei nicht lesbar";
        return false;
    }
    const TfmxTune& tune = tunes[index];
    if (tune.mdat.empty() || cancel.load(std::memory_order_relaxed)) return false;
    if (tune.smpl.empty())
        return PlayMemory(tune.mdat, tune.name, subSong, cancel, audio, error, totalFrames, {}, metadata);
    double duration = 0.0;
    try {
        const auto packed = MakeTfmxPak(tune.mdat, tune.smpl);
        duration = ProbeAmigaDurationMs(packed, subSong ? subSong - 1 : 0, cancel) / 1000.0;
    } catch (...) { /* duration is optional */ }
    if (cancel.load()) return false;
    const auto settings = UADEMixerSettings(audio.Settings());
    const std::string name = "mdat." + BasenameUtf8(tune.name);
    auto engine = LoadNamed(tune.mdat.data(), tune.mdat.size(), name, settings.MixerRate(), error,
                            tune.smpl.data(), tune.smpl.size());
    if (!engine || cancel.load()) return false;
    return Run(engine.get(), settings, subSong, duration, cancel, audio, error, totalFrames,
               metadata, tune.mdat.data(), tune.mdat.size());
}
