/*
 * This file is part of libsidplayfp, a SID player engine.
 *
 * Copyright 2011-2019 Leandro Nini <drfiemost@users.sourceforge.net>
 * Copyright 2007-2010 Antti Lankila
 * Copyright 2001 Simon White
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#include "residfp-emu.h"

#include <sstream>
#include <string>
#include <algorithm>
#include <cmath>

#include "residfp/siddefs-fp.h"
#include "sidplayfp/siddefs.h"

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

namespace libsidplayfp
{

const char ERR_INVALID_CW[]     = "Invalid combined waveforms strength.";

const char* ReSIDfp::getCredits()
{
    return
        "ReSIDfp V" VERSION " Engine:\n"
        "\t(C) 1999-2002 Simon White\n"
        "MOS6581/CSG8580 (SID) Emulation:\n"
        "\t(C) 1999-2002 Dag Lem\n"
        "\t(C) 2005-2011 Antti S. Lankila\n"
        "\t(C) 2010-2024 Leandro Nini\n";
}

ReSIDfp::ReSIDfp(sidbuilder *builder) :
    sidemu(builder),
    m_sid(*(new reSIDfp::SID))
{
    reset(0);
}

ReSIDfp::~ReSIDfp()
{
    delete &m_sid;
    delete[] m_buffer;
}

void ReSIDfp::filter6581Curve(double filterCurve)
{
   m_sid.setFilter6581Curve(filterCurve);
}

void ReSIDfp::filter6581Range(double adjustment)
{
   m_sid.setFilter6581Range(adjustment);
}

void ReSIDfp::filter8580Curve(double filterCurve)
{
   m_sid.setFilter8580Curve(filterCurve);
}

// Standard component options
void ReSIDfp::reset(uint8_t volume)
{
    m_accessClk = 0;
    m_digi.reset();
    // The internal C64 power-on preroll must not consume the audible fade.
    m_fadePosition = m_fadeFrames;
    m_sid.reset();
    m_sid.write(0x18, volume);
}

uint8_t ReSIDfp::read(uint_least8_t addr)
{
    clock();
    return m_sid.read(addr);
}

void ReSIDfp::write(uint_least8_t addr, uint8_t data)
{
    clock();
    m_sid.write(addr, data);
}

void ReSIDfp::poke(uint_least16_t addr,uint8_t data)
{
    // Flush preceding audio; preserve the physical SID bus.
    c64sid::poke(addr,data);
    if (m_digi.handles(addr)) m_digi.write(addr,data);
}

uint8_t ReSIDfp::peek(uint_least16_t addr)
{
    const uint8_t physical=c64sid::peek(addr);
    uint8_t virtualValue=0;
    return m_digi.read(addr,virtualValue)?virtualValue:physical;
}

void ReSIDfp::clock()
{
    const event_clock_t cycles = eventScheduler->getTime(EVENT_CLOCK_PHI1) - m_accessClk;
    m_accessClk += cycles;
    // A SID CPU cycle can produce at most one resampled sample for the
    // supported rates. Bound writes even with unusual request sizes or
    // a long interval between register accesses.
    const size_t needed = size_t(m_bufferpos) + size_t(cycles) + 1;
    if (needed > m_capacity) {
        const size_t capacity = std::max(needed, m_capacity*2);
        std::unique_ptr<short[]> next(new short[capacity]);
        if (m_bufferpos) std::copy_n(m_buffer,m_bufferpos,next.get());
        m_precise.resize(capacity);
        if (m_sid.hasVoiceStereo()) { m_side.resize(capacity); m_scope.resize(3*capacity); m_preciseSide.resize(capacity); }
        delete[] m_buffer; m_buffer=next.release(); m_capacity=capacity;
    }
    const int start=m_bufferpos;
    m_bufferpos += m_sid.clock(cycles, m_buffer+m_bufferpos, m_side.empty()?nullptr:m_side.data()+m_bufferpos, m_scope.empty()?nullptr:m_scope.data()+3*m_bufferpos,m_precise.data()+m_bufferpos,m_preciseSide.empty()?nullptr:m_preciseSide.data()+m_bufferpos);
    // Apply the same smoothstep curve as the approved 100-ms listening test.
    // Scale chip mid and side equally, before adding virtual PlaySID samples.
    // DAC scopes are intentionally left raw. No processing after the fade.
    for (int i=start; i<m_bufferpos && m_fadePosition<m_fadeFrames; ++i,++m_fadePosition) {
        const double t = double(m_fadePosition)/m_fadeFrames;
        const double gain = t*t*(3.0-2.0*t);
        m_precise[i]*=float(gain);if(!m_preciseSide.empty())m_preciseSide[i]*=float(gain);
        const int mid = static_cast<int>(std::lround(m_buffer[i]*gain));
        m_buffer[i] = static_cast<short>(mid);
        if (!m_side.empty()) {
            const int headroom=std::min(32767-mid,mid+32768);
            m_side[i]=static_cast<short>(std::clamp(static_cast<int>(std::lround(m_side[i]*gain)), -headroom,headroom));
        }
    }
    if (m_digi.active()) for(int i=start;i<m_bufferpos;++i) {
        const int digi=m_digi.render()*32;
        if (!digi || isMuted[3]) continue;
        m_precise[i]=std::clamp(m_precise[i]+digi,-32768.f,32767.f);
        if(!m_preciseSide.empty()){float room=std::min(32767.f-m_precise[i],m_precise[i]+32768.f);m_preciseSide[i]=std::clamp(m_preciseSide[i]-digi,-room,room);}
        const int mid=std::clamp(int(m_buffer[i])+digi,-32768,32767);
        m_buffer[i]=static_cast<short>(mid);
        if (!m_side.empty()) {
            const int headroom=std::min(32767-mid,mid+32768);
            m_side[i]=static_cast<short>(std::clamp(int(m_side[i])-digi,-headroom,headroom));
        }
    }
}

void ReSIDfp::filter(bool enable)
{
      m_sid.enableFilter(enable);
}

void ReSIDfp::sampling(float systemclock, float freq,
        SidConfig::sampling_method_t method, bool)
{
    reSIDfp::SamplingMethod sampleMethod;
    switch (method)
    {
    case SidConfig::INTERPOLATE:
        sampleMethod = reSIDfp::DECIMATE;
        break;
    case SidConfig::RESAMPLE_INTERPOLATE:
        sampleMethod = reSIDfp::RESAMPLE;
        break;
    default:
        m_status = false;
        m_error = ERR_INVALID_SAMPLING;
        return;
    }

    try
    {
        m_sid.setSamplingParameters(systemclock, sampleMethod, freq);
    }
    catch (reSIDfp::SIDError const &)
    {
        m_status = false;
        m_error = ERR_UNSUPPORTED_FREQ;
        return;
    }

    if (m_buffer)
        delete[] m_buffer;

    // 20ms buffer
    const int buffersize = std::ceil((freq / 1000.f) * 20.f);
    m_buffer = new short[buffersize];
    m_capacity = buffersize;
    m_precise.resize(buffersize);m_preciseSide.resize(m_sid.hasVoiceStereo()?buffersize:0);
    m_side.resize(m_sid.hasVoiceStereo()?buffersize:0);
    m_scope.resize(m_sid.hasVoiceStereo()?3*buffersize:0);
    m_digi.sampling(systemclock,freq);
    m_fadeFrames = static_cast<unsigned>(std::lround(freq*0.1));
    m_fadePosition = m_fadeFrames;
    m_status = true;
}

// Set the emulated SID model
void ReSIDfp::model(SidConfig::sid_model_t model, bool digiboost)
{
    reSIDfp::ChipModel chipModel;
    switch (model)
    {
        case SidConfig::MOS6581:
            chipModel = reSIDfp::MOS6581;
            m_sid.input(0);
            break;
        case SidConfig::MOS8580:
            chipModel = reSIDfp::MOS8580;
            m_sid.input(digiboost ? -32768 : 0);
            break;
        default:
            m_status = false;
            m_error = ERR_INVALID_CHIP;
            return;
    }

    m_sid.setChipModel(chipModel);
    m_status = true;
}

// Set the emulated SID combined waveforms
void ReSIDfp::combinedWaveforms(SidConfig::sid_cw_t cws)
{
    reSIDfp::CombinedWaveforms combinedWaveforms;
    switch (cws)
    {
        case SidConfig::AVERAGE:
            combinedWaveforms = reSIDfp::AVERAGE;
            break;
        case SidConfig::WEAK:
            combinedWaveforms = reSIDfp::WEAK;
            break;
        case SidConfig::STRONG:
            combinedWaveforms = reSIDfp::STRONG;
            break;
        default:
            m_status = false;
            m_error = ERR_INVALID_CW;
            return;
    }

    m_sid.setCombinedWaveforms(combinedWaveforms);
    m_status = true;
}

}
