#include "player_engine.h"
#include "audio_waveout.h"
#include "s3m_validation.h"
#include "mod_validation.h"
#include "tracker_oversampling.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <vector>

extern "C" {
#include "defs.h"
#include "inst.h"
#include "playnote.h"
#include "magic.h"
#include "nspmod.h"
#include "play-s3m.h"
#include "play-mod.h"
#include "mem.h"
#include "dacio.h"
#include "hirev.h"
}

namespace {
constexpr size_t kMaxModuleSize = 32ULL * 1024 * 1024;



struct CallbackContext {
    const std::atomic_bool& cancelled;
    WaveOutSink& output;
    Tracker4xOutput downsampler;
    unsigned waveformChannels = 4;
};

int WriteAudio(const unsigned char* data, unsigned length, void* user) {
    auto& context = *static_cast<CallbackContext*>(user);
    return context.downsampler.PushFloat(data, length,
        [&context](const float* pcm, unsigned frames) {
            return context.output.WriteFloat(pcm, frames);
        }) ? 0 : 1;
}
void WriteChannels(const int16_t* data, unsigned frames, void* user) {
    auto& context = *static_cast<CallbackContext*>(user);
    context.downsampler.PushChannels(data, frames,
        [&context](const int16_t* pcm, unsigned count) {
            context.output.WriteChannelSamples(pcm, count, context.waveformChannels);
        });
}
int IsCancelled(void* user) {
    auto& context = *static_cast<CallbackContext*>(user);
    return context.cancelled.load() ? 1 : 0;
}
} // namespace

bool PlayModuleMemory(const std::vector<uint8_t>& input, const std::atomic_bool& cancel,
                      WaveOutSink& audio, std::wstring& error,
                      std::atomic<uint64_t>& totalFrames) {
    if (input.empty() || input.size() > kMaxModuleSize) {
        error = L"Datei leer oder größer als 32 MiB.";
        return false;
    }
    // Validators normalize the bytes in place; keep the ZIP's cached source
    // buffer immutable for replay and for any simultaneous track switch.
    std::vector<uint8_t> bytes(input);
    MagicType type{};
    i15x channels = 0;
    if (magic(bytes.data(), static_cast<i31x>(bytes.size()), &type, &channels)) {
        error = L"Unbekanntes oder nicht unterstütztes MOD-/S3M-Format.";
        return false;
    }
    if (type == MAGIC_MOD || type == MAGIC_MOD15) channels = 4;
    const bool valid = (type == MAGIC_S3M) ? s3m::ValidateAndNormalize(bytes, error)
                      : (type == MAGIC_MOD || type == MAGIC_MOD15 || type == MAGIC_MODX)
                          ? mod::ValidateAndNormalize(bytes, type == MAGIC_MOD15, channels, error) : false;
    if (!valid) {
        if (error.empty()) error = L"Dieses Modulformat wird nicht unterstützt.";
        return false;
    }
    if (cancel.load()) return false;

    // First decode pass: use the original tracker timing/effect logic and
    // count internal 176.4-kHz frames. Convert to 44.1-kHz output frames for
    // the UI duration. This is more accurate than orders*rows*tempo
    // and handles pattern breaks, delays and tempo/speed changes. No audio
    // device is opened during this pass; PCM conversion is skipped.
    const AudioSettings settings = audio.Settings();
    std::array<int, 32> voiceOrdinals{};
    voiceOrdinals.fill(-1);
    unsigned actualVoices = 0;
    if (type == MAGIC_S3M && bytes.size() >= 0x60) {
        for (unsigned ch = 0; ch < 32; ++ch)
            if (bytes[0x40 + ch] < 16)
                voiceOrdinals[ch] = static_cast<int>(actualVoices++);
    } else {
        for (unsigned ch = 0; ch < static_cast<unsigned>(std::clamp<int>(channels, 1, 32)); ++ch)
            voiceOrdinals[ch] = static_cast<int>(actualVoices++);
    }
    instHirevSetChannelMap(voiceOrdinals.data(), static_cast<unsigned>(voiceOrdinals.size()));
    CallbackContext context{cancel, audio, Tracker4xOutput(settings),
        std::min(4u, std::max(1u, actualVoices))};
    dacioSetChannelCallback(nullptr, nullptr);
    dacioSetCallbacks(nullptr, nullptr, IsCancelled, &context);
    dacioConf();
    dacioSetCountingOnly(1);
    OptInfo options{};
    options.repLimit = 2;
    playNoteInit();
    playNoteSetOutRate(settings.MixerRate());
    if (type == MAGIC_S3M) playS3m(bytes.data(), static_cast<i31x>(bytes.size()), &options);
    else playMod(bytes.data(), static_cast<i31x>(bytes.size()), type, channels, &options);
    const uint64_t measuredFrames = dacioFramesCounted();
    dacioSetCallbacks(nullptr, nullptr, nullptr, nullptr);
    memSongFree();
    memPermFree();
    if (cancel.load()) return false;
    totalFrames.store(measuredFrames / settings.oversampling, std::memory_order_release);

    if (!audio.Open(error)) return false;

    dacioSetCallbacks(WriteAudio, &context, IsCancelled, &context);
    dacioConf();
    dacioSetFloatOutput(1);
    dacioSetChannelCallback(WriteChannels, &context);
    playNoteInit();
    playNoteSetOutRate(settings.MixerRate());
    if (type == MAGIC_S3M) playS3m(bytes.data(), static_cast<i31x>(bytes.size()), &options);
    else playMod(bytes.data(), static_cast<i31x>(bytes.size()), type, channels, &options);

    if (!cancel.load() && !dacioFailed()) dacioFlush();
    const bool decodingOk = !dacioFailed();
    // dacioFlush() emits the final *high-rate* partial block. Forward any
    // complete FIR-decimated frames still waiting in our 44.1-kHz staging
    // buffer, even for songs shorter than the normal waveOut prebuffer.
    const bool flushOk = !cancel.load() && decodingOk &&
        context.downsampler.FlushFloat([&audio](const float* pcm, unsigned frames) {
            return audio.WriteFloat(pcm, frames);
        });
    const bool audioOk = flushOk && audio.Drain();
    if (!cancel.load() && !audioOk) {
        error = audio.LastError();
        if (error.empty()) error = L"Audioausgabe wurde unterbrochen.";
    }
    dacioSetChannelCallback(nullptr, nullptr);
    dacioSetCallbacks(nullptr, nullptr, nullptr, nullptr);
    memSongFree();
    memPermFree();
    // Audio device stays open; the shared pump continues with idle PCM.
    return audioOk;
}

bool PlayModule(const std::wstring& path, const std::atomic_bool& cancel,
                WaveOutSink& audio, std::wstring& error,
                std::atomic<uint64_t>& totalFrames) {
    std::ifstream file(std::filesystem::path(path), std::ios::binary | std::ios::ate);
    if (!file) { error = L"Datei konnte nicht geöffnet werden."; return false; }
    const std::streamoff length = file.tellg();
    if (length <= 0 || static_cast<uint64_t>(length) > kMaxModuleSize) {
        error = L"Datei leer oder größer als 32 MiB.";
        return false;
    }
    file.seekg(0);
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    if (!file.read(reinterpret_cast<char*>(bytes.data()), length)) {
        error = L"Datei konnte nicht vollständig gelesen werden.";
        return false;
    }
    return PlayModuleMemory(bytes, cancel, audio, error, totalFrames);
}
