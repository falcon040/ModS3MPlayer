// Build: g++ -std=c++17 -O2 -pthread -Ithird_party/uade/engine tests/uade_float32_native_regression.cpp <build>/libuadeengine.a -lm -o uade_float32_test
#include "uadeengine.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
using Engine = std::unique_ptr<UADE_Engine, decltype(&UADE_Destroy)>;
int main(int argc, char** argv) {
    const char* path = argc > 1 ? argv[1] : "tests/fixtures/7rsi_rise_up_15sample.mod";
    std::ifstream in(path,std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});
    assert(!bytes.empty());
    assert(!UADE_Create(7999) && !UADE_Create(384001));
    for (unsigned rate : {88200u,96000u,176400u,192000u,352800u,384000u}) {
        Engine e(UADE_Create(rate),UADE_Destroy); assert(e);
        assert(UADE_LoadMemory(e.get(),bytes.data(),bytes.size(),"rise.mod")==0);
        const unsigned n=rate; // 1 second from each rate
        std::vector<float> a(2*n), b(2*n);
        std::vector<int16_t> scopes(4*n), scopes2(4*n), legacy(2*n);
        assert(UADE_RenderFloatWithScopes(e.get(),nullptr,scopes.data(),n)<0);
        assert(UADE_RenderFloatWithScopes(e.get(),a.data(),nullptr,n)<0);
        assert(UADE_RenderFloat(e.get(),a.data(),0)<0);
        assert(UADE_RenderFloat(e.get(),a.data(),1048577)<0);
        assert(UADE_RenderFloatWithScopes(e.get(),a.data(),scopes.data(),n)==int(n));
        assert(UADE_Reset(e.get())==0);
        for (unsigned i=0;i<n;) {
            unsigned chunk=std::min(n-i, 777u);
            assert(UADE_RenderFloatWithScopes(e.get(),b.data()+2*i,scopes2.data()+4*i,chunk)==int(chunk));
            i+=chunk;
        }
        assert(a==b && scopes==scopes2);
        assert(UADE_Reset(e.get())==0);
        assert(UADE_RenderWithScopes(e.get(),legacy.data(),scopes2.data(),n)==int(n));
        assert(scopes==scopes2);
        unsigned fraction=0, stereo=0; double err=0, peak=0; bool active[4]{};
        for(unsigned i=0;i<2*n;++i) {
            assert(std::isfinite(a[i]));
            double scaled=double(a[i])*32768.0;
            fraction+=std::abs(scaled-std::round(scaled))>0.001;
            err=std::max(err,std::abs(std::clamp(scaled,-32768.,32767.)-legacy[i]));
            peak=std::max(peak,std::abs(double(a[i])));
        }
        for(unsigned i=0;i<n;++i) {
            stereo+=a[2*i]!=a[2*i+1];
            for(unsigned c=0;c<4;++c) active[c]|=scopes[4*i+c]!=0;
        }
        assert(fraction>100 && stereo>100 && peak>0.001 && err<6.0);
        assert(std::any_of(active,active+4,[](bool x){return x;}));
        if(argc>2) assert(std::all_of(active,active+4,[](bool x){return x;}));
        assert(UADE_Reset(e.get())==0);
        assert(UADE_RenderFloat(e.get(),b.data(),n)==int(n)); assert(a==b);
        assert(UADE_Stop(e.get())==0);
        std::cout<<rate<<" Hz | fractional="<<fraction<<" | stereo="<<stereo<<" | peak="<<peak<<" | max PCM difference="<<err<<" LSB | scopes="<<active[0]<<active[1]<<active[2]<<active[3]<<" PASS\n";
    }
}
