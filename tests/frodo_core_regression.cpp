#include "../third_party/frodo/frodo_sid.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include <algorithm>
using frodo::Chip;
void voice(Chip& c,unsigned j,unsigned wave=0x21){unsigned b=j*7;c.write(b,0x00);c.write(b+1,0x20);c.write(b+2,0);c.write(b+3,8);c.write(b+5,0);c.write(b+6,0xf0);c.write(b+4,wave);}
int main(){unsigned cases=0;std::mt19937 rng(20261130);
 for(bool model:{false,true})for(unsigned clk:{985248u,1022727u})for(unsigned rate:{44100u,48000u,88200u,96000u,176400u,192000u,352800u,384000u}){
  Chip a(model),b(model);a.configure(clk,rate);b.configure(clk,rate);a.write(24,15);b.write(24,15);voice(a,0);voice(b,0);unsigned edges=0;double prev=0,energy=0,side=0;
  for(unsigned i=0;i<rate/4;++i){auto x=a.sample(),y=b.sample();assert(x.mid==y.mid&&x.side==y.side&&x.voices==y.voices);if(i>rate/20&&x.voices[0]<-.5&&prev>.5)++edges;prev=x.voices[0];if(i>rate/20){energy+=x.mid*x.mid;side+=x.side*x.side;}}
  assert(std::abs(double(edges)-double(clk)*8192/16777216*.2)<3);assert(energy>0&&side>0&&a.active());
  for(unsigned j=0;j<3;++j){a.reset();a.write(24,15);voice(a,j);double cross=0;for(unsigned i=0;i<rate/10;++i){auto x=a.sample();if(i>rate/20)cross+=x.mid*x.side;}assert(j==1?cross<0:cross>0);}
  // A noise oscillator must retain its full 24-bit phase for ring
  // modulation. Voice 3 at zero frequency is a fixed triangle whose
  // polarity must alternate with voice 2's oscillator MSB (Afterburner).
  a.reset();a.write(24,15);voice(a,1,0x80);a.write(7,0);a.write(8,0xad);
  voice(a,2,0x15);a.write(14,0);a.write(15,0);
  bool positive=false,negative=false;
  for(unsigned i=0;i<rate/10;++i){auto f=a.sample();if(i>rate/20){positive|=f.voices[2]>.1;negative|=f.voices[2]<-.1;}}
  assert(positive&&negative);
  // Every waveform including combined/unsupported encodings and filter mode.
  for(unsigned k=0;k<16;++k){a.reset();for(unsigned j=0;j<3;++j)voice(a,j,(k<<4)|1);a.write(21,7);a.write(22,255);a.write(23,0xf7);a.write(24,0x7f);for(unsigned i=0;i<1024;++i){auto f=a.sample();assert(std::isfinite(f.mid)&&std::isfinite(f.side));}}
  // Random bounded register writes, reads, filter transitions, reset and bus.
  for(unsigned i=0;i<30000;++i){if(i%7==0)a.write(rng()%32,rng()%256);if(i%13==0)a.advanceBus(rng()%1000);assert(a.read(rng()%32)<256);auto f=a.sample();assert(std::isfinite(f.mid)&&std::isfinite(f.side));for(double v:f.voices)assert(std::abs(v)<=1);}
  a.reset();a.write(0,255);assert(a.read(0)==255);a.advanceBus(1000000);assert(a.read(0)==0);++cases;
 }std::cout<<cases<<" model/clock/rate combinations; pitch, stereo, reset, deterministic synthesis, 960000 randomized sample steps passed\n";
}
