#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// Visualization only. Capture a short history of the exact final device samples;
// do not run an FFT on the audio pump or alter its sample data.
namespace spectrum {
constexpr std::size_t kFftSize = 4096;
constexpr std::size_t kBands = 28;
constexpr std::size_t kHistoryFrames = 32768; // six queued blocks + FFT window + margin
constexpr double kPi = 3.14159265358979323846;
struct Snapshot {
    std::array<float, kFftSize * 2> stereo{};
    unsigned rate = 0;
    bool valid = false;
};
using Levels = std::array<float, kBands>;

// Access exclusively under WaveOutSink's existing mutex. Absolute device-frame
// positions include idle blocks, so pauses/underruns do not shift the timebase.
class History {
    std::vector<char> bytes_ = std::vector<char>(kHistoryFrames * 8);
    uint64_t start_ = 0;
public:
    void Reset(uint64_t start) noexcept { start_ = start; }
    void Capture(uint64_t frame, const char* pcm, unsigned count,
                 unsigned frameBytes, bool music) noexcept {
        if (!pcm || (frameBytes != 4 && frameBytes != 8) || count > kHistoryFrames) return;
        const std::size_t offset = static_cast<std::size_t>(frame % kHistoryFrames);
        const std::size_t first = std::min<std::size_t>(count, kHistoryFrames - offset);
        const auto copy = [&](std::size_t dest, std::size_t src, std::size_t n) {
            if (!n) return;
            if (music) std::memcpy(bytes_.data() + dest * frameBytes, pcm + src * frameBytes, n * frameBytes);
            else std::memset(bytes_.data() + dest * frameBytes, 0, n * frameBytes);
        };
        copy(offset, 0, first);
        copy(0, first, count - first);
    }
    Snapshot Read(uint64_t played, uint64_t submitted, unsigned rate, unsigned frameBytes) const noexcept {
        Snapshot out;
        if ((frameBytes != 4 && frameBytes != 8) || !rate) return out;
        const uint64_t end = std::min(played, submitted);
        const uint64_t earliest = std::max(start_, submitted > kHistoryFrames ? submitted - kHistoryFrames : uint64_t{0});
        if (end <= earliest) return out;
        const uint64_t count = std::min<uint64_t>(end - earliest, kFftSize);
        const std::size_t leading = kFftSize - static_cast<std::size_t>(count);
        for (std::size_t i = leading; i < kFftSize; ++i) {
            const auto slot = static_cast<std::size_t>((end - count + i - leading) % kHistoryFrames);
            const char* p = bytes_.data() + slot * frameBytes;
            for (std::size_t ch = 0; ch < 2; ++ch) {
                if (frameBytes == 8) {
                    float v;
                    std::memcpy(&v, p + ch * 4, 4);
                    out.stereo[2*i+ch] = std::isfinite(v) ? v : 0.0f;
                } else {
                    const unsigned u = static_cast<unsigned char>(p[2*ch]) |
                                       (unsigned(static_cast<unsigned char>(p[2*ch+1])) << 8);
                    out.stereo[2*i+ch] = float(u < 32768 ? int(u) : int(u) - 65536) / 32768.0f;
                }
            }
        }
        out.rate = rate;
        out.valid = true;
        return out;
    }
};

// Precompute Hann window, permutation and twiddles once. Two real channels
// packed into one complex FFT; recover their independent powers per bin.
class Analyzer {
    std::array<float, kFftSize> window_{};
    std::array<std::size_t, kFftSize> reverse_{};
    std::array<std::complex<float>, kFftSize / 2> twiddle_{};
    float windowSum_ = 0;
public:
    Analyzer() noexcept {
        for (std::size_t i = 0; i < kFftSize; ++i) {
            window_[i] = float(0.5 - 0.5 * std::cos(2 * kPi * i / (kFftSize - 1)));
            windowSum_ += window_[i];
            std::size_t x = i, r = 0;
            for (std::size_t n = kFftSize; n > 1; n >>= 1) { r = (r << 1) | (x & 1); x >>= 1; }
            reverse_[i] = r;
        }
        for (std::size_t i = 0; i < twiddle_.size(); ++i) {
            const double angle = -2 * kPi * i / kFftSize;
            twiddle_[i] = {float(std::cos(angle)), float(std::sin(angle))};
        }
    }
    static double BandEdge(std::size_t band) noexcept {
        return 60.0 * std::pow(20000.0 / 60.0, double(band) / kBands);
    }
    Levels Measure(const Snapshot& in) const noexcept {
        Levels result{};
        if (!in.valid || !in.rate) return result;
        std::array<std::complex<float>, kFftSize> bins{};
        // Remove each channel's mean so DC is not shown as bass leakage.
        double ml = 0, mr = 0;
        for (std::size_t i = 0; i < kFftSize; ++i) { ml += in.stereo[2*i]; mr += in.stereo[2*i+1]; }
        ml /= kFftSize; mr /= kFftSize;
        for (std::size_t i = 0; i < kFftSize; ++i)
            bins[reverse_[i]] = {float(in.stereo[2*i] - ml) * window_[i],
                                 float(in.stereo[2*i+1] - mr) * window_[i]};
        for (std::size_t len = 2; len <= kFftSize; len <<= 1) {
            const std::size_t half = len / 2, step = kFftSize / len;
            for (std::size_t base = 0; base < kFftSize; base += len)
                for (std::size_t j = 0; j < half; ++j) {
                    const auto a = bins[base+j], b = bins[base+j+half] * twiddle_[j*step];
                    bins[base+j] = a+b; bins[base+j+half] = a-b;
                }
        }
        for (std::size_t band = 0; band < kBands; ++band) {
            const double factor = double(kFftSize) / in.rate;
            const auto first = std::max<std::size_t>(1, static_cast<std::size_t>(std::ceil(BandEdge(band)*factor)));
            const auto last = std::min<std::size_t>(kFftSize/2, static_cast<std::size_t>(std::ceil(BandEdge(band+1)*factor)));
            float peak = 0;
            // |L|^2 + |R|^2 = (|Z[k]|^2 + |Z[-k]|^2)/2. Stereo power
            // average avoids cancellation of genuine opposite-phase stereo.
            for (std::size_t k = first; k < last; ++k)
                peak = std::max(peak, std::norm(bins[k]) + std::norm(bins[kFftSize-k]));
            const float amplitude = std::sqrt(peak) / windowSum_;
            const float db = 20.0f * std::log10(std::max(amplitude, 1.0e-12f));
            result[band] = std::clamp((db + 66.0f) / 66.0f, 0.0f, 1.0f);
        }
        return result;
    }
};
} // namespace spectrum
