#pragma once
#include <algorithm>
#include <array>

// UI-only palette. Preserve all original RGB values in Flat Glas and retain
// the original alpha at the GDI+ call site. No audio or visualization state.
namespace ui_theme {
struct Rgb { int r,g,b; };
struct Profile { const wchar_t* name; Rgb offset; };
inline constexpr int kCount=8;
inline constexpr std::array<Profile,kCount> kProfiles{{
    {L"Flat Glas",{0,0,0}},
    {L"Arctic Blue",{-16,1,23}},
    {L"Aqua Mint",{-19,9,8}},
    {L"Amiga Workbench",{0,0,0}},
    {L"Graphite",{-10,-10,-10}},
    {L"Champagne",{13,9,-9}},
    {L"Emerald Glass",{-15,10,-4}},
    {L"Slate Violet",{0,-5,25}}
}};
constexpr bool Valid(int index) { return index>=1 && index<=kCount; }
constexpr int Clamp(int v) { return v<0?0:v>255?255:v; }
constexpr bool Same(Rgb a,Rgb b) { return a.r==b.r&&a.g==b.g&&a.b==b.b; }
constexpr Rgb Blend(Rgb a,Rgb b,int n,int d) {
    return {(a.r*(d-n)+b.r*n+d/2)/d,(a.g*(d-n)+b.g*n+d/2)/d,
            (a.b*(d-n)+b.b*n+d/2)/d};
}
// Workbench-inspired palette: black, blue, white and orange. The existing
// glass alpha/gradients and text contrast are retained. Use orange for
// existing accent roles rather than tinting every light text color orange.
constexpr Rgb AmigaTint(Rgb c) {
    constexpr Rgb black{0,0,0}, blue{0,85,170}, orange{255,136,0}, white{255,255,255};
    if (Same(c,{36,43,57})) return black; // stop glyph on the light button
    if (Same(c,{170,190,219})||Same(c,{155,175,205})||Same(c,{165,180,210})||
        Same(c,{135,157,190})||Same(c,{220,226,238})) return orange;
    const int l=(54*c.r+183*c.g+19*c.b+128)/256;
    if(l<=48) return Blend(black,blue,l,48);
    if(l<=100) return Blend(blue,{36,111,190},l-48,52);
    if(l<=230) return Blend({36,111,190},white,l-100,130);
    return white;
}
constexpr Rgb Tint(int index,Rgb c) {
    if(!Valid(index)||index==1) return c;
    if(index==4) return AmigaTint(c);
    const auto offset=kProfiles[index-1].offset;
    const int l=(54*c.r+183*c.g+19*c.b+128)/256;
    // Desaturate the original steel-blue palette; tint midtones most,
    // keeping shadows dark and highlights legible. White remains white.
    const int strength=std::min(100,std::min(l*3,(255-l)*3));
    return {Clamp(l+(c.r-l)/5+offset.r*strength/100),
            Clamp(l+(c.g-l)/5+offset.g*strength/100),
            Clamp(l+(c.b-l)/5+offset.b*strength/100)};
}
} // namespace ui_theme
