//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#pragma once
#include <stdint.h>

class Mk68901;
class SteDac
{
public:
	void		Reset(uint32_t hostReplayRate);
    void AdvanceMicrowire(uint32_t cpuCycles);

	void		Write8(int ad, uint8_t data);
	void		Write16(int ad, uint16_t data);
	uint8_t		Read8(int ad);
	uint16_t	Read16(int ad);

	int16_t		ComputeNextSample(const int8_t* atariRam, uint32_t ramSize, Mk68901& mfp);
	uint32_t	GetCurrentVisualLevel() const { return uint32_t(m_currentDacLevel >> 8)&255; };
int Side() const { return m_side; }
	void Mix(int ym, int ymSide, int dma, int dmaSide, int16_t* stereo, int16_t& mono,float* precise=nullptr);
private:
	int m_side = 0, m_sideAcc = 0;
	void		FetchSamplePtr();
	int8_t		FetchSample(const int8_t* atariRam, uint32_t ramSize, uint32_t atariAd);
	uint16_t	MicrowireTick();
	void		MicrowireProceed();
	uint32_t	m_hostReplayRate;
	uint32_t	m_samplePtr;
	uint32_t	m_sampleEndPtr;
	uint32_t	m_innerClock;
	uint16_t	m_microwireMask;
	uint16_t	m_microwireData;
	int			m_microwireShift;
	uint8_t		m_regs[256];
	int m_masterVolume;
	int m_mixMode=1;
	double m_masterGain=1, m_leftGain=1, m_rightGain=1, m_bassGain=1, m_trebleGain=1;
	struct Shelf { double a=0,b0=1,b1=0; double x[2]{},y[2]{}; };
    Shelf m_bass,m_treble;
    void UpdateTone();
    static double Filter(Shelf&, int channel, double input);
    uint32_t m_microwireCycles=0;
    int8_t m_fifo[8]{};
    unsigned m_fifoHead=0,m_fifoCount=0;
    uint64_t m_hblPhase=0;
    bool m_refill=true;
    void Refill(const int8_t*,uint32_t,Mk68901&);
    int Pull(const int8_t*,uint32_t,Mk68901&);
	bool m_50to25;
	int m_50Acc;
	int16_t m_currentDacLevel;
};
