// Real PSID-v2 compatibility regression: Wizball's replay routine uses
// RAM below BASIC ROM. The legacy bank-switched SID emulator was silent.
// Also verify established SID tunes preserve their original PCM exactly.
// Run in project root:
// g++ -std=c++17 -O2 -Isid tests/sid_wizball_compat_regression.cpp \
//   sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp \
//   -o /tmp/sid_wizball_compat_regression && /tmp/sid_wizball_compat_regression

#include "../src/sid_memory_compat.h"
#include "../src/audio_settings.h"
#include "../src/configurable_downsampler.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
using ByteList = std::vector<ubyte>;
ByteList Read(const char* name) {
    const std::string path = std::string("examples/") + name;
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

struct PcmCapture {
    bool loaded = false;
    SidMemoryModeResult compatibility = SidMemoryModeResult::Original;
    std::vector<int16_t> pcm;
};

PcmCapture Capture(const char* fileName, const AudioSettings settings,
                   const bool detect, int requestedSong = 0) {
    PcmCapture result;
    auto bytes = Read(fileName);
    if (bytes.empty()) return result;
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    if (!tune.load(bytes.data(), static_cast<udword>(bytes.size()))) return result;
    sidTuneInfo info{};
    if (!tune.getInfo(info)) return result;
    const auto song = static_cast<uint16_t>(requestedSong ? requestedSong : info.startSong);
    emuEngine emulator;
    emuConfig cfg{};
    emulator.getConfig(cfg);
    cfg.frequency = settings.MixerRate();
    cfg.bitsPerSample = SIDEMU_16BIT;
    cfg.sampleFormat = SIDEMU_SIGNED_PCM;
    cfg.channels = SIDEMU_STEREO;
    cfg.volumeControl = SIDEMU_FULLPANNING;
    cfg.memoryMode = MPU_BANK_SWITCHING;
    if (!emulator.setConfig(cfg) || !sidEmuInitializeSong(emulator, tune, song)) return result;
    constexpr unsigned outFrames = 2048;
    std::vector<int16_t> raw(outFrames * settings.oversampling * 2U);
    std::vector<int16_t> stereo(outFrames * 2U);
    ConfigurableDownsampler decimator(settings);
    for (unsigned block = 0; block < 3; ++block) {
        if (block == 0 && detect) {
            result.compatibility = FillFirstSidBlockWithCompatibility(
                emulator, tune, cfg, song, raw.data(), outFrames * settings.oversampling);
            if (result.compatibility == SidMemoryModeResult::RestoreFailed) return result;
        } else {
            sidEmuFillBuffer(emulator, tune, raw.data(),
                             static_cast<udword>(raw.size() * sizeof(int16_t)));
        }
        if (decimator.Process(raw.data(), outFrames * settings.oversampling,
                              stereo.data()) != outFrames) return result;
        result.pcm.insert(result.pcm.end(), stereo.begin(), stereo.end());
    }
    result.loaded = true;
    return result;
}

std::uint64_t Activity(const std::vector<int16_t>& pcm) {
    std::uint64_t sum = 0;
    for (const int16_t value : pcm) sum += static_cast<unsigned>(std::abs(int(value)));
    return sum;
}
} // namespace

int main() {
    unsigned checks = 0;
    for (const unsigned rate : {44100u, 48000u}) {
        for (const unsigned oversampling : {2u, 4u, 8u}) {
            const AudioSettings settings{rate, oversampling};
            const PcmCapture before = Capture("WIZBALL.DAT", settings, false);
            const PcmCapture after = Capture("WIZBALL.DAT", settings, true);
            if (!before.loaded || !after.loaded || Activity(before.pcm) != 0 ||
                Activity(after.pcm) == 0 ||
                after.compatibility != SidMemoryModeResult::TransparentRom) {
                std::cerr << "WIZBALL.DAT compatibility failure " << rate << '/' << oversampling << '\n';
                return 1;
            }
            ++checks;
            for (const char* control : {"Commando.sid", "Lightforce.sid", "Commando_PSID.dat"}) {
                const PcmCapture oldPcm = Capture(control, settings, false);
                const PcmCapture newPcm = Capture(control, settings, true);
                if (!oldPcm.loaded || !newPcm.loaded || Activity(oldPcm.pcm) == 0 ||
                    oldPcm.pcm != newPcm.pcm ||
                    newPcm.compatibility != SidMemoryModeResult::Original) {
                    std::cerr << "SID/DAT PCM regression " << control << " " << rate
                              << '/' << oversampling << '\n';
                    return 2;
                }
                ++checks;
            }
        }
    }
    std::cout << "SID memory-compatibility regression passed: " << checks
              << " checks (Wizball output; previous SID/DAT PCM bit-identical).\n";
}
