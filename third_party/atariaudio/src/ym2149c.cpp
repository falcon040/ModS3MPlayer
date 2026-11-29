//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#include <assert.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include "ym2149c.h"
#include "ym2149_tables.h"

static std::atomic<uint32_t> sRndSeed{1};
// this rnd func is only used at init time to randomize the square oscillator state
// (it's *not* the ym2149 noise RNG)
uint16_t stdLibRand()
{
	uint32_t seed=sRndSeed.load(std::memory_order_relaxed),next;
	do{next=seed*214013u+2531011u;}while(!sRndSeed.compare_exchange_weak(seed,next,std::memory_order_relaxed));
	return uint16_t((next>>16)&0x7fff);
}

void	Ym2149c::Reset(uint32_t hostReplayRate, uint32_t ymClock, bool predictibleYm2149State)
{

	if (predictibleYm2149State)
		m_toneEdges = 0;
	else
		m_toneEdges = (stdLibRand()&((1<<10)|(1<<5)|(1<<0)))*0x1f;		// YM internal edge state are un-predictable

	for (int v = 0; v < 3; v++)
	{
		m_toneCounter[v] = 0;
		m_tonePeriod[v] = 0;
		m_edgeNeedReset[v] = false;
	}
	m_envCounter = 0;
	m_noiseCounter = 0;
	m_envPeriod = 0;
	m_noisePeriod = 0;
	m_currentNoiseMask = ~0;

	MuteVoices(0);	// do not mute anything
	m_insideTimerIrq = false;
	m_hostReplayRate = hostReplayRate;
	// operate at original YM freq divided by 8 (so 250Khz, as nothing runs faster in the chip)
	m_ymClockOneEighth = ymClock/8;
	m_noiseRndRack = 1;
	m_noiseHalf = 0;
	for (int r=0;r<14;r++)
		WriteReg(r, (7==r)?0x3f:0);
	m_selectedReg = 0;
	m_innerCycle = 0; m_haveTick=false; m_filter=AnalogFilter::Unfiltered;
    m_filterL=m_filterR=0;
    // Continuous-time pole approximation to the asymmetric STF/PWM model
    // described in Hatari 2.6.1 sound.c; rates remain constant at all OS levels.
    m_rise=-std::expm1(-6.283185307179586*7700/hostReplayRate);
    m_fall=-std::expm1(-6.283185307179586*2100/hostReplayRate);
    m_pwm=m_rise;
	m_lastTick = 0; m_lastSide=m_side=m_sideSum=0;m_preciseMid=m_preciseSide=0;
	for(auto& v:m_sideHistory) v=0;
	m_envPos = 0;
	m_currentVisualLevels = 0;
	m_dcAdjustPos = 0;
	m_dcAdjustLength=int(std::clamp<uint64_t>((uint64_t(hostReplayRate)*2048+22050)/44100,1,kDcAdjustMax));
	m_dcAdjustSum = 0;
	for (int i=0;i<m_dcAdjustLength;i++)
		m_dcAdjustBuffer[i] = 0;
}

void	Ym2149c::WritePort(uint8_t port, uint8_t value)
{
	if (port & 2)
		WriteReg(m_selectedReg, value);
	else
		m_selectedReg = value;
}

void	Ym2149c::WriteReg(int reg, uint8_t value)
{
	if ((unsigned int)reg < 14)
	{
		static const uint8_t regMask[14] = { 0xff,0x0f,0xff,0x0f,0xff,0x0f,0x1f,0x3f,0x1f,0x1f,0x1f,0xff,0xff,0x0f };
		m_regs[reg] = value & regMask[reg];

		switch (reg)
		{
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		{
			const int voice = reg >> 1;
			m_tonePeriod[voice] = (m_regs[voice * 2 + 1] << 8) | m_regs[voice * 2];
/*
			// when period change and counter is above, counter will restart at next YM cycle
			// but there is some delay if you do that on 3 voices using CPU. Simulate this delay
			// with empirical offset
			if (m_toneCounter[voice] >= m_tonePeriod[voice])
				m_toneCounter[voice] = voice * 8;
*/
			if (m_tonePeriod[voice] <= 1)
			{
				if (m_insideTimerIrq)
					m_edgeNeedReset[voice] = true;
			}
			break;
		}
		case 6:
			m_noisePeriod = m_regs[6];
			break;
		case 7:
		{
			static const uint32_t masks[8] = { 0x0000,0x001f,0x03e0,0x03ff,0x7c00,0x7c1f,0x7fe0,0x7fff };
			m_toneMask = masks[value & 0x7];
			m_noiseMask = masks[(value >> 3) & 0x7];
		}
			break;
		case 11:
		case 12:
			m_envPeriod = (m_regs[12] << 8) | m_regs[11];
			break;
		case 13:
		{
			static const uint8_t shapeToEnv[16] = { 0,0,0,0,1,1,1,1,2,3,4,5,6,7,8,9 };
			m_pCurrentEnv = s_envData + (shapeToEnv[m_regs[13]] * 32 * 4);
			m_envPos = -64;
			m_envCounter = 0;
			break;
		}
		default:
			break;
		}
	}
}

uint8_t Ym2149c::ReadPort(uint8_t port) const
{
	if (0 == (port & 2))
		return m_selectedReg<14 ? m_regs[m_selectedReg] : 0xff;
	return ~0;
}

int16_t	Ym2149c::dcAdjust(int16_t v)
{
	m_dcAdjustSum -= m_dcAdjustBuffer[m_dcAdjustPos];
	m_dcAdjustSum += v;
	m_dcAdjustBuffer[m_dcAdjustPos] = v;
	m_dcAdjustPos++;
	if(m_dcAdjustPos>=m_dcAdjustLength)m_dcAdjustPos=0;
	int32_t avg=m_dcAdjustSum/m_dcAdjustLength;
	if(m_dcAdjustSum<0 && m_dcAdjustSum%m_dcAdjustLength)--avg;
	m_preciseMid=std::clamp(float(v)-float(double(m_dcAdjustSum)/m_dcAdjustLength),-32768.f,32767.f);
	int32_t ov=int32_t(v)-avg;
	// max amplitude is 15bits (not 16) so dc adjuster should never overshoot
	return int16_t(std::clamp(ov,-32768,32767));
}

int16_t Ym2149c::dcAdjustStereo(int16_t mid,int side){
    side=std::clamp(side,-32768,32767);
    m_sideSum+=side-m_sideHistory[m_dcAdjustPos];m_sideHistory[m_dcAdjustPos]=int16_t(side);
    int avg=m_sideSum/m_dcAdjustLength;if(m_sideSum<0&&m_sideSum%m_dcAdjustLength)--avg;
    m_preciseSide=float(side)-float(double(m_sideSum)/m_dcAdjustLength);m_side=side-avg;return dcAdjust(mid);
}

// Tick internal YM2149 state machine at 250Khz ( 2Mhz/8 )
int Ym2149c::Tick()
{

	// three voices at same time
	uint32_t vmask = (m_toneEdges | m_toneMask) & (m_currentNoiseMask | m_noiseMask);

	// update internal state
	for (int v = 0; v < 3; v++)
	{
		m_toneCounter[v]++;
		if (m_toneCounter[v] >= m_tonePeriod[v])
		{
			m_toneEdges ^= 0x1f<<(v*5);
			m_toneCounter[v] = 0;
		}
		if ( 0 == m_tonePeriod[v])			// at highest rate, consider edge always 1 (classic STF sample sound mode)
			vmask |= 0x1f<<(v*5);
	}

	m_envCounter++;
	if ( m_envCounter >= m_envPeriod )
	{
		m_envPos++;
		if (m_envPos > 0)
			m_envPos &= 63;
		m_envCounter = 0;
	}

	// noise state machine is running half speed
	m_noiseHalf ^= 1;
	if (m_noiseHalf)
	{
		// noise
		m_noiseCounter++;
		if (m_noiseCounter >= m_noisePeriod)
		{
			m_currentNoiseMask = ((m_noiseRndRack ^ (m_noiseRndRack >> 2))&1) ? ~0 : 0;
			m_noiseRndRack = (m_noiseRndRack >> 1) | ((m_currentNoiseMask&1) << 16);
			m_noiseCounter = 0;
		}
	}

	const uint32_t envLevel = m_pCurrentEnv[m_envPos + 64];
	uint32_t levels;
	levels  = ((m_regs[8] & 0x10) ? envLevel : ((m_regs[8]<<1)|1)) << 0;
	levels |= ((m_regs[9] & 0x10) ? envLevel : ((m_regs[9]<<1)|1)) << 5;
	levels |= ((m_regs[10] & 0x10) ? envLevel : ((m_regs[10]<<1)|1)) << 10;
	levels &= vmask;
	assert(levels < 0x8000);

	levels &= m_enableMask;		// ability to artificially mute some voices

	m_currentVisualLevels = uint16_t(levels);

	// Keep the measured mono mix; derive A/C difference with B present.
	m_lastSide=int(s_ym2149RecordedMixTable[levels & 0x03ff])-int(s_ym2149RecordedMixTable[levels & 0x7fe0]);
	return s_ym2149RecordedMixTable[levels];
}

void Ym2149c::MuteVoices(uint32_t muteMask)
{
	m_enableMask = 0;
	for (int i = 0; i < 3; i++)
		m_enableMask |= muteMask&(1 << i) ? 0 : 31 << (i * 5);
}

// called at host replay rate ( like 48Khz )
// internally update YM chip state machine at 250Khz and average output for each host sample
void Ym2149c::SetAnalogFilter(AnalogFilter mode)
{
    m_filter=mode; m_filterL=m_filterR=0;
}

void Ym2149c::BeginSample(){m_sampleMid=m_sampleSide=0;}
void Ym2149c::AdvanceSamplePart(uint32_t left){
    if(!m_ymClockOneEighth || !m_hostReplayRate)return;
    while(left){
        if(!m_haveTick || !m_innerCycle){
            m_lastTick=Tick();m_haveTick=true;m_innerCycle=m_hostReplayRate;
        }
        uint32_t part=std::min(left,m_innerCycle);
        m_sampleMid+=int64_t(m_lastTick)*part;m_sampleSide+=int64_t(m_lastSide)*part;
        left-=part;m_innerCycle-=part;
    }
}
int16_t Ym2149c::ComputeNextSample(){
    BeginSample();AdvanceSamplePart(m_ymClockOneEighth);return FinishSample();
}
int16_t Ym2149c::FinishSample(){
    if(!m_ymClockOneEighth)return 0;
    return FilterAndAdjust(int(m_sampleMid/m_ymClockOneEighth),int(m_sampleSide/m_ymClockOneEighth));
}

// Reference AtariAudio/STE Extended phase accumulator. In particular,
// keep IRQ envelope/square-sync edge changes atomic between host samples.
int16_t Ym2149c::ComputeLegacySample(){
    if(!m_ymClockOneEighth || !m_hostReplayRate)return 0;
    if(m_innerCycle>=m_ymClockOneEighth){
        m_innerCycle-=m_ymClockOneEighth;
        return FilterAndAdjust(m_lastTick,m_lastSide);
    }
    int acc=0,sideAcc=0,count=0;
    do{
        m_lastTick=Tick();acc+=m_lastTick;sideAcc+=m_lastSide;++count;
        m_innerCycle+=m_hostReplayRate;
    }while(m_innerCycle<m_ymClockOneEighth);
    m_innerCycle-=m_ymClockOneEighth;
    return FilterAndAdjust(acc/count,sideAcc/count);
}

int16_t Ym2149c::FilterAndAdjust(int m,int d){
    if(m_filter!=AnalogFilter::Unfiltered){
        const double l=m+d, r=m-d;
        auto step=[&](double x,double& y){
            double a=m_filter==AnalogFilter::PWM?(x>=y?1.0:m_pwm):(x>=y?m_rise:m_fall);
            y+=a*(x-y); return y;
        };
        double fl=step(l,m_filterL), fr=step(r,m_filterR);
        m=int(std::lround((fl+fr)*0.5));d=int(std::lround((fl-fr)*0.5));
    }
    return dcAdjustStereo(int16_t(std::clamp(m,-32768,32767)),d);
}

#define	k15toS8(a)	((((a*127)>>15)+63)^0x80)	// signed 8bits value for oscillators viewing display per voice
static const uint32_t	s_ViewVolTab[16*2] =
{
	k15toS8(152),k15toS8(181),k15toS8(215),k15toS8(255),
	k15toS8(304),k15toS8(362),k15toS8(430),k15toS8(511),
	k15toS8(608),k15toS8(724),k15toS8(861),k15toS8(1023),
	k15toS8(1217),k15toS8(1448),k15toS8(1722),k15toS8(2047),
	k15toS8(2435),k15toS8(2896),k15toS8(3444),k15toS8(4095),
	k15toS8(4870),k15toS8(5792),k15toS8(6888),k15toS8(8191),
	k15toS8(9741),k15toS8(11584),k15toS8(13776),k15toS8(16383),
	k15toS8(19483),k15toS8(23169),k15toS8(27553),k15toS8(32767)
};

uint32_t Ym2149c::ComputeCurrentVisualLevels() const
{
	const unsigned int indexA = (m_currentVisualLevels >> 0) & 31;
	const unsigned int indexB = (m_currentVisualLevels >> 5) & 31;
	const unsigned int indexC = (m_currentVisualLevels >> 10) & 31;
	uint32_t visualLevels = (s_ViewVolTab[indexA] << 0) | (s_ViewVolTab[indexB] << 8) | (s_ViewVolTab[indexC] << 16);
	return visualLevels;
}

void	Ym2149c::InsideTimerIrq(bool inside)
{
	if (!inside)
	{
		// when exiting timer IRQ code, do any pending edge reset ( "square-sync" modern fx )
		for (int v = 0; v < 3; v++)
		{
			if (m_edgeNeedReset[v])
			{
				m_toneEdges ^= 0x1f<<(v*5);
				m_toneCounter[v] = 0;
				m_edgeNeedReset[v] = false;
			}
		}
	}
	m_insideTimerIrq = inside;
}
