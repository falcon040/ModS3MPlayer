#include "spectrum_analyzer.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace spectrum;
static size_t peakBand(const Levels& l) { return std::max_element(l.begin(),l.end())-l.begin(); }
static Snapshot tone(unsigned rate, double frequency, float amp, int stereo) {
    Snapshot s; s.valid=true;s.rate=rate;
    for(size_t i=0;i<kFftSize;++i) {
        float v=amp*float(std::sin(2*kPi*frequency*i/rate));
        s.stereo[2*i]=v;s.stereo[2*i+1]=v*stereo;
    }
    return s;
}
int main(){
    Analyzer fft;
    for(unsigned rate:{44100u,48000u}) {
        Snapshot silence; silence.valid=true;silence.rate=rate;
        assert(fft.Measure(silence)==Levels{});
        silence.stereo.fill(.75f);assert(fft.Measure(silence)==Levels{});
        assert(fft.Measure(Snapshot{})==Levels{});
        for(size_t b=0;b<kBands;++b) {
            const double lo=Analyzer::BandEdge(b), hi=Analyzer::BandEdge(b+1);
            const double center=std::sqrt(lo*hi);
            const unsigned bin=unsigned(std::lround(center*kFftSize/rate));
            const double f=double(bin)*rate/kFftSize;
            assert(f>=lo && f<hi);
            auto in=tone(rate,f,.5f,1);const auto levels=fft.Measure(in);
            assert(peakBand(levels)==b);
            assert(std::abs(levels[b]-(1+20*std::log10(.5)/66))<.001);
            auto opposite=fft.Measure(tone(rate,f,.5f,-1));
            for(size_t k=0;k<kBands;++k) assert(std::abs(levels[k]-opposite[k])<.001f);
            auto single=fft.Measure(tone(rate,f,.5f,0));
            assert(std::abs(levels[b]-single[b]-3.0103/66)<.001);
            auto quieter=fft.Measure(tone(rate,f,.05f,1));
            assert(std::abs(levels[b]-quieter[b]-20.0/66)<.001);
        }
        for(unsigned stride:{4u,8u}) {
            History h;h.Reset(kHistoryFrames-100);
            const uint64_t start=kHistoryFrames-100;
            std::vector<char> block(kFftSize*stride);
            for(size_t i=0;i<kFftSize;++i) {
                float v=float(i)/8192.f;
                if(stride==8){std::memcpy(block.data()+8*i,&v,4);v=-v;std::memcpy(block.data()+8*i+4,&v,4);}
                else {int16_t x=static_cast<int16_t>(v*32768);std::memcpy(block.data()+4*i,&x,2);x=-x;std::memcpy(block.data()+4*i+2,&x,2);}
            }
            h.Capture(start,block.data(),kFftSize,stride,true);
            assert(!h.Read(start,start+kFftSize,rate,stride).valid);
            auto full=h.Read(start+kFftSize,start+kFftSize,rate,stride);
            assert(full.valid&&full.rate==rate);
            for(size_t i=0;i<kFftSize;++i){assert(full.stereo[2*i]==float(i)/8192);assert(full.stereo[2*i+1]==-float(i)/8192);}
            auto partial=h.Read(start+128,start+kFftSize,rate,stride);
            assert(partial.valid);assert(partial.stereo[0]==0);assert(partial.stereo.back()==-127.f/8192);
            h.Capture(start+kFftSize,block.data(),kFftSize,stride,false);
            assert(fft.Measure(h.Read(start+2*kFftSize,start+2*kFftSize,rate,stride))==Levels{});
            h.Reset(start+2*kFftSize);
            assert(!h.Read(start+2*kFftSize,start+2*kFftSize,rate,stride).valid);
            assert(!h.Read(start,start+2*kFftSize,rate,stride).valid);
            for(unsigned i=0;i<9;++i) h.Capture(start+(2+i)*kFftSize,block.data(),kFftSize,stride,true);
            assert(!h.Read(start+3*kFftSize,start+11*kFftSize,rate,stride).valid);
            assert(h.Read(start+11*kFftSize,start+11*kFftSize,rate,stride).valid);
        }
    }
    std::cout<<"56 tone bands at 44.1/48 kHz; phase, stereo power, dB, silence/DC; PCM16/Float32 history, wrap, cursor, idle and generation reset OK\n";
}
