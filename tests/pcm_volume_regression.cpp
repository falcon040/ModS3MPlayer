#include "../src/pcm_volume.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

namespace {
int Read(const char* b) {
    const int v = static_cast<unsigned char>(b[0]) |
        (static_cast<int>(static_cast<unsigned char>(b[1])) << 8);
    return v < 0x8000 ? v : v - 0x10000;
}
void Write(char* b, int v) {
    const auto u = static_cast<std::uint16_t>(v);
    b[0] = static_cast<char>(u & 255);
    b[1] = static_cast<char>(u >> 8);
}
}
int main() {
    std::array<char, 12> b{};
    Write(b.data() + 0, -32768);
    Write(b.data() + 2, 32767);
    Write(b.data() + 4, -15000);
    Write(b.data() + 6, 15000);
    Write(b.data() + 8, 1);
    Write(b.data() + 10, -1);
    const auto original = b;
    pcm_volume::Apply(b.data(), b.size(), 100);
    assert(b == original); // exactly identical PCM at unity gain

    pcm_volume::Apply(b.data(), b.size(), 120);
    assert(Read(b.data()) == -32768); // boost saturates safely
    assert(Read(b.data() + 2) == 32767);
    assert(Read(b.data() + 4) == -18000);
    assert(Read(b.data() + 6) == 18000);
    assert(Read(b.data() + 8) == 1);
    assert(Read(b.data() + 10) == -1);

    b = original;
    pcm_volume::Apply(b.data(), b.size(), 50);
    assert(Read(b.data()) == -16384);
    assert(Read(b.data() + 2) == 16384);
    assert(Read(b.data() + 4) == -7500);
    assert(Read(b.data() + 6) == 7500);

    pcm_volume::Apply(b.data(), b.size(), 0);
    for (char v : b) assert(v == 0);
    b = original;
    pcm_volume::Apply(b.data(), b.size(), -100);
    for (char v : b) assert(v == 0);
    b = original;
    pcm_volume::Apply(b.data(), b.size(), 500);
    assert(Read(b.data() + 4) == -18000); // percent clamped to 120

    // Entire 16-bit sample domain, both positive and negative, and partial bytes.
    for (int v = -32768; v <= 32767; ++v) {
        char sample[2]{};
        Write(sample, v);
        pcm_volume::Apply(sample, 2, 120);
        const int out = Read(sample);
        assert(out >= -32768 && out <= 32767);
        if (v >= 0) assert(out >= v);
        else assert(out <= v);
    }
    char partial[3] = {1, 2, 99};
    pcm_volume::Apply(partial, 3, 40);
    assert(partial[2] == 99);
    std::cout << "PCM volume regression passed (0..120%, clipping, transparency)\n";
}
