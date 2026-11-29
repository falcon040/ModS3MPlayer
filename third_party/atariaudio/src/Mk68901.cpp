//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#include <assert.h>
#include <algorithm>
#include <limits>
#include "Mk68901.h"
#include "external/Musashi/m68k.h"

static const uint32_t kAtariMfpClock = 2457600;
static constexpr uint64_t kCpuClock=8021247;
static constexpr unsigned kDivisor[8]={0,4,10,16,50,64,100,200};
static const unsigned kIrq[5]={13,8,5,4,15};

void	Mk68901::Reset(uint32_t hostReplayRate)
{
	for (int i = 0; i < 256; i++)
		m_regs[i] = 0;

	for (int t = 0; t < 5; t++)
		m_timers[t].Reset();

	// by default on Atari OS timer C is enable (and even running, but we just enable)
	m_timers[eTimerC].enable = true;
	m_timers[eTimerC].mask = true;

	// gpi7 is not really a timer, "simulate" an event type timer with count=1 to make the code simpler
	m_timers[eGpi7].controlRegister = 1<<3;	// simulate event mode
	m_timers[eGpi7].dataRegisterInit = 1;	// event count always 1
	m_timers[eGpi7].dataRegister = 1;

	m_hostReplayRate = hostReplayRate;
    m_cycleTiming=false;m_legacyRegisters=false;m_hblPhase=0;m_pending=m_service=0;m_regs[0x17]=0x40;
}

void	Mk68901::Timer::Reset()
{
	controlRegister = 0;
	dataRegister = 0;
	dataRegisterInit=0;
	enable = false;
	mask = false;
	innerClock = 0;
	externalEvents = 0;
    cyclePhase=0;
}

void	Mk68901::Timer::Restart()
{
	innerClock = 0;
    cyclePhase=0;
	dataRegister = dataRegisterInit;
}

void	Mk68901::Timer::SetER(bool _enable)
{
	if ((enable ^ _enable) && (_enable && IsCounterMode()))
		Restart();
	enable = _enable;
}

void	Mk68901::Timer::SetDR(uint8_t data)
{
	dataRegisterInit = data;
	if (0 == controlRegister)
		Restart();
}

void	Mk68901::Write8(int port,uint8_t data)
{
	port &= 255;
	// Ignore unmapped even byte ports.
	if (port & 1)
	{
		auto control=[&](int id,int value){auto& t=m_timers[id];if(m_cycleTiming && t.controlRegister!=value)t.cyclePhase=0;t.SetCR(uint8_t(value));};
        auto enable=[&](int id,bool value){if(m_cycleTiming)m_timers[id].enable=value;else m_timers[id].SetER(value);};
        switch (port)
		{
		case 0x19:
			control(eTimerA,data&0xf);
			break;
		case 0x1b:
			control(eTimerB,data&0xf);
			break;
		case 0x1d:
			control(eTimerC,(data >> 4) & 7);
			control(eTimerD,data & 7);
			break;

		case 0x1f:
		case 0x21:
		case 0x23:
		case 0x25:
		{
			int timerId = (port - 0x1f) >> 1;
			m_timers[timerId].SetDR(data);
		}
		break;

		case 0x07:
            m_pending &= uint16_t(0x00ff|(uint16_t(data)<<8));
			enable(eTimerA,(data&(1 << 5)) != 0);
			enable(eTimerB,(data&(1 << 0)) != 0);
			enable(eGpi7,(data&(1 << 7)) != 0);
			break;
		case 0x09:
            m_pending &= uint16_t(0xff00|data);
			enable(eTimerC,(data&(1 << 5)) != 0);
			enable(eTimerD,(data&(1 << 4)) != 0);
			break;
		case 0x0b: m_pending &= uint16_t(0x00ff|(uint16_t(data)<<8)); break;
        case 0x0d: m_pending &= uint16_t(0xff00|data); break;
        case 0x0f: m_service &= uint16_t(0x00ff|(uint16_t(data)<<8)); break;
        case 0x11: m_service &= uint16_t(0xff00|data); break;
        case 0x17: if(!(data&8))m_service=0; break;
        case 0x13:
			m_timers[eTimerA].SetMR((data&(1 << 5)) != 0);
			m_timers[eTimerB].SetMR((data&(1 << 0)) != 0);
			m_timers[eGpi7].SetMR((data&(1 << 7)) != 0);
			break;
		case 0x15:
			m_timers[eTimerC].SetMR((data&(1 << 5)) != 0);
			m_timers[eTimerD].SetMR((data&(1 << 4)) != 0);
			break;
		default:
			break;
		}
		m_regs[port] = data;
	}

}

uint8_t	Mk68901::Read8(int port)
{
	port &= 255;
	uint8_t data = ~0;
	if (port & 1)
	{
		data = m_regs[port];
		switch (port)
		{
		case 0x0b: if(!m_legacyRegisters)data=uint8_t(m_pending>>8); break;
        case 0x0d: if(!m_legacyRegisters)data=uint8_t(m_pending); break;
        case 0x0f: if(!m_legacyRegisters)data=uint8_t(m_service>>8); break;
        case 0x11: if(!m_legacyRegisters)data=uint8_t(m_service); break;
        case 0x01:
			data = (m_regs[0x01] & 0x7f) | 0x80;
			break;

		case 0x1f:
		case 0x21:
		case 0x23:
		case 0x25:
		{
			const int timerId = (port - 0x1f) >> 1;
			data = m_timers[timerId].dataRegister;
		}
		break;

		default:
			break;
		}
	}

	return data;
}

uint16_t	Mk68901::Read16(int ad)
{
	return uint16_t(0xff00) | Read8(ad + 1);
}

void	Mk68901::Write16(int ad,uint16_t data)
{
	Write8(ad + 1, uint8_t(data));
}

bool	Mk68901::Tick(int timerId)
{
	return m_timers[timerId].Tick(m_hostReplayRate) && m_timers[timerId].mask;
}

bool	Mk68901::Timer::Tick(uint32_t hostReplayRate)
{
	bool ret = false;
	if (enable)
	{
		if (controlRegister==8)	// event-count mode; 9..15 approximate pulse-width as delay (as in Hatari)
		{
			while (externalEvents)
			{
				dataRegister--;
				if (0 == dataRegister)
				{
					dataRegister = dataRegisterInit;
					ret = true;
				}
				--externalEvents;
			}
		}
		else if (controlRegister & 7)
		{
			// timer counter mode
			static	const	int	s_Prescale[8] = { 0,kAtariMfpClock / 4,kAtariMfpClock / 10,kAtariMfpClock / 16,kAtariMfpClock / 50,kAtariMfpClock / 64,kAtariMfpClock / 100,kAtariMfpClock / 200 };
			innerClock += s_Prescale[controlRegister & 7];
			// most of the time this while will never loop
			while (innerClock >= hostReplayRate)
			{
				dataRegister--;
				if (0 == dataRegister)
				{
					dataRegister = dataRegisterInit;
					ret = true;
				}
				innerClock -= hostReplayRate;
			}
		}
	}

	externalEvents=0;
    return ret;
}

void Mk68901::AdvanceFrame(){
    m_hblPhase+=8021247;
    const uint64_t period=uint64_t(m_hostReplayRate)*512;
    if(m_hblPhase>=period){m_timers[eTimerB].externalEvents+=uint32_t(m_hblPhase/period);m_hblPhase%=period;}
    for(int i=0;i<5;++i)if(m_timers[i].Tick(m_hostReplayRate))m_pending|=uint16_t(1u<<kIrq[i]);
}
bool Mk68901::TakeInterrupt(int timerId){
    const uint16_t bit=uint16_t(1u<<kIrq[timerId]);
    if(!(m_pending&bit)||!m_timers[timerId].mask||(m_service&uint16_t(~(bit-1))))return false;
    m_pending &= uint16_t(~bit);
    if(m_regs[0x17]&8)m_service|=bit;
    return true;
}
uint32_t Mk68901::VectorAddress(int timerId) const { return uint32_t((m_regs[0x17]&0xf0)|kIrq[timerId])*4; }

// Exact rational MFP prescaler phase, independent of host audio rate.
void Mk68901::AdvanceCycles(uint64_t cycles){
    const uint64_t hbl=m_hblPhase+cycles;
    if(m_timers[eTimerB].controlRegister==8)
        m_timers[eTimerB].externalEvents+=uint32_t(hbl/512);
    m_hblPhase=hbl%512;
    for(int i=0;i<5;++i){
        auto& t=m_timers[i];uint64_t ticks=0;
        if(t.controlRegister==8)ticks=t.externalEvents;
        else if(unsigned div=kDivisor[t.controlRegister&7]){
            const uint64_t period=kCpuClock*div;
            const uint64_t phase=t.cyclePhase+cycles*kAtariMfpClock;
            ticks=phase/period;t.cyclePhase=phase%period;
        }
        t.externalEvents=0;
        if(!ticks)continue;
        const unsigned count=t.dataRegister?t.dataRegister:256;
        if(ticks<count){t.dataRegister=uint8_t(count-ticks);continue;}
        const unsigned reload=t.dataRegisterInit?t.dataRegisterInit:256;
        t.dataRegister=uint8_t(reload-(ticks-count)%reload);
        if(t.enable)m_pending|=uint16_t(1u<<kIrq[i]);
    }
}
uint64_t Mk68901::CyclesUntilEvent() const{
    uint64_t next=std::numeric_limits<uint64_t>::max();
    for(int i=0;i<5;++i){
        const auto& t=m_timers[i];
        if(!t.enable)continue;
        if(t.controlRegister==8){
            if(t.externalEvents)return 0;
            if(i==eTimerB)next=std::min(next,512-m_hblPhase);
        }else if(unsigned div=kDivisor[t.controlRegister&7]){
            const uint64_t count=t.dataRegister?t.dataRegister:256;
            const uint64_t remaining=count*kCpuClock*div-t.cyclePhase;
            next=std::min(next,(remaining+kAtariMfpClock-1)/kAtariMfpClock);
        }
    }
    return next;
}
