//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#pragma once
#include <stdint.h>

class Mk68901
{

public:
	void	Reset(uint32_t hostReplayRate);
	bool Tick(int timerId); // standalone YM effects
    void AdvanceFrame(); // SNDH MFP pending/service register model
    bool TakeInterrupt(int timerId);
    void EnableCycleTiming() { m_cycleTiming=true; m_legacyRegisters=false; }
    void EnableLegacyCompatibility() { m_cycleTiming=false; m_legacyRegisters=true; m_regs[0x17]=0; }
    void AdvanceCycles(uint64_t cycles);
    uint64_t CyclesUntilEvent() const;
    uint32_t VectorAddress(int timerId) const;

	enum eTimerName
	{
		eTimerA = 0,
		eTimerB,
		eTimerC,
		eTimerD,
		eGpi7,
	};

	uint8_t		Read8(int port);
	uint16_t	Read16(int port);
	void		Write8(int port, uint8_t data);				// Write a 8bits value to a MFP register
	void		Write16(int port, uint16_t data);				// Write a 16bits value on MFP register
	void		SetSteDacExternalEvent() { ++m_timers[eTimerA].externalEvents; ++m_timers[eGpi7].externalEvents; }

private:
	struct Timer
	{
		bool	enable;
		bool	mask;
		int		controlRegister;
		uint8_t	dataRegister;
		uint8_t	dataRegisterInit;
		uint32_t innerClock;
		uint32_t externalEvents;
        uint64_t cyclePhase;

		void	Reset();
		bool	Tick(uint32_t hostReplayRate);
		void	SetER(bool _enable);
		void	SetDR(uint8_t data);
		void	SetCR(uint8_t data) { controlRegister = data; }
		void	SetMR(bool _mask) { mask = _mask; }
		void	Restart();
		bool	IsCounterMode() const { return ((controlRegister & 7) && (0 == (controlRegister & 8))); }

	};

	uint32_t m_hostReplayRate;
    uint64_t m_hblPhase=0;
    bool m_cycleTiming=false,m_legacyRegisters=false;
    uint16_t m_pending=0,m_service=0;
	uint8_t	m_regs[256];
	Timer	m_timers[5];
};

