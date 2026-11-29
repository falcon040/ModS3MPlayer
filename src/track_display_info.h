#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <system_error>

namespace trackdisplay {
// Report the module's voices, not the two channels used by Windows waveOut.
inline unsigned TrackerChannels(const std::filesystem::path& path, bool s3m) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return 0;
    if (s3m) {
        std::array<unsigned char, 96> header{};
        if (!input.read(reinterpret_cast<char*>(header.data()), header.size()) ||
            header[0x2c] != 'S' || header[0x2d] != 'C' ||
            header[0x2e] != 'R' || header[0x2f] != 'M') return 0;
        // S3M channel settings 0..15 are PCM, 16..31 are AdLib/FM and
        // >=32 are disabled. This player supports PCM S3M channels only.
        unsigned count = 0;
        for (unsigned i = 0; i < 32; ++i)
            if (header[0x40 + i] < 16) ++count;
        return count;
    }
    // The original libnspmod mixer handles 4-voice and #CHN/##CH tracker
    // variants. A 15-instrument MOD has no signature and also uses 4 voices.
    input.seekg(1080, std::ios::beg);
    std::array<char, 4> tag{};
    if (!input.read(tag.data(), tag.size())) return 4;
    if (tag[0] >= '0' && tag[0] <= '9' && tag[1] >= '0' &&
        tag[1] <= '9' && tag[2] == 'C' && tag[3] == 'H')
        return std::clamp<unsigned>((tag[0] - '0') * 10 + tag[1] - '0', 1, 4);
    if (tag[0] >= '0' && tag[0] <= '9' && tag[1] == 'C' &&
        tag[2] == 'H' && tag[3] == 'N')
        return std::clamp<unsigned>(tag[0] - '0', 1, 4);
    return 4;
}

inline unsigned TrackerChannelsMemory(const std::vector<uint8_t>& bytes, bool s3m) {
    if (s3m) {
        if (bytes.size() < 96 || bytes[0x2c] != 'S' || bytes[0x2d] != 'C' ||
            bytes[0x2e] != 'R' || bytes[0x2f] != 'M') return 0;
        unsigned count = 0;
        for (unsigned i = 0; i < 32; ++i) if (bytes[0x40 + i] < 16) ++count;
        return count;
    }
    if (bytes.size() < 1084) return 4;
    const unsigned char* p = bytes.data() + 1080;
    if (p[0] >= '0' && p[0] <= '9' && p[1] >= '0' && p[1] <= '9' &&
        p[2] == 'C' && p[3] == 'H')
        return std::clamp<unsigned>((p[0] - '0') * 10 + p[1] - '0', 1, 4);
    if (p[0] >= '0' && p[0] <= '9' && p[1] == 'C' && p[2] == 'H' && p[3] == 'N')
        return std::clamp<unsigned>(p[0] - '0', 1, 4);
    return 4;
}

inline unsigned XMChannelsMemory(const std::vector<uint8_t>& bytes) {
    // FastTracker II XM header: 17-byte magic, channel count at offset 68.
    if (bytes.size() < 80 ||
        !std::equal(bytes.begin(), bytes.begin() + 17, "Extended Module: ")) return 0;
    const unsigned channels = bytes[68] | (static_cast<unsigned>(bytes[69]) << 8);
    return channels >= 1 && channels <= 127 ? channels : 0;
}

inline unsigned XMChannels(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return 0;
    std::vector<uint8_t> header(80);
    if (!input.read(reinterpret_cast<char*>(header.data()),
                    static_cast<std::streamsize>(header.size()))) return 0;
    return XMChannelsMemory(header);
}

inline std::wstring SizeInKB(const std::filesystem::path& path) {
    std::error_code error;
    const auto bytes = std::filesystem::file_size(path, error);
    if (error) return {};
    // Use KiB-sized Windows file units, rounded up to a whole displayed KB.
    const auto kb = bytes / 1024 + (bytes % 1024 != 0);
    return std::to_wstring(kb) + L" KB";
}
} // namespace trackdisplay
