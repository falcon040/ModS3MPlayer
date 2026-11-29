// Standalone virtual-register tests; no Windows or audio device needed.
#include "playsid-digi.h"
#include <cassert>
#include <iostream>
using namespace libsidplayfp;
struct Ram : sidmemory {
    uint8_t data[65536]{};
    uint8_t readMemByte(uint_least16_t a) override{return data[a];}
    uint_least16_t readMemWord(uint_least16_t a) override{return data[a]|(unsigned(data[uint16_t(a+1)])<<8);}
    void writeMemByte(uint_least16_t a,uint8_t v)override{data[a]=v;}
    void writeMemWord(uint_least16_t a,uint_least16_t v)override{data[a]=v;data[uint16_t(a+1)]=v>>8;}
    void fillRam(uint_least16_t a,uint8_t v,unsigned n)override{while(n--)data[uint16_t(a++)]=v;}
    void fillRam(uint_least16_t a,const uint8_t* s,unsigned n)override{while(n--)data[uint16_t(a++)]=*s++;}
    void installResetHook(uint_least16_t)override{} void installBasicTrap(uint_least16_t)override{}
    void setBasicSubtune(uint8_t)override{} void setKernal(const uint8_t*)override{}
    void setBasic(const uint8_t*)override{} void setChargen(const uint8_t*)override{}
};
static void setup(PlaySidDigi& d,unsigned base,unsigned order,unsigned repeat=0,unsigned scale=0,unsigned cmd=255){
    auto w=[&](unsigned r,unsigned v){d.write(base+r,v);};
    w(0x1e,0);w(0x1f,0x20);w(0x3d,1);w(0x3e,0x20);w(0x3f,repeat);
    w(0x5d,4);w(0x5e,0);w(0x5f,scale);w(0x7d,order);w(0x7e,0);w(0x7f,0x20);w(0x1d,cmd);
}
int main(){
    Ram ram;ram.data[0x2000]=0xf1;
    PlaySidDigi d;d.configure(&ram);d.sampling(800000,200000); // 0.5 byte/sample with period 4
    setup(d,0xd400,0);assert(d.render()==-112);assert(d.render()==112);assert(d.render()==0);
    d.reset();setup(d,0xd400,1);assert(d.render()==112);assert(d.render()==-112);assert(d.render()==0);
    d.reset();setup(d,0xd400,0,1);assert(d.render()==-112);assert(d.render()==112);assert(d.render()==-112);assert(d.render()==112);assert(d.render()==0);
    d.reset();setup(d,0xd400,0,255);setup(d,0xd500,0,255);assert(d.render()==-128);assert(d.render()==127);d.write(0xd41d,0xfd);assert(d.render()==-112);d.write(0xd51d,0xfd);assert(d.render()==0);
    d.reset();setup(d,0xd400,1,0,1,0xfc);assert(d.render()==28);assert(d.render()==0);
    d.reset();ram.data[0x2001]=1;ram.data[0x2000]=1;d.write(0xd41e,0);d.write(0xd41f,0x20);d.write(0xd43d,2);d.write(0xd43e,1);d.write(0xd43f,1);d.write(0xd45d,3);d.write(0xd41d,1);
    assert(d.render()==-43);assert(d.render()==-26);assert(d.render()==-9);assert(d.render()==8);assert(d.render()==0);
    d.reset();setup(d,0xd400,0,0,255);assert(d.render()==0);d.configure(nullptr);assert(!d.handles(0xd41d)&&d.render()==0);
    std::cout<<"PASS nibble order, repeat, dual samples, stop, scale/gain, Galway noise, invalid scale, reset/disable\n";
}
