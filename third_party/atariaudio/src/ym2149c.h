//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#pragma once
#include <stdint.h>

class Ym2149c
{
public:

	void Reset(uint32_t hostReplayRate, uint32_t ymClock, bool predictibleState = false);
	void	WritePort(uint8_t port, uint8_t value);
	uint8_t ReadPort(uint8_t port) const;
	int16_t ComputeNextSample();
    int16_t ComputeLegacySample(); // STE Extended reference averaging; do not mix phase modes within a stream
    // Integrate register events within a render frame using integer phase units.
    uint32_t SampleUnits() const { return m_ymClockOneEighth; }
    void BeginSample();
    void AdvanceSamplePart(uint32_t units);
    int16_t FinishSample();
	int Side() const { return m_side; }
    float PreciseMid() const {return m_preciseMid;}
    float PreciseSide() const {return m_preciseSide;}
	void	InsideTimerIrq(bool inside);

	uint32_t ComputeCurrentVisualLevels() const; // only used for some player visual, contains 3 YM voices volume and STE DAC in 8888 format

	enum class AnalogFilter { Unfiltered, STF, PWM };
	void SetAnalogFilter(AnalogFilter mode);
	void MuteVoices(uint32_t muteMask);
	int16_t		dcAdjust(int16_t v);
	int16_t dcAdjustStereo(int16_t mid,int side);

private:
	void	WriteReg(int reg, uint8_t value);
	int Tick();
    int16_t FilterAndAdjust(int mid,int side);

	static constexpr unsigned kDcAdjustMax=18000; // 2048 samples at 44.1 kHz, scaled to preserve the time constant.
	int m_dcAdjustLength=2048;

	int			m_selectedReg;
	const uint8_t* m_pCurrentEnv;
	uint32_t	m_ymClockOneEighth;
	uint32_t	m_hostReplayRate;
	uint32_t	m_toneCounter[3];
	uint32_t	m_tonePeriod[3];
	uint32_t	m_toneEdges;

	uint32_t	m_envCounter;
	int			m_envPos;
	uint32_t	m_envPeriod;
	uint32_t	m_noiseCounter;
	uint32_t	m_noisePeriod;
	uint32_t	m_toneMask;
	uint32_t	m_noiseMask;
	uint32_t	m_noiseRndRack;
	uint32_t	m_currentNoiseMask;
	uint16_t 	m_currentVisualLevels;
	int16_t		m_dcAdjustBuffer[kDcAdjustMax];
	int32_t		m_dcAdjustPos;
	int32_t		m_dcAdjustSum;
	uint8_t		m_regs[14];
	uint32_t m_innerCycle; // phase accumulator (legacy) or remaining tick duration (weighted)
    bool m_haveTick=false;
    int64_t m_sampleMid=0,m_sampleSide=0;
    AnalogFilter m_filter=AnalogFilter::Unfiltered;
    double m_filterL=0, m_filterR=0, m_rise=0, m_fall=0, m_pwm=0;
	int m_lastTick;
	int m_lastSide=0, m_side=0, m_sideSum=0;
    float m_preciseMid=0,m_preciseSide=0;
	int16_t m_sideHistory[kDcAdjustMax];
	uint32_t 	m_noiseHalf;
	uint32_t 	m_enableMask;
	bool		m_insideTimerIrq;
	bool		m_edgeNeedReset[3];
};
