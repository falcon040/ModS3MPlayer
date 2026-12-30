#include "openmpt_codec.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "lite/lite_codec.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <vector>

namespace {
constexpr std::size_t kMaxModuleBytes = 32ULL * 1024 * 1024;
constexpr std::size_t kReadFrames = 4096;
using ModulePtr = std::unique_ptr<OpenMPTLiteModule, decltype(&OpenMPTLiteDestroy)>;
}

bool PlayOpenMPTMemory(const std::vector<std::uint8_t>& input,
                       const std::atomic_bool& cancel, WaveOutSink& audio,
                       std::wstring& error, std::atomic<std::uint64_t>& totalFrames,
                       const OpenMPTPlaybackInfo& info) {
    if (input.empty() || input.size() > kMaxModuleBytes) {
        error = L"Tracker-Datei leer oder groesser als 32 MiB.";
        return false;
    }
    if (cancel.load(std::memory_order_relaxed)) return false;
    const AudioSettings settings = audio.Settings();
    if (!settings.Valid()) {
        error = L"Ungueltige Audiokonfiguration.";
        return false;
    }
    // Selected tracker loaders are linked. ZIP members use the
    // identical memory-backed path; no file or stream API is retained.
    const bool looksS3M = input.size() >= 0x30 &&
        input[0x2c] == 'S' && input[0x2d] == 'C' &&
        input[0x2e] == 'R' && input[0x2f] == 'M';
    const bool looksXM = input.size() >= 80 &&
        std::equal(input.begin(), input.begin() + 17, "Extended Module: ");
    ModulePtr module(OpenMPTLiteCreateTracker(input.data(), input.size(), settings.MixerRate()), &OpenMPTLiteDestroy);
    if (!module) module.reset(looksXM
        ? OpenMPTLiteCreateXM(input.data(), input.size(), settings.MixerRate())
        : looksS3M
            ? OpenMPTLiteCreateS3M(input.data(), input.size(), settings.MixerRate())
            : OpenMPTLiteCreateMOD(input.data(), input.size(), settings.MixerRate()));
    if (!module) module.reset(OpenMPTLiteCreateExtended(input.data(),input.size(),settings.MixerRate()));
    if (!module) {
        error = L"OpenMPT konnte das Tracker-Modul nicht laden.";
        return false;
    }
    if(info) {
        // Presentation metadata must not turn a successfully loaded module
        // into a failed playback if the notification cannot be allocated.
        try {
            std::wstring format;
            OpenMPTLiteDescribe(module.get(),&format,[](void* context,unsigned kind,const wchar_t* text){
                if(kind==3) *static_cast<std::wstring*>(context)=text;
            });
            for(auto& c:format)if(c>=L'a'&&c<=L'z')c-=L'a'-L'A';
            info(format,OpenMPTLiteChannels(module.get()),OpenMPTLiteHasOPL(module.get())!=0);
        } catch (...) {}
    }
    const double duration = OpenMPTLiteDuration(module.get());
    if (std::isfinite(duration) && duration > 0.0) {
        const double frames = duration * static_cast<double>(settings.sampleRate);
        if (frames < static_cast<double>(std::numeric_limits<std::uint64_t>::max()))
            totalFrames.store(static_cast<std::uint64_t>(std::llround(frames)),
                              std::memory_order_release);
    }
    if (cancel.load(std::memory_order_relaxed)) return false;
    if (!audio.Open(error)) return false;

    // True mixer oversampling (not post-render upsampling): OpenMPT renders
    // sampleRate * oversampling, then the same streaming FIR as the other
    // player engines decimates to waveOut's configured output rate.
    // libopenmpt recommends <=192 kHz; 8x exceeds that recommendation and
    // should be tested on the target build / module collection.
    ConfigurableDownsampler fir(settings);
    std::vector<float> high(kReadFrames * 2);
    std::vector<float> low(kReadFrames * 2);
    // Voice capture is independent of the final two-channel audio output.
    std::vector<int16_t> highVisual(kReadFrames * 4);
    std::vector<int16_t> visual(kReadFrames * 4);
    unsigned scopePhase = 0;
    std::array<std::int32_t, 4> scopeSums{};
    for (;;) {
        if (cancel.load(std::memory_order_relaxed)) return false;
        const size_t got = OpenMPTLiteRenderFloatWithScopes(module.get(), high.data(),
                                                         highVisual.data(), kReadFrames);
        if (got == 0) break;
        const size_t outFrames = fir.Process(high.data(), got, low.data());
        // Downsample visual-only tracker voices at the same output clock as
        // the stereo FIR. Average groups of 2/4/8; this is *not* audio DSP.
        size_t scopeFrames = 0;
        for (size_t i = 0; i < got; ++i) {
            for (size_t ch = 0; ch < 4; ++ch)
                scopeSums[ch] += highVisual[i * 4 + ch];
            if (++scopePhase != settings.oversampling) continue;
            scopePhase = 0;
            for (size_t ch = 0; ch < 4; ++ch) {
                visual[scopeFrames * 4 + ch] = static_cast<int16_t>(
                    scopeSums[ch] / static_cast<std::int32_t>(settings.oversampling));
                scopeSums[ch] = 0;
            }
            ++scopeFrames;
        }
        if (outFrames) {
            // Both downsamplers use the same integer-ratio phase and must
            // deliver exactly the same number of output frames.
            if (scopeFrames != outFrames) {
                error = L"OpenMPT-Oszilloskop-Samplerate nicht synchron.";
                return false;
            }
            // Visual-only gain is applied consistently to every codec in WaveOutSink.
            audio.WriteChannelSamples(visual.data(), static_cast<unsigned>(outFrames), 4);
            if (!audio.WriteFloat(low.data(), static_cast<unsigned>(outFrames))) {
                error = audio.LastError();
                if (error.empty()) error = L"OpenMPT-Audioausgabe wurde unterbrochen.";
                return false;
            }
        }
    }
    if (cancel.load(std::memory_order_relaxed)) return false;
    if (!audio.Drain()) {
        error = audio.LastError();
        if (error.empty()) error = L"OpenMPT-Audioausgabe konnte nicht geleert werden.";
        return false;
    }
    return true;
}

bool PlayOpenMPT(const std::wstring& path, const std::atomic_bool& cancel,
                 WaveOutSink& audio, std::wstring& error,
                 std::atomic<std::uint64_t>& totalFrames,
                       const OpenMPTPlaybackInfo& info) {
    std::ifstream file(std::filesystem::path(path), std::ios::binary | std::ios::ate);
    if (!file) { error = L"Datei konnte nicht geoeffnet werden."; return false; }
    const std::streamoff size = file.tellg();
    if (size <= 0 || static_cast<std::uint64_t>(size) > kMaxModuleBytes) {
        error = L"Tracker-Datei leer oder groesser als 32 MiB.";
        return false;
    }
    std::vector<std::uint8_t> bytes(static_cast<size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), size)) {
        error = L"Datei konnte nicht vollstaendig gelesen werden.";
        return false;
    }
    return PlayOpenMPTMemory(bytes, cancel, audio, error, totalFrames, info);
}

// UADE only overlaps OpenMPT on MOD. Do not open WaveOut or render PCM.
double ProbeOpenMPTModDuration(const std::vector<std::uint8_t>& input,
                               const std::atomic_bool& cancel) {
    if (cancel.load() || input.empty() || input.size() > kMaxModuleBytes) return 0.0;
    try {
        ModulePtr module(OpenMPTLiteCreateMOD(input.data(), input.size(), 44100),
                         &OpenMPTLiteDestroy);
        if (!module || cancel.load()) return 0.0;
        const double seconds = OpenMPTLiteDuration(module.get());
        return std::isfinite(seconds) && seconds > 0.0 ? seconds : 0.0;
    } catch (...) { return 0.0; }
}


bool ReadOpenMPTExtraInfoMemory(const std::vector<uint8_t>& bytes, OpenMPTExtraInfo& info) {
    info={};
    if(bytes.empty() || bytes.size()>kMaxModuleBytes) return false;
    try {
        ModulePtr module(OpenMPTLiteCreateExtended(bytes.data(),bytes.size(),44100), &OpenMPTLiteDestroy);
        if(!module) return false;
        info.channels=OpenMPTLiteChannels(module.get());
        OpenMPTLiteDescribe(module.get(),&info,[](void* context,unsigned kind,const wchar_t* text){
            auto& out=*static_cast<OpenMPTExtraInfo*>(context);
            if(kind==0) out.title=text;
            else if(kind==1) out.format=text;
            else if(kind==3) out.type=text;
            else out.metadata.emplace_back(text);
        });
        for(auto& c:info.type) if(c>=L'a'&&c<=L'z') c-=L'a'-L'A';
        info.metadata.insert(info.metadata.begin(),{L"Format: "+info.format,L"Decoder: OpenMPT",L"Kanäle: "+std::to_wstring(info.channels)});
        if(!info.title.empty()) info.metadata.insert(info.metadata.begin(),L"Titel: "+info.title);
        return true;
    } catch (...) { info={}; return false; }
}
bool ReadOpenMPTExtraInfo(const std::wstring& path, OpenMPTExtraInfo& info) {
    info={};
    std::ifstream file(std::filesystem::path(path),std::ios::binary|std::ios::ate);
    if(!file) return false;
    const auto size=file.tellg();
    if(size<=0 || static_cast<uint64_t>(size)>kMaxModuleBytes) return false;
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    file.seekg(0);
    return file.read(reinterpret_cast<char*>(bytes.data()),size) && ReadOpenMPTExtraInfoMemory(bytes,info);
}
