#include "mod_validation.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace {
constexpr size_t kTrailingSampleTolerance = 16; // bytes, not samples

uint16_t Be16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<unsigned>(p[0]) << 8) | p[1]);
}
} // namespace

namespace mod {
bool ValidateAndNormalize(std::vector<uint8_t>& bytes, bool old15,
                          int channels, std::wstring& error) {
    const size_t size = bytes.size();
    const size_t instruments = old15 ? 15 : 31;
    const size_t orderOffset = 20 + 30 * instruments;
    const size_t patternOffset = orderOffset + 130 + (old15 ? 0 : 4);
    if (size < patternOffset || channels < 1 || channels > 32) {
        error = L"Ungültiger MOD-Header oder Kanalanzahl.";
        return false;
    }
    const unsigned orders = bytes[orderOffset];
    if (!orders || orders > 128) {
        error = L"Die MOD-Datei enthält keine gültige Abspielliste.";
        return false;
    }
    unsigned maxPattern = 0;
    for (unsigned i = 0; i < orders; ++i) {
        const unsigned pattern = bytes[orderOffset + 2 + i];
        if (pattern > 127) {
            error = L"Ungültiger MOD-Patternindex.";
            return false;
        }
        maxPattern = std::max(maxPattern, pattern);
    }
    const size_t patternBytes = static_cast<size_t>(maxPattern + 1) * 64 * static_cast<size_t>(channels) * 4;
    if (patternBytes > size - patternOffset) {
        error = L"Die MOD-Datei ist beschädigt oder abgeschnitten (Pattern).";
        return false;
    }

    size_t sampleBytes = 0;
    for (size_t i = 0; i < instruments; ++i) {
        const size_t offset = 20 + 30 * i;
        const size_t len = static_cast<size_t>(Be16(&bytes[offset + 22])) * 2;
        const size_t loopStart = static_cast<size_t>(Be16(&bytes[offset + 26])) *
                                 (old15 ? 1 : 2);
        const size_t loopLen = static_cast<size_t>(Be16(&bytes[offset + 28])) *
                               (old15 ? 1 : 2);
        if (loopLen > 2 && (loopStart > len || loopLen > len - loopStart)) {
            error = L"Eine MOD-Sample-Schleife ist ungültig.";
            return false;
        }
        sampleBytes += len;
    }

    const size_t availableSampleBytes = size - patternOffset - patternBytes;
    if (sampleBytes > availableSampleBytes) {
        const size_t missing = sampleBytes - availableSampleBytes;
        // Some original tracker files omit a few padding bytes at the very
        // end of their last sample. Never read past the file: fill only these
        // few trailing bytes with silence in the in-memory copy.
        // Larger truncations and missing patterns remain invalid.
        if (missing > kTrailingSampleTolerance) {
            error = L"Die MOD-Datei enthält unvollständige Sample-Daten.";
            return false;
        }
        bytes.resize(size + missing, uint8_t{0});
    }
    return true;
}
} // namespace mod
