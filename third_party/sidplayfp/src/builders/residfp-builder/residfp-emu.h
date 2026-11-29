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

#ifndef RESIDFP_EMU_H
#define RESIDFP_EMU_H

#include <stdint.h>
#include <vector>

#include "residfp/SID.h"
#include "sidplayfp/SidConfig.h"
#include "sidemu.h"
#include "playsid-digi.h"
#include "Event.h"

#include "sidcxx11.h"


class sidbuilder;

namespace libsidplayfp
{

class ReSIDfp final : public sidemu
{
private:
    reSIDfp::SID &m_sid;
    std::vector<short> m_side, m_scope;
    std::vector<float> m_precise,m_preciseSide;
    size_t m_capacity = 0;
    PlaySidDigi m_digi;
    unsigned m_fadeFrames = 0;
    unsigned m_fadePosition = 0;

public:
    static const char* getCredits();

public:
    ReSIDfp(sidbuilder *builder);
    ~ReSIDfp() override;

    void setVoiceStereo(bool enable) { m_sid.setVoiceStereo(enable); }
    float* preciseBuffer() override { return m_precise.empty()?nullptr:m_precise.data(); }
    float* preciseSideBuffer() override { return m_preciseSide.empty()?nullptr:m_preciseSide.data(); }
    short* stereoSideBuffer() override { return m_side.empty()?nullptr:m_side.data(); }
    short* voiceScopeBuffer() override { return m_scope.empty()?nullptr:m_scope.data(); }

    void configurePlaySidDigi(sidmemory* mem) override { m_digi.configure(mem); }
    void poke(uint_least16_t addr,uint8_t data) override;
    uint8_t peek(uint_least16_t addr) override;
    bool getStatus() const { return m_status; }

    uint8_t read(uint_least8_t addr) override;
    void write(uint_least8_t addr, uint8_t data) override;

    // c64sid functions
    void reset(uint8_t volume) override;

    // Standard SID emu functions
    void clock() override;
    void startPlaybackFade() override { m_fadePosition = 0; }

    void sampling(float systemclock, float freq,
        SidConfig::sampling_method_t method, bool) override;

    void model(SidConfig::sid_model_t model, bool digiboost) override;

    // Specific to residfp
    void filter(bool enable);
    void filter6581Curve(double filterCurve);
    void filter6581Range(double adjustment);
    void filter8580Curve(double filterCurve);
    void combinedWaveforms(SidConfig::sid_cw_t cws);
};

}

#endif // RESIDFP_EMU_H
