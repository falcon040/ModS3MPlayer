// End-to-end native NSP MOD/S3M regression without waveOut: validates the
// actual 176400-Hz legacy tracker mixer and the 44100-Hz FIR bridge.
#include "../src/tracker_oversampling.h"
#include "../src/mod_validation.h"
#include "../src/s3m_validation.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <cmath>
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
}
struct Stats {
    Tracker4xOutput downsample;
    uint64_t outputFrames = 0;
    uint64_t nonzeroSamples = 0;
    uint64_t firstNonzero = UINT64_MAX;
    uint64_t captureFrames = 0;
};
static int Write(const unsigned char* data, unsigned len, void* user) {
    auto& s = *static_cast<Stats*>(user);
    const auto take = [&s](const unsigned char* pcm, unsigned bytes) {
        for (unsigned i = 0; i + 3 < bytes; i += 4) {
            int16_t pair[2]{};
            std::memcpy(pair, pcm + i, 4);
            if (pair[0] || pair[1]) {
                ++s.nonzeroSamples;
                if (s.firstNonzero == UINT64_MAX) s.firstNonzero = s.outputFrames;
            }
            ++s.outputFrames;
        }
        return true;
    };
    return s.downsample.PushStereo(data, len, take) ? 0 : 1;
}
static void Channels(const int16_t* pcm, unsigned frames, void* user) {
    auto& s = *static_cast<Stats*>(user);
    s.downsample.PushChannels(pcm, frames, [&s](const int16_t*, unsigned lowFrames) {
        s.captureFrames += lowFrames;
    });
}
static int Canceled(void*) { return 0; }
static void Run(const std::vector<uint8_t>& bytes, MagicType type, i15x nch,
                OptInfo* options) {
    if (type == MAGIC_S3M) playS3m(bytes.data(), static_cast<i31x>(bytes.size()), options);
    else playMod(bytes.data(), static_cast<i31x>(bytes.size()), type, nch, options);
}
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::string path = argv[1];
    std::ifstream file(path, std::ios::binary);
    if (!file) return 3;
    std::vector<uint8_t> source(std::istreambuf_iterator<char>{file}, {});
    MagicType type{}; i15x channels = 0;
    if (magic(source.data(), static_cast<i31x>(source.size()), &type, &channels)) return 4;
    if (type == MAGIC_MOD || type == MAGIC_MOD15) channels = 4;
    std::wstring error;
    const bool valid = type == MAGIC_S3M ? s3m::ValidateAndNormalize(source, error)
        : mod::ValidateAndNormalize(source, type == MAGIC_MOD15, channels, error);
    if (!valid) { std::fprintf(stderr, "validation failed for %s\n", argv[1]); return 5; }
    OptInfo opt{}; opt.repLimit = 2;
    Stats stats{};
    dacioSetCallbacks(nullptr, nullptr, Canceled, nullptr);
    dacioSetChannelCallback(nullptr, nullptr);
    dacioConf(); dacioSetCountingOnly(1);
    playNoteInit(); playNoteSetOutRate(176400);
    Run(source, type, channels, &opt);
    const uint64_t counted = dacioFramesCounted();
    dacioSetCallbacks(nullptr, nullptr, nullptr, nullptr);
    memSongFree(); memPermFree();
    dacioSetCallbacks(Write, &stats, Canceled, nullptr);
    dacioSetChannelCallback(Channels, &stats);
    dacioConf();
    playNoteInit(); playNoteSetOutRate(176400);
    Run(source, type, channels, &opt);
    dacioFlush();
    const uint64_t decoded = dacioFramesCounted();
    const bool flush = stats.downsample.FlushStereo([&stats](const unsigned char* pcm, unsigned bytes) {
        for (unsigned i = 0; i + 3 < bytes; i += 4) {
            int16_t pair[2]{};
            std::memcpy(pair, pcm + i, 4);
            if (pair[0] || pair[1]) {
                ++stats.nonzeroSamples;
                if (stats.firstNonzero == UINT64_MAX) stats.firstNonzero = stats.outputFrames;
            }
            ++stats.outputFrames;
        }
        return true;
    });
    dacioSetChannelCallback(nullptr, nullptr);
    dacioSetCallbacks(nullptr, nullptr, nullptr, nullptr);
    memSongFree(); memPermFree();
    std::printf("%s 176400-Hz=%llu counted=%llu output(44100Hz)=%llu waveform=%llu first_sound=%llu nonzero=%llu\n",
        path.c_str(), (unsigned long long)decoded, (unsigned long long)counted,
        (unsigned long long)stats.outputFrames, (unsigned long long)stats.captureFrames,
        (unsigned long long)stats.firstNonzero, (unsigned long long)stats.nonzeroSamples);
    return (flush && decoded == counted && stats.outputFrames == decoded / 4 &&
            stats.captureFrames == stats.outputFrames && stats.nonzeroSamples > 0) ? 0 : 1;
}
