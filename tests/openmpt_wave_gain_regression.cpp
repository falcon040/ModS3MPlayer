// Directly test the OpenMPT oscilloscope-only fixed-point conversion.
// This must never affect the audible stereo samples or other tracker channels.
#include "common/stdafx.h"
#include "lite/lite_scope.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    std::array<std::int16_t, 4 * 4> scope{};
    OpenMPTLiteScope::Capture capture{scope.data(), 4, 0};
    using sample = OpenMPT::mixsample_t;
    constexpr std::array<sample, 8> silence{};
    constexpr std::array<sample, 8> moderate{{4096, 4096, -8192, -8192,
                                                0, 0, 12288, 4096}};
    capture.Record(2, silence.data(), moderate.data(), 4);
    assert(scope[0 * 4 + 2] == 2);
    assert(scope[1 * 4 + 2] == -4);
    assert(scope[2 * 4 + 2] == 0);
    assert(scope[3 * 4 + 2] == 4);
    for (std::size_t frame = 0; frame < 4; ++frame)
        for (std::size_t chan = 0; chan < 4; ++chan)
            if (chan != 2) assert(scope[frame * 4 + chan] == 0);
    constexpr std::array<sample, 8> loud{{1073741824,1073741824,
                                         -1073741824,-1073741824,0,0,0,0}};
    capture.Record(1, silence.data(), loud.data(), 4);
    assert(scope[0 * 4 + 1] == 32767);
    assert(scope[1 * 4 + 1] == -32768);
    std::cout << "OpenMPT waveform gain, isolation and saturation OK\n";
}
