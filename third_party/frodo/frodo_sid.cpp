/*
 *  SID.cpp - 6581 emulation
 *
 *  Frodo Copyright (C) Christian Bauer
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
// Modified 2026-11-30 for ModS3MPlayer: synchronous SID-only port,
// C++17, PAL/NTSC, Float64 stereo filter/mixer and lossless 8-bit tables.


#include "frodo_sid.h"
#include "wave_tables.h"
#include <algorithm>
#include <cmath>
#include <complex>
namespace frodo {
namespace {
constexpr double pi=3.14159265358979323846;
static constexpr int16_t EGDivTable[16] = {
	9, 32,
	63, 95,
	149, 220,
	267, 313,
	392, 977,
	1954, 3126,
	3906, 11720,
	19531, 31251
};

static constexpr uint8_t EGDRShift[256] = {
	5,5,5,5,5,5,5,5,4,4,4,4,4,4,4,4,
	3,3,3,3,3,3,3,3,3,3,3,3,2,2,2,2,
	2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
	2,2,2,2,2,2,2,2,1,1,1,1,1,1,1,1,
	1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
	1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};


constexpr unsigned leakCycles[]={0,0xa300,0x3b00,0x2280,0x0400,0x1280,0x1a80,0x3a00,0x0080};
constexpr unsigned leakMask[]={0,0x7f,0xfb,0xf7,0xfd,0xbf,0xdf,0xef,0xfe};
}
void Chip::configure(unsigned clock,unsigned rate) noexcept {
    clock_=std::clamp(clock,900000u,1100000u); rate_=std::clamp(rate,44100u,384000u);
    cyclesFrac_=unsigned(double(clock_)*65536.0/rate_);
    // Same physical smoothing time as Frodo's nominal 48 kHz renderer.
    smooth_=std::pow(0.8,48000.0/rate_);
    outLp_=1.0/(1.0+100000.0/rate_); outHp_=1.0-100.0/rate_; outHpD_=(1.0+outHp_)*0.5;
    const auto prewarp_freq=[&](double f){return 4.0*std::tan(pi*std::clamp(f,24.0,rate_*0.495)/rate_);};
	for (unsigned fc = 0; fc < 2048; ++fc) {
		double freq;	// Cutoff frequency

		if (model8580_) {

			// Measured on 8580R5 with 2200 pF filter caps
			freq = 27.02913149 + 7.22365895*fc;
			wa_[0][fc] = prewarp_freq(freq);

			freq = 45.69368799 + 6.89891638*fc;
			wa_[1][fc] = prewarp_freq(freq);

			freq = 41.91553007 + 6.98149818*fc;
			wa_[2][fc] = prewarp_freq(freq);

		} else {

			// Measured on 6581R4AR with 470 pF filter caps
			freq = 315.10270585 + 2.89088246*fc
			     - 0.0235074*fc*fc + (5.91649492e-05)*fc*fc*fc
			     - (3.55565809e-08)*fc*fc*fc*fc + (6.69597461e-12)*fc*fc*fc*fc*fc;
			wa_[0][fc] = prewarp_freq(freq);

			freq = 401.42665374 + 1.29838201*fc
			     - 0.0174956*fc*fc + (5.28152034e-05)*fc*fc*fc
			     - (3.23594755e-08)*fc*fc*fc*fc + (6.11384644e-12)*fc*fc*fc*fc*fc;
			wa_[1][fc] = prewarp_freq(freq);

			freq = 412.06914424 - 0.53241458*fc
			     - 0.00982478*fc*fc + (4.22739602e-05)*fc*fc*fc
			     - (2.79090373e-08)*fc*fc*fc*fc + (5.53145135e-12)*fc*fc*fc*fc*fc;
			wa_[2][fc] = prewarp_freq(freq);
		}
	}
    reset();
}
void Chip::reset() noexcept {
    v_={}; for(auto& v:v_) v.a=v.d=v.r=cyclesFrac_/EGDivTable[0];
    fc_=res_=mode_=route_=bus_=leakStep_=leakCycles_=0; seed_=1;
    mid_={};side_={};target_={};effective_={};dirty_=true;
}
void Chip::advanceBus(unsigned cycles) noexcept {
    while(leakStep_&&cycles>=leakCycles_){cycles-=leakCycles_;bus_&=leakMask[leakStep_];leakCycles_=leakCycles[--leakStep_];}
    if(leakStep_)leakCycles_-=cycles;
}
unsigned Chip::read(unsigned reg) noexcept {
    reg&=31;
    if(reg==25||reg==26)bus_=255;
    else if(reg==27)bus_=v_[2].output>>8;
    else if(reg==28)bus_=unsigned(v_[2].eg)>>16;
    else return bus_;
    leakStep_=8;leakCycles_=leakCycles[8];return bus_;
}
void Chip::write(unsigned reg,unsigned value) noexcept {
    reg&=31;value&=255;bus_=value;leakStep_=8;leakCycles_=leakCycles[8];
    if(reg<21){auto& v=v_[reg/7];switch(reg%7){
        case 0:v.freq=uint16_t((v.freq&0xff00)|value);break;
        case 1:v.freq=uint16_t((v.freq&255)|(value<<8));break;
        case 2:v.pw=uint16_t((v.pw&0xf00)|value);break;
        case 3:v.pw=uint16_t((v.pw&255)|((value&15)<<8));break;
        case 4:v.wave=value>>4;if(v.gate!=bool(value&1))v.state=(value&1)?0:2;
            v.gate=bool(value&1);v.ring=bool(value&4);v.test=bool(value&8);v_[((reg/7)+2)%3].sync=bool(value&2);if(v.test)v.count=0;break;
        case 5:v.a=cyclesFrac_/EGDivTable[value>>4];v.d=cyclesFrac_/EGDivTable[value&15];break;
        case 6:v.s=(value>>4)*0x111111;v.r=cyclesFrac_/EGDivTable[value&15];break;
    }v.add=uint32_t(uint64_t(v.freq)*clock_/rate_);}
    else if(reg==21){const unsigned n=(fc_&0x7f8)|(value&7);dirty_|=n!=fc_;fc_=n;}
    else if(reg==22){const unsigned n=(fc_&7)|(value<<3);dirty_|=n!=fc_;fc_=n;}
    else if(reg==23){dirty_|=res_!=(value>>4);res_=value>>4;route_=value;}
    else if(reg==24)mode_=value;
}
void Chip::calculateFilter() noexcept {
    using C=std::complex<double>;
    const C proto=std::polar(1.0,pi*3/4*(1-double(res_)/61));
    for(int i=0;i<3;++i){const double wa=wa_[i][fc_]; C p;double gain=0;
        if(i==0)p=(4.0+wa*proto)/(4.0-wa*proto);
        else if(i==2)p=(4.0+wa/proto)/(4.0-wa/proto);
        else {const double bw=wa*(1.4-double(res_)/15);p=-bw/2;p+=std::sqrt(p*p-wa*wa);gain=4*wa/std::norm(4.0-p);p=(4.0+p)/(4.0-p);}
        auto& c=target_[i];c.g2=std::norm(p);c.g1=-2*std::real(p);
        c.d=i==0?-0.25*(1+c.g1+c.g2):i==2?-0.25*(1-c.g1+c.g2):gain;
    }dirty_=false;
}
double Chip::History::step(double input,const Coeff& c,int type) noexcept {
    const double x=input*c.d;
    const double y=x+(type==0?2*x1:type==2?-2*x1:0)+(type==1?-x2:x2)-c.g1*y1-c.g2*y2;
    if(!std::isfinite(y)||std::abs(y)>1e12){*this={};return 0;}
    x2=x1;x1=x;y2=y1;y1=y;return y;
}
double Chip::path(Path& p,double direct,double filtered,double offset) noexcept {
    double sum=direct+offset;
    for(int i=0;i<3;++i){double y=p.hist[i].step(filtered,effective_[i],i);if(mode_&(0x10u<<i))sum+=y;}
    const double a=0.75*sum*(mode_&15)/(16384.0*32768.0);
    p.lp=outLp_*p.lp+(1-outLp_)*a;p.hp=outHp_*p.hp+outHpD_*(p.lp-p.lp1);p.lp1=p.lp;
    if(!std::isfinite(p.hp)||std::abs(p.hp)>1e6){p={};return 0;}return p.hp;
}
bool Chip::active() const noexcept {
    if(!(mode_&15))return false;
    for(const auto& v:v_)if(v.freq&&v.wave&&v.eg)return true;
    return false;
}
Frame Chip::sample() noexcept {
    if(dirty_)calculateFilter();
    for(unsigned i=0;i<3;++i){auto& a=effective_[i];const auto& b=target_[i];a.d=smooth_*a.d+(1-smooth_)*b.d;a.g1=smooth_*a.g1+(1-smooth_)*b.g1;a.g2=smooth_*a.g2+(1-smooth_)*b.g2;}
    Frame f;double direct=0,filtered=0,directSide=0,filteredSide=0;
    const uint8_t* tables[]={model8580_?TriSawTable_8580:TriSawTable_6581,model8580_?TriRectTable_8580:TriRectTable_6581,model8580_?SawRectTable_8580:SawRectTable_6581,model8580_?TriSawRectTable_8580:TriSawRectTable_6581};
    // Frodo's sample-based oscillator/EG, preserving measured waveforms.
    for(unsigned j=0;j<3;++j){auto& v=v_[j];auto& mod=v_[(j+2)%3];
        if(v.state==0){v.eg+=v.a;if(v.eg>=0xffffff){v.eg=0xffffff;v.state=1;}}
        else if(v.state==1)v.eg=std::max(v.s,v.eg-(v.d>>EGDRShift[v.eg>>16]));
        else v.eg=std::max(0,v.eg-(v.r>>EGDRShift[v.eg>>16]));
        // Noise is clocked by accumulator bit 19, but must not truncate
        // the 24-bit oscillator phase: other voices use its MSB for ring
        // modulation and its wrap for synchronization, even in noise mode.
        const uint32_t previousCount=v.count;
        if(!v.test)v.count+=v.add;
        const unsigned noiseClocks=v.test?0u:
            ((v.count+0x80000u)>>20)-((previousCount+0x80000u)>>20);
        if(v.sync&&v.count>=0x1000000)v_[(j+1)%3].count=0;
        v.count&=0xffffff;uint16_t output=0x8000;
        const bool pulse=v.test||(v.count>>12)>=v.pw;
        switch(v.wave){
            case 1:{const uint32_t c=v.count^(v.ring?mod.count:0);output=uint16_t((v.count>>7)^((c&0x800000)?0xffff:0));break;}
            case 2:output=uint16_t(v.count>>8);break;
            case 4:output=pulse?0xffff:0;break;
            case 3:output=uint16_t(tables[0][v.count>>12]*257u);break;
            case 5:{const uint32_t c=v.count^(v.ring?(~mod.count&0x800000):0);output=pulse?uint16_t(tables[1][c>>12]*257u):0;break;}
            case 6:output=pulse?uint16_t(tables[2][v.count>>12]*257u):0;break;
            case 7:output=pulse?uint16_t(tables[3][v.count>>12]*257u):0;break;
            case 8:for(unsigned k=0;k<noiseClocks;++k){seed_=seed_*1103515245u+12345u;v.noise=((seed_>>16)&255u)<<8;}output=uint16_t(v.noise);break;
        }
        if(!model8580_&&(v.wave==3||v.wave==6||v.wave==7))v.count&=0x7fffff|(uint32_t(output)<<8);
        v.output=output;
        const double a=(double(output)-32768.0)*(v.eg>>16);f.voices[j]=a/(32768.0*255.0);
        const double sign=j==1?-1:1;
        if(route_&(1u<<j)){filtered+=a;filteredSide+=sign*a;}
        else if(j!=2||!(mode_&128)){direct+=a;directSide+=sign*a;}
    }
    f.mid=path(mid_,direct,filtered,model8580_?0x100000:0x800000);
    f.side=path(side_,directSide,filteredSide,0);
    return f;
}
}
