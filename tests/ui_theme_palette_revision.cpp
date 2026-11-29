#include "ui_theme.h"
#include <cassert>
#include <iostream>
#include <cwchar>
using ui_theme::Rgb;
// Independent copy of the baseline formula for unchanged profiles.
static Rgb Baseline(int i,Rgb c){
    if(i==1)return c;
    Rgb o=i==2?Rgb{-16,1,23}:i==3?Rgb{-19,9,8}:i==7?Rgb{-15,10,-4}:Rgb{0,-5,25};
    int l=(54*c.r+183*c.g+19*c.b+128)/256;
    int strength=std::min(100,std::min(l*3,(255-l)*3));
    auto clamp=[](int v){return std::max(0,std::min(255,v));};
    return {clamp(l+(c.r-l)/5+o.r*strength/100),clamp(l+(c.g-l)/5+o.g*strength/100),clamp(l+(c.b-l)/5+o.b*strength/100)};
}
int main(){
    unsigned long long count=0;
    for(int idx:{1,2,3,7,8})for(int r=0;r<256;r++)for(int g=0;g<256;g++)for(int b=0;b<256;b++){
        assert(ui_theme::Same(ui_theme::Tint(idx,{r,g,b}),Baseline(idx,{r,g,b})));++count;
    }
    using namespace ui_theme;
    static_assert(Same(Tint(4,{0,0,0}),{0,0,0}));
    static_assert(Same(Tint(4,{48,48,48}),{0,85,170}));
    static_assert(Same(Tint(4,{255,255,255}),{255,255,255}));
    static_assert(Same(Tint(4,{170,190,219}),{255,136,0}));
    static_assert(Same(Tint(4,{36,43,57}),{0,0,0}));
    static_assert(Same(Tint(4,{220,226,238}),{255,136,0}));
    for(int idx:{4,5,6})for(int r=0;r<256;r+=3)for(int g=0;g<256;g+=3)for(int b=0;b<256;b+=3){
        auto c=Tint(idx,{r,g,b});assert(c.r>=0&&c.r<=255&&c.g>=0&&c.g<=255&&c.b>=0&&c.b<=255);
    }
    std::cout<<count<<" unchanged RGB values; Amiga anchor colors and new palette bounds OK\n";
}
