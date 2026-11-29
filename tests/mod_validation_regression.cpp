#include "mod_validation.h"

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
void SetBe16(std::vector<uint8_t>& bytes, size_t offset, unsigned value) {
    bytes.at(offset) = static_cast<uint8_t>(value >> 8);
    bytes.at(offset + 1) = static_cast<uint8_t>(value & 255);
}

std::vector<uint8_t> MakeMod() {
    std::vector<uint8_t> bytes(1084 + 1024 + 64, 0);
    bytes[950] = 1;
    bytes[951] = 127;
    bytes[1080] = 'M'; bytes[1081] = '.';
    bytes[1082] = 'K'; bytes[1083] = '.';
    SetBe16(bytes, 20 + 22, 32); // First 64-byte sample (length in words).
    bytes[1084 + 1024] = 11;
    return bytes;
}

bool Check(const std::vector<uint8_t>& source, bool expectValid,
           size_t expectedSize = 0) {
    auto bytes = source;
    std::wstring error;
    const bool accepted = mod::ValidateAndNormalize(bytes, false, 4, error);
    if (accepted != expectValid || (accepted && expectedSize && bytes.size() != expectedSize)) {
        std::wcerr << L"Mismatch: " << error << L" size " << bytes.size() << '\n';
        return false;
    }
    if (accepted && bytes != source) {
        for (size_t i = source.size(); i < bytes.size(); ++i)
            if (bytes[i] != 0) return false;
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    const auto full = MakeMod();
    if (!Check(full, true, full.size())) return 1;
    for (size_t missing = 1; missing <= 16; ++missing) {
        auto shortMod = full;
        shortMod.resize(full.size() - missing);
        if (!Check(shortMod, true, full.size())) return 2;
    }
    auto badSample = full;
    badSample.resize(full.size() - 17);
    if (!Check(badSample, false)) return 3;
    auto badPattern = full;
    badPattern.resize(1084 + 900);
    if (!Check(badPattern, false)) return 4;
    auto badLoop = full;
    SetBe16(badLoop, 20 + 26, 40);
    SetBe16(badLoop, 20 + 28, 6);
    if (!Check(badLoop, false)) return 5;
    if (argc >= 2) {
        std::ifstream f(std::filesystem::u8path(argv[1]), std::ios::binary);
        if (!f) return 6;
        const std::vector<uint8_t> source{
            std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
        if (!Check(source, true, source.size() + 6)) return 7;
        std::vector<uint8_t> normalized = source;
        std::wstring error;
        if (!mod::ValidateAndNormalize(normalized, false, 4, error)) return 8;
        std::ofstream o("/tmp/beast2end_normalized.mod", std::ios::binary);
        o.write(reinterpret_cast<const char*>(normalized.data()),
                static_cast<std::streamsize>(normalized.size()));
        if (!o) return 9;
    }
    std::cout << "MOD validator: all regression cases passed\n";
}
