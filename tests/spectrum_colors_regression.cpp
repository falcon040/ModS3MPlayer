#include "spectrum_colors.h"
#include "spectrum_analyzer.h"
#include <cassert>
#include <iostream>
using namespace spectrum_colors;
static bool same(Rgb a, Rgb b) { return a.r==b.r && a.g==b.g && a.b==b.b; }
int main() {
    Selection s;
    assert(kProfiles.size()==44 && s.Index()==0 && ValidPaletteOrder());
    assert(!s.Begin(true,0,0,{0,0,8,8}));
    int cases=0, pixels=0;
    for(int width:{400,560,800}) {
        const int height=width*3/10;
        const auto area=ClientBounds({36,158,168,210},width,height,800,240);
        assert(s.Begin(true,area.left,area.top,area));
        int covered=0;
        for(int i=0;i<44;++i) {
            auto r=s.Tile(i);
            assert(r.left>=area.left && r.top>=area.top && r.right<=area.right && r.bottom<=area.bottom);
            for(int x=r.left;x<r.right;++x) for(int y=r.top;y<r.bottom;++y) {
                assert(s.Hit(x,y)==kPaletteOrder[i]);++covered;++pixels;
            }
        }
        assert(covered==(area.right-area.left)*(area.bottom-area.top));s.Cancel();
        for(int x=area.left;x<area.right;++x) for(int y=area.top;y<area.bottom;++y) {
            assert(!s.Begin(false,x,y,area));
            assert(s.Begin(true,x,y,area));
            assert(!s.Begin(true,x,y,area));
            auto before=s.Index();
            assert(!s.Move(x,y));
            assert(!s.Release(x,y) && s.Index()==before);
            for(int i=0;i<44;++i) {
                assert(s.Begin(true,x,y,area));
                auto r=s.Tile(i);int id=kPaletteOrder[i];
                assert(s.Hit(r.left,r.top)==id && s.Hit(r.right-1,r.bottom-1)==id);
                s.Move(area.left-1,area.top);
                assert(s.Move(r.left,r.top) && s.Hover()==id && s.Index()==before);
                assert(!s.Move(r.right-1,r.bottom-1));
                assert(s.Release(r.right-1,r.bottom-1) && s.Index()==static_cast<size_t>(id));
                assert(!s.IsPressed() && s.Hover()==-1);before=s.Index();++cases;
            }
            assert(s.Begin(true,x,y,area));
            assert(s.Hit(area.right,area.top)==-1 && s.Hit(area.left-1,area.top)==-1);
            assert(s.Hit(area.left,area.bottom)==-1 && s.Hit(area.left,area.top-1)==-1);
            assert(!s.Release(-1,-1) && s.Index()==before);
            assert(s.Begin(true,x,y,area));s.Cancel();
            assert(!s.Release(x,y) && s.Index()==before);
        }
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
    std::cout << "44 palettes, 1232 band colors, " << pixels << " covered pixels, " << cases << " matrix selections and canceled/invalid clicks passed\n";
}
