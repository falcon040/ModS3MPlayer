#include "s3m_validation.h"
#include <cstddef>
#include <cstdint>

namespace {
uint16_t Read16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}
uint32_t Read32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

// A pattern represents exactly 64 rows. Reject overlong cell records,
// invalid note / instrument indices and events after the 64th row.
bool CheckPattern(const std::vector<uint8_t>& bytes, size_t begin, size_t end,
                  size_t instrumentCount, unsigned& rows) {
    if (begin > end || end > bytes.size()) return false;
    size_t position = begin;
    unsigned row = 0;
    while (position < end) {
        const uint8_t token = bytes[position++];
        if (!token) {
            if (++row > 64) return false;
            continue;
        }
        if (row >= 64) return false;
        const size_t required = ((token & 0x20) ? 2 : 0) +
                                ((token & 0x40) ? 1 : 0) +
                                ((token & 0x80) ? 2 : 0);
        if (required > end - position) return false;
        if (token & 0x20) {
            const unsigned note = bytes[position];
            const unsigned instrument = bytes[position + 1];
            if (instrument > instrumentCount ||
                (note != 254 && note != 255 &&
                 ((note >> 4) > 7 || (note & 0x0f) > 11))) return false;
        }
        position += required;
    }
    // Some old trackers omit trailing empty rows; clearPattern() already
    // supplies empty note cells for them. Prefer a complete 64-row parse when
    // deciding which packed-length convention applies.
    rows = row;
    return true;
}
} // namespace

namespace s3m {
bool ValidateAndNormalize(std::vector<uint8_t>& bytes, std::wstring& error) {
    const size_t size = bytes.size();
    if (size < 0x60 || bytes[0x2c] != 'S' || bytes[0x2d] != 'C' ||
        bytes[0x2e] != 'R' || bytes[0x2f] != 'M') {
        error = L"Ungültiger S3M-Header.";
        return false;
    }
    const size_t orderCount = Read16(&bytes[0x20]);
    const size_t instrumentCount = Read16(&bytes[0x22]);
    const size_t patternCount = Read16(&bytes[0x24]);
    if (!orderCount || orderCount > 256 || instrumentCount > 255 ||
        !patternCount || patternCount > 256 ||
        orderCount + 2 * (instrumentCount + patternCount) > size - 0x60) {
        error = L"Die S3M-Datei hat ungültige Tabellen.";
        return false;
    }
    const size_t orderBase = 0x60;
    const size_t insBase = orderBase + orderCount;
    const size_t patBase = insBase + instrumentCount * 2;
    if (bytes[0x35] == 252 && patBase + patternCount * 2 + 32 > size) {
        error = L"Die S3M-Panning-Tabelle ist abgeschnitten.";
        return false;
    }
    for (size_t i = 0; i < orderCount; ++i) {
        const unsigned order = bytes[orderBase + i];
        if (order < 254 && order >= patternCount) {
            error = L"Die S3M-Abspielliste enthält einen ungültigen Patternindex.";
            return false;
        }
    }
    for (size_t i = 0; i < instrumentCount; ++i) {
        const size_t paragraph = Read16(&bytes[insBase + 2 * i]);
        if (!paragraph) continue;
        const size_t offset = paragraph * 16;
        if (offset > size || 0x50 > size - offset) {
            error = L"Ein S3M-Instrument zeigt außerhalb der Datei.";
            return false;
        }
        const uint8_t* ins = &bytes[offset];
        if (ins[0] == 0) continue;
        if (ins[0] != 1) {
            error = L"FM-/AdLib-Instrumente werden von diesem S3M-Mixer nicht unterstützt.";
            return false;
        }
        const uint8_t flags = ins[0x1f];
        const uint8_t pack = ins[0x1e];
        if ((flags & ~0x07) || pack != 0) {
            error = L"Nicht unterstützte S3M-Sample-Kompression oder Flags.";
            return false;
        }
        const size_t length = Read32(ins + 0x10);
        const size_t loopStart = Read32(ins + 0x14);
        const size_t loopEnd = Read32(ins + 0x18);
        const size_t segment = (static_cast<size_t>(ins[0x0d]) << 16) | Read16(ins + 0x0e);
        const size_t sampleOffset = segment * 16;
        const size_t bytesPerFrame = ((flags & 0x04) ? 2 : 1) * ((flags & 0x02) ? 2 : 1);
        if (sampleOffset > size || length > (size - sampleOffset) / bytesPerFrame ||
            ((flags & 1) && (loopEnd > length || loopStart >= loopEnd))) {
            error = L"Die S3M-Sample-Daten sind beschädigt oder abgeschnitten.";
            return false;
        }
    }
    for (size_t i = 0; i < patternCount; ++i) {
        const size_t paragraph = Read16(&bytes[patBase + 2 * i]);
        if (!paragraph) continue;
        const size_t offset = paragraph * 16;
        if (offset > size || size - offset < 2) {
            error = L"Ein S3M-Pattern zeigt außerhalb der Datei.";
            return false;
        }
        const size_t packedLength = Read16(&bytes[offset]);
        if (packedLength < 2 || packedLength > size - offset) {
            error = L"Ein S3M-Pattern ist beschädigt oder abgeschnitten.";
            return false;
        }
        const size_t start = offset + 2;
        unsigned standardRows = 0, alternateRows = 0;
        const bool standardLength = CheckPattern(bytes, start, offset + packedLength,
                                                 instrumentCount, standardRows);

        // Some trackers (including the two Cerror modules) store the count of
        // packed EVENT bytes, excluding the 2-byte length field. Prefer a
        // complete 64-row parse; accept shortened patterns that end cleanly.
        const bool alternateLength = packedLength <= 0xfffd &&
            packedLength + 2 <= size - offset &&
            CheckPattern(bytes, start, offset + packedLength + 2,
                         instrumentCount, alternateRows);
        if (!standardLength && !alternateLength) {
            error = L"Ein S3M-Pattern enthält ungültige oder unvollständige Daten.";
            return false;
        }
        const bool useAlternate = alternateLength &&
            (!standardLength || (standardRows < 64 && alternateRows == 64));
        if (useAlternate) {
            const auto normalized = static_cast<uint16_t>(packedLength + 2);
            bytes[offset] = static_cast<uint8_t>(normalized & 0xff);
            bytes[offset + 1] = static_cast<uint8_t>(normalized >> 8);
        }
    }
    return true;
}
} // namespace s3m
