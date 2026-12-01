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


#pragma once
#include <array>
#include <cstdint>
namespace frodo {
struct Frame { double mid=0, side=0; std::array<double,3> voices{}; };
// Adapted synchronous sample renderer; no SDL or C64 dependencies.
class Chip final {
public:
    explicit Chip(bool model8580) noexcept : model8580_(model8580) { configure(985248,176400); }
    void configure(unsigned clock,unsigned rate) noexcept;
    void reset() noexcept;
    void write(unsigned reg,unsigned value) noexcept;
    unsigned read(unsigned reg) noexcept;
    void advanceBus(unsigned cycles) noexcept;
    Frame sample() noexcept;
    bool active() const noexcept;
private:
    struct Voice { uint32_t count=0x555555,add=0,noise=0; uint16_t freq=0,pw=0,output=0x8000; int32_t eg=0,a=0,d=0,r=0,s=0; unsigned wave=0,state=2; bool gate=false,ring=false,test=false,sync=false; };
    struct Coeff { double d=0,g1=0,g2=0; };
    struct History { double x1=0,x2=0,y1=0,y2=0; double step(double input,const Coeff& c,int type) noexcept; };
    struct Path { std::array<History,3> hist{}; double lp=0,lp1=0,hp=0; };
    void calculateFilter() noexcept;
    double path(Path& p,double direct,double filtered,double offset) noexcept;
    bool model8580_;
    unsigned clock_=985248,rate_=176400,cyclesFrac_=0,fc_=0,res_=0,mode_=0,route_=0;
    unsigned bus_=0,leakStep_=0,leakCycles_=0;
    uint32_t seed_=1;
    bool dirty_=true;
    double smooth_=0,outLp_=0,outHp_=0,outHpD_=0;
    std::array<Voice,3> v_{};
    std::array<Coeff,3> target_{},effective_{};
    std::array<std::array<double,2048>,3> wa_{};
    Path mid_{},side_{};
};
}
