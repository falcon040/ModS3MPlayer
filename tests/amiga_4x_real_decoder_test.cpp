// Portable integration with a real Future Composer tune and libtfmxaudiodecoder.
// Build from project root, linking all fc/*.cpp (including subdirectories).
#include "../src/amiga_oversampling.h"
#include "../fc/tfmxaudiodecoder.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<char> data((std::istreambuf_iterator<char>(file)),
                                  std::istreambuf_iterator<char>());
    assert(data.size() > 16);
    std::unique_ptr<void, void (*)(void*)> dec(tfmxdec_new(), tfmxdec_delete);
    assert(dec != nullptr);
    assert(tfmxdec_init(dec.get(), const_cast<char*>(data.data()),
                        static_cast<uint32_t>(data.size()), 0) == 1);
    tfmxdec_mixer_init(dec.get(), Amiga4xDownsampler::kMixerRate, 16, 2, 0, 75);
    tfmxdec_set_loop_mode(dec.get(), 0);
    Amiga4xDownsampler converter;
    std::array<int16_t, 4096 * 2> high{};
    std::array<int16_t, 1024 * 2> low{};
    uint64_t outputFrames = 0;
    uint64_t nonzeroSamples = 0;
    for (unsigned block = 0; block < 250 && !tfmxdec_song_end(dec.get()); ++block) {
        tfmxdec_buffer_fill(dec.get(), high.data(), static_cast<uint32_t>(high.size() * sizeof(int16_t)));
        const size_t got = converter.Process(high.data(), high.size() / 2, low.data());
        assert(got == 1024);
        outputFrames += got;
        for (int16_t value : low) if (value != 0) ++nonzeroSamples;
    }
    assert(outputFrames >= 44100);
    assert(nonzeroSamples > 300);
    std::printf("Real Amiga decoder 4x OK: %s, %llu frames at 44100Hz, %llu nonzero samples\n",
                argv[1], static_cast<unsigned long long>(outputFrames),
                static_cast<unsigned long long>(nonzeroSamples));
}
