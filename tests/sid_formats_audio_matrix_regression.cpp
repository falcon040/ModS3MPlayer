// Regression test for the legacy SID emulator's samplerate guard.
// Covers PSID .sid, PSID .dat and paired SIDPLAY .dat+.sid, in all six
// output-rate/oversampling settings exposed by the player GUI.
// Build from the project root on Linux:
// g++ -std=c++17 -O2 -Isid tests/sid_formats_audio_matrix_regression.cpp \
//   sid/{6510_,6581_,eeconfig,envelope,fformat_,info_,mixing,mus_,player,pp_,psid_,samples,sid_,sidtune}.cpp \
//   -o sid_formats_audio_matrix_regression
// Run: ./sid_formats_audio_matrix_regression

#include "../src/audio_settings.h"
#include "../src/configurable_downsampler.h"
#include "emucfg.h"
#include "sidtune.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
std::vector<ubyte> Load(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

bool CheckFile(const std::filesystem::path& root, const char* fileName, bool paired,
               AudioSettings settings) {
    const auto bytes = Load(root / "examples" / fileName);
    if (bytes.empty()) return false;
    sidTune tune(static_cast<const ubyte*>(nullptr), 0);
    bool loaded = false;
    if (paired) {
        auto companion = Load(root / "examples" / "Commando_Legacy.sid");
        if (companion.empty()) return false;
        const auto size = companion.size();
        companion.push_back(0); // legacy SIDPLAY ASCII parser requires NUL
        loaded = tune.loadPaired(bytes.data(), static_cast<udword>(bytes.size()),
                                 companion.data(), static_cast<udword>(size), true);
    } else {
        loaded = tune.load(bytes.data(), static_cast<udword>(bytes.size()));
    }
    if (!loaded) return false;
    sidTuneInfo info{};
    if (!tune.getInfo(info) || info.songs < 1) return false;

    emuEngine emulator;
    emuConfig cfg{};
    emulator.getConfig(cfg);
    cfg.frequency = settings.MixerRate();
    cfg.bitsPerSample = SIDEMU_16BIT;
    cfg.sampleFormat = SIDEMU_SIGNED_PCM;
    cfg.channels = SIDEMU_STEREO;
    cfg.volumeControl = SIDEMU_FULLPANNING;
    if (!emulator.setConfig(cfg) ||
        !sidEmuInitializeSong(emulator, tune, static_cast<uword>(info.startSong)))
        return false;

    ConfigurableDownsampler filter(settings);
    constexpr unsigned kOutputFrames = 1024;
    const unsigned highFrames = kOutputFrames * settings.oversampling;
    std::vector<int16_t> high(highFrames * 2);
    std::vector<int16_t> output(kOutputFrames * 2);
    std::uint64_t activity = 0;
    for (unsigned block = 0; block < 4; ++block) {
        sidEmuFillBuffer(emulator, tune, high.data(),
            static_cast<udword>(high.size() * sizeof(int16_t)));
        if (filter.Process(high.data(), highFrames, output.data()) != kOutputFrames)
            return false;
        for (int16_t sample : output)
            activity += static_cast<unsigned>(std::abs(static_cast<int>(sample)));
    }
    if (activity == 0) return false;
    std::cout << fileName << " " << settings.sampleRate << "Hz/"
              << settings.oversampling << "x : PCM activity=" << activity << "\n";
    return true;
}
} // namespace

int main(int argc, char** argv) {
    const std::filesystem::path root = argc > 1 ? argv[1] : ".";
    unsigned checks = 0;
    for (unsigned rate : {44100u, 48000u}) {
        for (unsigned oversampling : {2u, 4u, 8u}) {
            const AudioSettings settings{rate, oversampling};
            if (!settings.Valid()) return 1;
            for (auto file : {"Commando.sid", "Lightforce.sid", "Commando_PSID.dat",
                               "Commando_Legacy.dat"}) {
                const bool paired = std::string(file) == "Commando_Legacy.dat";
                if (!CheckFile(root, file, paired, settings)) {
                    std::cerr << "SID/DAT regression: " << file << ", " << rate << "Hz/"
                              << oversampling << "x FAILED\n";
                    return 1;
                }
                ++checks;
            }
        }
    }
    std::cout << "SID/DAT decoder regressions passed: " << checks << "/" << checks << "\n";
    return 0;
}
