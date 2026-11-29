// Minimal OpenMPT MOD/S3M regression test. No libopenmpt C API is required.
#include "../third_party/openmpt/lite/lite_codec.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
namespace fs = std::filesystem;
static std::vector<char> Read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
int main(int argc, char** argv) {
    // Optional third module must be a legacy 15-sample SoundTracker MOD (STK/M15).
    // This verifies that our reduced OpenMPT still supports both MOD generations.
    if (argc != 3 && argc != 4) return 1;
    const auto mod = Read(argv[1]);
    const auto s3m = Read(argv[2]);
    const auto m15 = argc == 4 ? Read(argv[3]) : std::vector<char>{};
    if (mod.empty() || s3m.empty() || (argc == 4 && m15.empty())) return 2;
    // Enforce mutually exclusive type entrypoints.
    if (auto* wrong = OpenMPTLiteCreateMOD(s3m.data(), s3m.size(), 44100)) {
        OpenMPTLiteDestroy(wrong); return 3;
    }
    if (auto* wrong = OpenMPTLiteCreateS3M(mod.data(), mod.size(), 44100)) {
        OpenMPTLiteDestroy(wrong); return 4;
    }
    if (!m15.empty()) {
        if (auto* wrong = OpenMPTLiteCreateS3M(m15.data(), m15.size(), 44100)) {
            OpenMPTLiteDestroy(wrong); return 8;
        }
    }
    constexpr std::array<std::uint32_t, 6> rates{{88200, 176400, 352800, 96000, 192000, 384000}};
    for (const std::uint32_t rate : rates) {
        for (int format = 0; format < (m15.empty() ? 2 : 3); ++format) {
            const auto& bytes = format == 2 ? m15 : (format == 1 ? s3m : mod);
            auto* decoded = format == 1
                ? OpenMPTLiteCreateS3M(bytes.data(), bytes.size(), rate)
                : OpenMPTLiteCreateMOD(bytes.data(), bytes.size(), rate);
            if (!decoded) { std::cerr << "load error " << rate << ' ' << format << '\n'; return 5; }
            if (OpenMPTLiteDuration(decoded) <= 0.0) return 6;
            std::vector<int16_t> audio(4096*2);
            std::size_t rendered = 0;
            std::size_t nonzero = 0;
            for (int block = 0; block < 10; ++block) {
                const std::size_t got = OpenMPTLiteRender(decoded, audio.data(), 4096);
                if (got == 0) break;
                rendered += got;
                for (std::size_t i = 0; i < got*2; ++i) if (audio[i]) ++nonzero;
            }
            OpenMPTLiteDestroy(decoded);
            if (rendered == 0 || (format != 0 && nonzero == 0)) return 7;
            std::cout << (format == 2 ? "M15" : (format == 1 ? "S3M" : "MOD")) << ' ' << rate << " Hz: "
                      << rendered << " frames, " << nonzero << " nonzero\n";
        }
    }
    return 0;
}
