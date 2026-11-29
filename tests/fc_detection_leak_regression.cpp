// Linux GCC standalone regression; run from the project root:
// g++ -std=c++17 -O1 -g -fsanitize=address,leak -fno-omit-frame-pointer -no-pie -Ifc tests/fc_detection_leak_regression.cpp $(find fc -name '*.cpp') -o /tmp/fc_detection_test
// ASAN_OPTIONS=detect_leaks=1 /tmp/fc_detection_test
#include "../fc/tfmxaudiodecoder.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
static std::vector<char> readFile(const char* path) {
    std::ifstream file(path, std::ios::binary);
    std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    assert(!data.empty());
    return data;
}
int main() {
    auto mod = readFile("examples/test.mod");
    std::array<char, 512> unknown{};
    auto fc = readFile("examples/Chambers of Shaolin - test of balance - repaired.fc");
    std::unique_ptr<void, void(*)(void*)> dec(tfmxdec_new(), tfmxdec_delete);
    assert(dec);
    for (int i = 0; i < 1000; ++i) {
        assert(!tfmxdec_detect(dec.get(), mod.data(), static_cast<uint32_t>(mod.size())));
        assert(!tfmxdec_detect(dec.get(), unknown.data(), static_cast<uint32_t>(unknown.size())));
        assert(tfmxdec_detect(dec.get(), fc.data(), static_cast<uint32_t>(fc.size())));
    }
    std::printf("Detection: 2000 rejected inputs and 1000 accepted FC inputs OK (%s / %s)\n", tfmxdec_format_id(dec.get()), tfmxdec_format_name(dec.get()));
    const char* paths[] = {
        "examples/Chambers of Shaolin - test of balance - repaired.fc",
        "examples/Chambers of Shaolin - test of fire - repaired.fc",
        "examples/Chambers of Shaolin - test of the stick - repaired.fc",
        "examples/Chambers of Shaolin - trapped in china - repaired.fc"
    };
    for (const auto* path : paths) {
        auto data = readFile(path);
        for (int rate : {88200, 96000, 176400, 192000, 352800, 384000}) {
            std::unique_ptr<void, void(*)(void*)> player(tfmxdec_new(), tfmxdec_delete);
            assert(player);
            assert(tfmxdec_detect(player.get(), data.data(), static_cast<uint32_t>(data.size())));
            assert(tfmxdec_init(player.get(), data.data(), static_cast<uint32_t>(data.size()), 0));
            tfmxdec_mixer_init(player.get(), rate, 16, 2, 0, 75);
            tfmxdec_set_loop_mode(player.get(), 0);
            std::array<int16_t, 4096> pcm{};
            uint64_t hash = UINT64_C(14695981039346656037);
            size_t active = 0;
            for (int block = 0; block < 32 && !tfmxdec_song_end(player.get()); ++block) {
                tfmxdec_buffer_fill(player.get(), pcm.data(), static_cast<uint32_t>(sizeof(pcm)));
                for (int16_t sample : pcm) {
                    active += sample != 0;
                    hash ^= static_cast<uint16_t>(sample);
                    hash *= UINT64_C(1099511628211);
                }
            }
            assert(active > 0);
            std::printf("PCM %s | %d Hz | %zu nonzero | %016llx\n", path, rate, active, static_cast<unsigned long long>(hash));
        }
    }
}
