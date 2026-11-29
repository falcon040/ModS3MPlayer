#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

// Visualization only: no dependency on Win32 or the audio engine.
namespace spectrum_colors {
struct Rgb { std::uint8_t r, g, b; };
struct Profile { Rgb low, high, baseline; };
inline constexpr std::array<Profile, 10> kProfiles{{
    {{118,204,193}, {161,189,236}, {183,197,217}}, // Aqua / Ice (original)
    {{126,176,238}, {191,216,247}, {172,196,231}}, // Ocean / Frost
    {{106,201,159}, {188,232,190}, {160,204,177}}, // Mint / Jade
    {{164,141,225}, {219,183,241}, {192,178,222}}, // Violet / Lavender
    {{224,136,179}, {244,193,214}, {211,174,195}}, // Rose / Pearl
    {{223,168,104}, {245,220,156}, {216,193,151}}, // Amber / Gold
    {{229,133,111}, {246,189,157}, {216,168,153}}, // Coral / Peach
    {{139,197,221}, {190,157,232}, {180,183,224}}, // Aurora
    {{168,180,198}, {231,236,245}, {183,197,217}}, // Silver / Ice
    {{155,197,115}, {229,232,163}, {195,213,156}}, // Lime / Champagne
}};
inline constexpr std::uint8_t kBarAlpha = 184;
inline constexpr std::uint8_t kBaselineAlpha = 42;

inline Rgb Interpolate(const Profile& profile, float t) {
    const auto lerp = [t](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>(a + (static_cast<int>(b) - a) * t);
    };
    return {lerp(profile.low.r, profile.high.r), lerp(profile.low.g, profile.high.g),
            lerp(profile.low.b, profile.high.b)};
}

// One step per completed right click inside the active spectrum. A drag out,
// capture loss, or a click on the ordinary scopes must not change the profile.
class Selection {
public:
    std::size_t Index() const { return index_; }
    void SetIndex(std::size_t index) { if (index < kProfiles.size()) index_ = index; pressed_ = false; }
    const Profile& Current() const { return kProfiles[index_]; }
    bool IsPressed() const { return pressed_; }
    bool Begin(bool onSpectrum) {
        if (!onSpectrum || pressed_) return false;
        pressed_ = true;
        return true;
    }
    bool Release(bool onSpectrum) {
        const bool advance = pressed_ && onSpectrum;
        pressed_ = false;
        if (advance) index_ = (index_ + 1) % kProfiles.size();
        return advance;
    }
    void Cancel() { pressed_ = false; }
private:
    std::size_t index_ = 0;
    bool pressed_ = false;
};
} // namespace spectrum_colors
