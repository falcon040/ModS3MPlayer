// Focused tests of the new native ST/STE hardware models.
#include "../third_party/atariaudio/src/AtariMachine.h"
#include "../third_party/atariaudio/src/AtariAudioRenderer.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <algorithm>
#include <vector>
int main(){
    // The wire shifts with elapsed cycles, not register read frequency.
    SteDac d; d.Reset(384000); int16_t lr[2],mono;
    d.Write16(0x24,0x07ff);d.Write16(0x22,0x04de); // master -20 dB
    assert(d.Read16(0x24)==0x07ff && d.Read16(0x24)==0x07ff);
    d.AdvanceMicrowire(7);assert(d.Read16(0x24)==0x07ff);
    d.AdvanceMicrowire(1);assert(d.Read16(0x24)==0x0ffe);
    d.Write16(0x22,0x04e8); // busy: ignored
    d.AdvanceMicrowire(119);assert(d.Read16(0x24)==0x83ff);
    d.Mix(5000,0,0,0,lr,mono);assert(mono==4000);
    d.AdvanceMicrowire(1);assert(d.Read16(0x24)==0x07ff && d.Read16(0x22)==0);
    d.Mix(5000,0,0,0,lr,mono);assert(mono==400);
    std::cout<<"Microwire shift / busy / 128-cycle completion PASS\n";
    // Prefetch captures data before RAM mutation; drained one-shot retains all 8 bytes.
    Mk68901 m;m.Reset(384000);d.Reset(384000);int8_t ram[8]={20,-20,40,-40,60,-60,80,-80};
    d.Write8(0x13,8);d.Write8(0x21,0);d.Write8(1,1);d.ComputeNextSample(ram,8,m);
    assert(d.Read8(0x0d)==8);std::fill(ram,ram+8,0);
    int peak=0;for(int i=0;i<400;++i){d.ComputeNextSample(ram,8,m);peak=std::max(peak,d.Side());}assert(peak==10240);
    assert(d.Side()==0);std::cout<<"8-byte DMA FIFO / RAM mutation / drain PASS\n";
    // MFP pending latch independent of mask, software EOI, vector base, priority.
    m.Reset(384000);m.Write8(0x17,0x58);m.Write8(0x07,0xa0);
    m.Write8(0x19,8);m.Write8(0x1f,1);m.Write8(0x19,0);m.Write8(0x1f,1);m.Write8(0x19,8);
    m.SetSteDacExternalEvent();m.AdvanceFrame();assert((m.Read8(0x0b)&0xa0)==0xa0);
    assert(!m.TakeInterrupt(Mk68901::eGpi7));m.Write8(0x13,0xa0);
    assert(m.VectorAddress(Mk68901::eGpi7)==0x17c);assert(m.TakeInterrupt(Mk68901::eGpi7));
    assert(!m.TakeInterrupt(Mk68901::eTimerA));m.Write8(0x0f,0x7f);assert(m.TakeInterrupt(Mk68901::eTimerA));
    std::cout<<"MFP pending / mask / priority / software EOI / vector PASS\n";
    // A one-word smudge blit selects halftone from source nibble, not line counter.
    AtariMachine a;assert(a.Startup(44100,true));a.memWrite16(0x1000,0x0003);a.memWrite16(0x2000,0x0000);
    a.memWrite16(0xff8a06,0xa55a);a.memWrite16(0xff8a24,0);a.memWrite16(0xff8a26,0x1000);
    a.memWrite16(0xff8a32,0);a.memWrite16(0xff8a34,0x2000);
    a.memWrite16(0xff8a20,2);a.memWrite16(0xff8a22,2);a.memWrite16(0xff8a2e,2);a.memWrite16(0xff8a30,2);
    a.memWrite16(0xff8a28,0xffff);a.memWrite16(0xff8a2a,0xffff);a.memWrite16(0xff8a2c,0xffff);
    a.memWrite16(0xff8a36,1);a.memWrite16(0xff8a38,1);a.memWrite16(0xff8a3a,0x0103);a.memWrite16(0xff8a3c,0xa000);
    assert(a.memRead16(0x2000)==0xa55a);std::cout<<"Blitter smudge PASS\n";
    // Real 68000 code: a short volume pulse entirely inside a PLAY routine.
    // The old blockwise register updates would collapse the pulse to zero.
    AtariMachine timed;assert(timed.Startup(384000,true,true));
    const uint8_t init[]={0x4e,0x75};assert(timed.Upload(init,0x10000,sizeof(init)));assert(timed.Jsr(0x10000,1));
    std::vector<uint8_t> program;
    auto wr=[&](uint32_t address,uint8_t val){program.insert(program.end(),{0x13,0xfc,0,val,uint8_t(address>>24),uint8_t(address>>16),uint8_t(address>>8),uint8_t(address)});};
    wr(0xff8800,8);wr(0xff8802,15);
    for(int i=0;i<100;++i)program.insert(program.end(),{0x4e,0x71});
    wr(0xff8802,0);program.insert(program.end(),{0x4e,0x75});
    assert(timed.Upload(program.data(),0x11000,uint32_t(program.size())));assert(timed.PlayerTick(0x11000));
    int audible=0;for(int i=0;i<128;++i){int v=timed.ComputeNextSample();if(v>100)++audible;}
    assert(audible>=10&&audible<=30);std::cout<<"68000 timed PSG pulse ("<<audible<<" samples) PASS\n";
    // Optional analog paths have a different high-frequency response, across OS rates.
    for(bool legacy:{false,true})for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
        auto energy=[&](Ym2149c::AnalogFilter mode){Ym2149c y;y.Reset(rate,2000000,true);y.SetAnalogFilter(mode);auto wr=[&](int r,int v){y.WritePort(0,r);y.WritePort(2,v);};wr(0,12);wr(7,0x3e);wr(8,15);double sum=0;for(unsigned i=0;i<rate/10;++i){double v=legacy?y.ComputeLegacySample():y.ComputeNextSample();if(i>rate/20)sum+=v*v;}return sum;};
        auto u=energy(Ym2149c::AnalogFilter::Unfiltered),stf=energy(Ym2149c::AnalogFilter::STF),pwm=energy(Ym2149c::AnalogFilter::PWM);
        assert(u>0 && stf>0 && pwm>0 && stf<u && pwm<u);
    }std::cout<<"12 STF/PWM filter-response comparisons (legacy and weighted) PASS\n";
}
