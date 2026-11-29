#include "spectrum_colors.h"
#include "spectrum_analyzer.h"
#include <cassert>
#include <iostream>
using namespace spectrum_colors;
static bool same(Rgb a, Rgb b) { return a.r==b.r && a.g==b.g && a.b==b.b; }
int main() {
    Selection s;
    assert(kProfiles.size()==10 && s.Index()==0);
    for (std::size_t n=0;n<30;++n) {
        const auto idx=s.Index();
        assert(!s.Begin(false) && !s.Release(true) && s.Index()==idx);
        assert(s.Begin(true)); assert(!s.Begin(true));
        assert(!s.Release(false) && s.Index()==idx);
        assert(s.Begin(true)); s.Cancel(); assert(!s.Release(true) && s.Index()==idx);
        assert(s.Begin(true) && s.Release(true));
        assert(s.Index()==(n+1)%10 && !s.IsPressed());
        assert(!s.Release(true));
    }
    for(std::size_t p=0;p<kProfiles.size();++p) {
        const auto& profile=kProfiles[p];
        assert(same(Interpolate(profile,0),profile.low));
        assert(same(Interpolate(profile,1),profile.high));
        for(std::size_t q=p+1;q<kProfiles.size();++q)
            assert(!same(profile.low,kProfiles[q].low) || !same(profile.high,kProfiles[q].high));
        for(std::size_t i=0;i<spectrum::kBands;++i) {
            float t=float(i)/float(spectrum::kBands-1);
            auto c=Interpolate(profile,t);
            if(p==0) assert(same(c,{static_cast<std::uint8_t>(118+43*t),static_cast<std::uint8_t>(204-15*t),static_cast<std::uint8_t>(193+43*t)}));
            assert(c.r>=std::min(profile.low.r,profile.high.r) && c.r<=std::max(profile.low.r,profile.high.r));
            assert(c.g>=std::min(profile.low.g,profile.high.g) && c.g<=std::max(profile.low.g,profile.high.g));
            assert(c.b>=std::min(profile.low.b,profile.high.b) && c.b<=std::max(profile.low.b,profile.high.b));
        }
    }
    assert(kBarAlpha==184 && kBaselineAlpha==42);
    std::cout << "10 palettes, 280 band colors, 30 cycles and canceled/invalid clicks passed\n";
}
