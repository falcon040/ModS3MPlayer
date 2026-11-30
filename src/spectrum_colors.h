#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// Visualization only: no dependency on Win32 or the audio engine.
namespace spectrum_colors {
struct Rgb { std::uint8_t r, g, b; };
struct Profile { Rgb low, high, baseline; };
inline constexpr std::array<Profile, 44> kProfiles{{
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
    {{222,86,102}, {255,156,163}, {223,151,157}}, // Ruby / Blush
    {{83,167,235}, {117,217,252}, {143,187,225}}, // Azure / Sky
    {{76,190,106}, {149,241,132}, {146,207,151}}, // Emerald / Spring
    {{239,142,65}, {255,205,110}, {227,177,125}}, // Tangerine / Honey
    {{197,94,216}, {247,165,241}, {215,153,221}}, // Orchid / Magenta
    {{208,208,208}, {255,255,255}, {210,210,210}}, // White / Platinum
    {{174,35,55}, {237,80,89}, {199,105,115}}, // 16 Scarlet
    {{228,111,127}, {255,179,184}, {225,160,167}}, // 17 Strawberry
    {{242,172,177}, {255,222,224}, {230,197,201}}, // 18 Pale rose red
    {{185,78,24}, {245,142,62}, {207,134,97}}, // 19 Burnt orange
    {{246,174,128}, {255,224,182}, {230,191,155}}, // 20 Apricot
    {{173,127,20}, {237,186,52}, {198,170,94}}, // 21 Ochre
    {{231,181,34}, {255,227,90}, {221,197,113}}, // 22 Sunflower
    {{240,215,120}, {255,248,193}, {229,217,164}}, // 23 Butter yellow
    {{104,142,22}, {164,203,65}, {148,176,99}}, // 24 Olive lime
    {{147,193,37}, {208,241,92}, {179,210,112}}, // 25 Bright lime
    {{193,224,142}, {239,250,203}, {210,229,171}}, // 26 Pale lime
    {{25,129,76}, {83,192,113}, {104,168,127}}, // 27 Forest green
    {{150,219,174}, {213,250,212}, {179,220,188}}, // 28 Pale mint
    {{25,132,126}, {70,196,180}, {103,176,169}}, // 29 Deep teal
    {{45,185,163}, {121,234,210}, {116,203,187}}, // 30 Turquoise
    {{160,222,213}, {220,251,246}, {187,228,223}}, // 31 Sea foam
    {{27,126,160}, {65,195,224}, {103,177,198}}, // 32 Deep cyan
    {{38,180,212}, {112,236,247}, {122,208,222}}, // 33 Electric cyan
    {{100,200,222}, {169,237,248}, {154,218,233}}, // 34 Glacier cyan
    {{177,229,238}, {230,253,255}, {201,236,241}}, // 35 Pale cyan
    {{44,91,190}, {95,151,244}, {112,150,213}}, // 36 Royal blue
    {{168,198,242}, {221,239,255}, {193,215,244}}, // 37 Powder blue
    {{98,63,185}, {166,116,236}, {151,130,209}}, // 38 Deep violet
    {{135,92,213}, {199,151,251}, {174,149,229}}, // 39 Amethyst
    {{151,44,132}, {221,97,200}, {183,117,174}}, // 40 Fuchsia
    {{236,170,222}, {255,222,247}, {232,196,226}}, // 41 Pale pink
    {{100,106,118}, {160,170,183}, {136,145,158}}, // 42 Graphite
    {{143,147,153}, {202,207,213}, {173,178,185}}, // 43 Steel gray
}};
inline constexpr int kColumns = 11, kRows = 4;
// Visual order is independent of persistent profile IDs. Keep 0..15 stable.
// Each column is a color family, from saturated/darker to lighter shades.
inline constexpr std::array<int, kColumns * kRows> kPaletteOrder{{
    16, 19, 21, 24, 27, 29, 32, 36, 38, 40, 42,
    10, 13, 22, 25, 12, 30, 33, 11, 39, 14, 43,
    17,  6,  5,  9,  2,  0, 34,  1,  3,  4,  8,
    18, 20, 23, 26, 28, 31, 35, 37,  7, 41, 15,
}};
static_assert(kProfiles.size() == kColumns * kRows);
inline constexpr bool ValidPaletteOrder() {
    std::array<bool, kProfiles.size()> seen{};
    for (int id : kPaletteOrder) {
        if (id < 0 || id >= static_cast<int>(seen.size()) || seen[id]) return false;
        seen[id] = true;
    }
    return true;
}
static_assert(ValidPaletteOrder(), "Each profile must appear exactly once");
inline constexpr std::uint8_t kBarAlpha = 184;
inline constexpr std::uint8_t kBaselineAlpha = 42;

inline Rgb Interpolate(const Profile& profile, float t) {
    const auto lerp = [t](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>(a + (static_cast<int>(b) - a) * t);
    };
    return {lerp(profile.low.r, profile.high.r), lerp(profile.low.g, profile.high.g),
            lerp(profile.low.b, profile.high.b)};
}

// Round inward so even fractional UI scales cannot paint outside the spectrum.
struct Bounds { int left, top, right, bottom; };
inline Bounds ClientBounds(Bounds logical, int width, int height, int designWidth, int designHeight) {
    return {(logical.left * width + designWidth - 1) / designWidth,
            (logical.top * height + designHeight - 1) / designHeight,
            logical.right * width / designWidth, logical.bottom * height / designHeight};
}

// Integer boundaries partition the entire spectrum rectangle with no gaps.
// Individual cell sizes can differ by one pixel at fractional UI scales.
inline Bounds TileBounds(Bounds area, int tile) {
    const int col = tile % kColumns, row = tile / kColumns;
    const int width = area.right - area.left, height = area.bottom - area.top;
    return {area.left + col * width / kColumns, area.top + row * height / kRows,
            area.left + (col + 1) * width / kColumns, area.top + (row + 1) * height / kRows};
}

// Full-width 11x4 grid, with selection returned as a persistent profile ID.
class Selection {
public:
    std::size_t Index() const { return index_; }
    void SetIndex(std::size_t index) { if (index < kProfiles.size()) index_ = index; Cancel(); }
    const Profile& Current() const { return kProfiles[index_]; }
    bool IsPressed() const { return pressed_; }
    Bounds Tile(int tile) const { return TileBounds(area_, tile); }
    int Hover() const { return hover_; }
    int Hit(int x, int y) const {
        if (!pressed_ || x < area_.left || y < area_.top ||
            x >= area_.right || y >= area_.bottom) return -1;
        // Inverse of the floor-rounded boundaries in TileBounds.
        const int col = ((x - area_.left + 1) * kColumns - 1) / (area_.right - area_.left);
        const int row = ((y - area_.top + 1) * kRows - 1) / (area_.bottom - area_.top);
        return kPaletteOrder[row * kColumns + col];
    }
    bool Begin(bool onSpectrum, int x, int y, Bounds area) {
        if (!onSpectrum || pressed_) return false;
        const int width = area.right - area.left, height = area.bottom - area.top;
        if (width / kColumns < 3 || height / kRows < 3) return false;
        area_ = area;
        startX_ = x; startY_ = y; moved_ = false;
        pressed_ = true;
        hover_ = -1;
        return true;
    }
    bool Move(int x, int y) {
        if (!pressed_) return false;
        moved_ = moved_ || x != startX_ || y != startY_;
        if (!moved_) return false;
        const int next = Hit(x, y);
        if (next == hover_) return false;
        hover_ = next;
        return true;
    }
    bool Release(int x, int y) {
        const int selected = (moved_ || x != startX_ || y != startY_) ? Hit(x, y) : -1;
        Cancel();
        if (selected < 0) return false;
        index_ = static_cast<std::size_t>(selected);
        return true;
    }
    void Cancel() { pressed_ = false; hover_ = -1; }
private:
    std::size_t index_ = 0;
    bool pressed_ = false;
    Bounds area_{};
    int hover_ = -1;
    int startX_ = 0, startY_ = 0;
    bool moved_ = false;
};
} // namespace spectrum_colors
