// Portable format-validator regression test with synthetic S3M files.
// g++ -std=c++17 -Isrc tests/s3m_validation_regression.cpp src/s3m_validation.cpp -o test_s3m && ./test_s3m
#include "s3m_validation.h"
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
void Write16(std::vector<uint8_t>& b, size_t at, uint16_t value) {
    b[at] = static_cast<uint8_t>(value);
    b[at + 1] = static_cast<uint8_t>(value >> 8);
}
void Write32(std::vector<uint8_t>& b, size_t at, uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) b[at + i] = static_cast<uint8_t>(value >> (8 * i));
}
std::vector<uint8_t> MakeFixture(bool includesHeader, uint8_t flags) {
    std::vector<uint8_t> b(0x340, 0);
    b[0x1d] = 16;
    b[0x2c] = 'S'; b[0x2d] = 'C'; b[0x2e] = 'R'; b[0x2f] = 'M';
    Write16(b, 0x20, 1); Write16(b, 0x22, 1); Write16(b, 0x24, 1);
    b[0x60] = 0;
    Write16(b, 0x61, 0x20); // instrument at 0x200
    Write16(b, 0x63, 0x10); // pattern at 0x100
    Write16(b, 0x100, includesHeader ? 66 : 64);
    // 64 empty row terminators at 0x102-0x141
    b[0x200] = 1;
    Write16(b, 0x20e, 0x30); // sample data at 0x300
    Write32(b, 0x210, 4);    // four sample frames
    b[0x21f] = flags;
    return b;
}
void Expect(bool condition, const char* name) {
    if (!condition) { std::cerr << "FAIL " << name << '\n'; std::exit(1); }
}
}
int main() {
    std::wstring error;
    for (unsigned flags : {0U, 2U, 4U, 6U}) {
        for (bool includes : {false, true}) {
            auto b = MakeFixture(includes, static_cast<uint8_t>(flags));
            Expect(s3m::ValidateAndNormalize(b, error), "valid mono/stereo 8/16-bit");
            Expect(b[0x100] == 66, "normalized packed pattern length");
        }
    }
    {
        auto b = MakeFixture(true, 6);
        b.resize(0x30f); // requires 0x310 bytes for stereo 16-bit
        Expect(!s3m::ValidateAndNormalize(b, error), "truncated stereo sample");
    }
    {
        auto b = MakeFixture(true, 4);
        Write32(b, 0x210, 0xffffffffU);
        Expect(!s3m::ValidateAndNormalize(b, error), "huge 16-bit sample");
    }
    {
        auto b = MakeFixture(true, 1);
        Write32(b, 0x214, 3); Write32(b, 0x218, 3);
        Expect(!s3m::ValidateAndNormalize(b, error), "invalid loop points");
    }
    {
        auto b = MakeFixture(true, 0);
        b[0x21e] = 1;
        Expect(!s3m::ValidateAndNormalize(b, error), "compressed sample rejected");
    }
    std::cout << "S3M format regression tests passed\n";
}
