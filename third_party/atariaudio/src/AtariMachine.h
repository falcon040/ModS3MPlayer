//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#pragma once
#include <stdint.h>
#include <deque>
#include "ym2149c.h"
#include "Mk68901.h"
#include "SteDac.h"
#include "Blitter.h"
#include "external/Musashi/m68k.h"
#include "external/Musashi/m68kops.h"

static	const	uint32_t	kAtariMachineRamSize = 4*1024*1024;				// you can reduce this to 512KiB if needed for tiny platform such as ESP32
static const	uint32_t	kAtariMachineGemdosAllocSize = 1*1024*1024;

class AtariMachine
{
public:
	AtariMachine();
	~AtariMachine();

	enum ExitCode
	{
		kCrash = (1 << 0),
		kReset = (1 << 1),
	};

	bool		Startup(uint32_t hostReplayRate, bool predictibleYm2149State = false, bool experimentalTiming = false);
	bool		Upload(const void* src, uint32_t addr, uint32_t size);
	bool 		PlayerTick(uint32_t musicDriverCallAddr);
	bool Healthy() const {return !m_faulted;}
	bool		Jsr(uint32_t addr, uint32_t d0);
	int16_t		ComputeNextSample(int16_t* stereo = nullptr,float* precise=nullptr);
	uint32_t	ComputeCurrentVisualLevels() const;

	unsigned int	memRead8(unsigned int address);
	unsigned int	memRead16(unsigned int address);
	void			memWrite8(unsigned int address, unsigned int value);
	void			memWrite16(unsigned int address, unsigned int value);
	int				TrapInstructionCallback(int v);
	void			ResetCb(void);
	void 			IllegalCb(void);
	void 			MuteVoices(uint32_t muteMask);
    void SetAnalogFilter(Ym2149c::AnalogFilter mode){m_ym2149.SetAnalogFilter(mode); }

private:
	static	const	uint32_t	RTE_INSTRUCTION_ADDR = 0x500;
	static	const	uint32_t	RESET_INSTRUCTION_ADDR = 0x502;

	// Peter Johnson used Xbios(32) (DoSound) for Arkanoid and Wizball!!
	void 		DoSoundTick();
	void		ConfigureReturnByRts();
	void		ConfigureReturnByRte();
	bool		JmpBinary(uint32_t pc, int timeOut50Hz, bool irq=false);
	void		Gemdos(int func, uint32_t a7);
	void		XBios(int func, uint32_t a7);
	void		XbiosTimerSet(int ctrlPort, int dataPort, int enablePort, int bit, int mask, int ctrlValue, int dataValue);

	struct PsgEvent { uint64_t cycle; uint8_t reg,value; };
    std::deque<PsgEvent> m_psgEvents;
    uint8_t m_psgSelect=0,m_psgRegs[14]{};
    bool m_cpuRunning=false,m_live=false;
    bool m_experimentalTiming=false;
    uint64_t m_hostCycles=0,m_cpuCursor=0,m_sliceBase=0,m_mwCycle=0;
    uint32_t m_hostRate=44100,m_hostPhase=0;
    uint64_t BusCycle();
    uint64_t m_mfpCycle=0;
    uint64_t m_returnCycle=0;
    bool m_sentinelReturn=false;
    void SyncMfp(uint64_t now);
    void RunTimersUntil(uint64_t target);
    void QueueIrqMarker(uint64_t cycle,bool inside);
    void SyncMicrowire(uint64_t);
    void PsgWrite(uint8_t,uint8_t);
    uint8_t PsgRead(uint8_t);
    int16_t RenderPsg();
    uint64_t m_lastPsgInstruction=~uint64_t(0);
    unsigned m_psgAccesses=0;
    void PsgWait();
    uint32_t m_doSndPtr;
	uint8_t m_doSndVal;
	uint8_t m_doSndDelay;
	uint8_t*	m_RAM;
	int			m_exitCode;
	bool m_faulted=false;
	uint32_t	m_nextGemdosMallocAd;
	uint32_t 	m_muteMask;
	Ym2149c		m_ym2149;
	Mk68901		m_mfp;
	SteDac		m_steDac;
	Blitter 	m_blitter;
	M68k m_cpu;
};
