// Instance-local adaptation of sid/samples.cpp (GPL-2.0-or-later).
#ifndef MODS3MPLAYER_PLAYSID_DIGI_H
#define MODS3MPLAYER_PLAYSID_DIGI_H
#include <array>
#include <cstdint>
#include <algorithm>
#include "sidmemory.h"
namespace libsidplayfp {
class PlaySidDigi {
    struct Channel {
        std::array<uint8_t,128> reg{};
        bool active=false, galway=false, recognized=false;
        unsigned address=0,end=0,repAddr=0,repeat=0,scale=0,order=0,shift=0;
        unsigned counter=0,lastVol=4,loopWait=0,nullWait=0,length=0,next=0;
        uint64_t pos=0,step=0;
        std::array<int,16> noise{};
        std::array<unsigned,16> volume{};
        unsigned word(unsigned i) const {return reg[i]|(unsigned(reg[i+1])<<8);}
    };
    std::array<Channel,2> channels{};
    sidmemory* memory=nullptr;
    uint32_t sampleClock=0;
    static constexpr int pcm[16]={-127,-112,-96,-80,-64,-48,-32,-16,0,16,32,48,64,80,96,112};
    static constexpr int noise[16]={-128,-111,-94,-77,-60,-43,-26,-9,8,25,42,59,76,93,110,127};
    void stop(Channel& c) {c.active=false;c.galway=false;c.reg[0x1d]=0;}
    void nextFour(Channel& c) {
        unsigned period=(memory->readMemByte(uint16_t(c.address+c.counter))*c.loopWait+c.nullWait)&0xffffu;
        c.counter=(c.counter-1)&255;
        c.step=period?(uint64_t(sampleClock)*2)/period:0;
        if(!c.step)stop(c);
    }
    void command(Channel& c,bool first) {
        const unsigned v=c.reg[0x1d];
        if(!v)return;
        if(v==0xfd){stop(c);return;}
        if(v>=0xfc){
            if(c.active&&c.galway)return;
            c.reg[0x1d]=0;
            unsigned start=c.word(0x1e),end=c.word(0x3d),scale=c.reg[0x5f];
            unsigned period=scale<16?c.word(0x5d)>>scale:0;
            if(end<=start)return;
            if(!period){stop(c);return;}
            c.address=start;c.end=end;c.repAddr=c.word(0x7e);c.repeat=c.reg[0x3f];
            c.scale=scale;c.order=c.reg[0x7d];c.shift=(256-v)>>1;
            c.pos=0;c.step=sampleClock/period;c.active=c.step!=0;c.galway=false;c.recognized=true;
        } else if(first && !c.active) {
            c.reg[0x1d]=0;
            unsigned address=c.word(0x1e),loop=c.reg[0x3f],wait=c.reg[0x5d],add=c.reg[0x3e]&15,len=c.reg[0x3d];
            if(!address||!loop||!wait||!add||!len)return;
            c.address=address;c.loopWait=loop;c.nullWait=wait;c.length=len;c.next=len;c.counter=v;
            unsigned vol=c.lastVol;
            for(unsigned i=0;i<16;++i){vol=(vol+add)&15;c.volume[i]=vol;c.noise[i]=noise[vol];}
            c.pos=0;c.active=true;c.galway=true;c.recognized=true;nextFour(c);
        }
    }
    int sample(Channel& c) {
        if(!c.active)return 0;
        if(c.galway){
            unsigned i=(c.pos>>16)&15;int value=c.noise[i];c.lastVol=c.volume[i];c.pos+=c.step;
            if((c.pos>>16)>=c.next){c.next+=c.length;if(c.counter==255){c.active=false;c.galway=false;command(c,true);}else nextFour(c);}
            return value;
        }
        uint64_t index=c.address+(c.pos>>16);
        if(index>=c.end){
            if(c.repeat!=255){if(!c.repeat){stop(c);return 0;}--c.repeat;}
            c.address=c.repAddr;c.pos=0;index=c.address;
            if(index>=c.end){stop(c);return 0;}
        }
        unsigned value=memory->readMemByte(uint16_t(index));
        bool high=c.scale?c.order!=0:((c.pos&0x8000)!=0)==(c.order==0);
        if(high)value>>=4;
        c.pos+=c.step;
        int x=pcm[value&15];
        return x>=0?x>>c.shift:-((-x+(1<<c.shift)-1)>>c.shift);
    }
    static bool regAddress(uint16_t addr){
        if(!((addr>=0xd400&&addr<0xd480)||(addr>=0xd500&&addr<0xd580)))return false;
        const unsigned r=addr&127;
        return r==0x1d||r==0x1e||r==0x1f||r==0x3d||r==0x3e||r==0x3f||r==0x5d||r==0x5e||r==0x5f||r==0x7d||r==0x7e||r==0x7f;
    }
public:
    void configure(sidmemory* mem){memory=mem;reset();}
    void reset(){channels={};}
    void sampling(float clock,float rate){sampleClock=rate>0?uint32_t((double(clock)*0.5/rate)*65536.0):0;}
    bool handles(uint16_t addr)const{return memory&&regAddress(addr);}
    void write(uint16_t addr,uint8_t value){auto& c=channels[(addr>>8)&1];c.reg[addr&127]=value;if((addr&127)==0x1d)command(c,((addr>>8)&1)==0);}
    bool read(uint16_t addr,uint8_t& value)const{if(!handles(addr))return false;const auto& c=channels[(addr>>8)&1];if(!c.recognized)return false;value=c.reg[addr&127];return true;}
    bool active()const{return memory&&(channels[0].active||channels[1].active);}
    int render(){if(!memory)return 0;const int a=sample(channels[0]),b=sample(channels[1]);return std::clamp(a+b,-128,127);}
};
}
#endif
