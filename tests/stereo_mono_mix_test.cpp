#include "../src/stereo_mono_mix.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>

using Buf = std::array<char, 4>;
static Buf frame(int16_t l, int16_t r) {
    auto a = static_cast<uint16_t>(l), b = static_cast<uint16_t>(r);
    return Buf{static_cast<char>(a),static_cast<char>(a >> 8),
               static_cast<char>(b),static_cast<char>(b >> 8)};
}
static int16_t sample(const Buf& b, int idx) {
    int i = idx * 2;
    auto u = static_cast<uint16_t>(static_cast<unsigned char>(b[i]) |
              (static_cast<uint16_t>(static_cast<unsigned char>(b[i+1])) << 8));
    return static_cast<int16_t>(u);
}
int main() {
    const auto input = frame(3000, 0);
    auto untouched = input;
    stereo_mono_mix::Apply(untouched.data(), untouched.size(), 0);
    assert(untouched == input);
    auto half = input;
    stereo_mono_mix::Apply(half.data(), half.size(), 50);
    assert(sample(half, 0) == 2000 && sample(half, 1) == 1000);
    auto mono = input;
    stereo_mono_mix::Apply(mono.data(), mono.size(), 100);
    assert(sample(mono, 0) == 1500 && sample(mono, 1) == 1500);
    auto mono2 = frame(-32768,32767);
    stereo_mono_mix::Apply(mono2.data(), mono2.size(), 100);
    assert(sample(mono2,0) == sample(mono2,1));
    auto quiet = frame(-32768,-32768);
    stereo_mono_mix::Apply(quiet.data(), quiet.size(), 100);
    assert(sample(quiet,0) == -32768 && sample(quiet,1) == -32768);
    // 50% matches (L+0.5R)/(1.5) and its mirror.
    auto mixed = frame(3000, -3000);
    stereo_mono_mix::Apply(mixed.data(), mixed.size(), 50);
    assert(sample(mixed,0) == 1000 && sample(mixed,1) == -1000);
    // Left/right are identical for 100% mono regardless of input.
    for (int l = -32768; l <= 32767; l += 533) {
        for (int r = -32768; r <= 32767; r += 911) {
            auto a = frame(static_cast<int16_t>(l), static_cast<int16_t>(r));
            stereo_mono_mix::Apply(a.data(),a.size(),100);
            assert(sample(a,0) == sample(a,1));
        }
    }
    std::puts("Stereo/mono mixing tests: OK");
}
