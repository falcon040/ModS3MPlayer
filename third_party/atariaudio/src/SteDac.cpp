//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#include <assert.h>
#include <algorithm>
#include <cmath>
#include "SteDac.h"
#include "Mk68901.h"

void	SteDac::Reset(uint32_t hostReplayRate)
{
	for (int i = 0; i < 256; i++)
		m_regs[i] = 0;
	m_hostReplayRate = hostReplayRate;
	m_samplePtr = 0; m_sampleEndPtr=0;
	m_innerClock = 0;
	m_microwireMask = 0;
	m_microwireShift = 0;
	m_microwireData = 0;
	m_masterVolume = 64; m_mixMode=1;
	m_masterGain=m_leftGain=m_rightGain=m_bassGain=m_trebleGain=1;
	m_bass=Shelf{}; m_treble=Shelf{}; UpdateTone();
    m_microwireCycles=0;
    m_fifoHead=m_fifoCount=0; m_hblPhase=0; m_refill=true;
	m_currentDacLevel = 0; m_side = 0;
	m_50Acc = 0; m_sideAcc = 0;
	m_50to25 = false;
}

void	SteDac::FetchSamplePtr()
{
	m_samplePtr = (m_regs[3] << 16) | (m_regs[5] << 8) | (m_regs[7]&0xfe);
	m_sampleEndPtr = (m_regs[0xf] << 16) | (m_regs[0x11] << 8) | (m_regs[0x13]&0xfe);
}

void	SteDac::Write8(int ad, uint8_t data)
{
	ad &= 0xff;
	if (ad & 1)
	{
		switch (ad)
		{
		case 0x1:
			if ((data & 1) && ((data^m_regs[1]) & 1))
			{
				// replay just started
				FetchSamplePtr();
                m_refill=true;
			}
			break;
		case 0x7:
		case 0x13:
			data &= 0xfe;
			break;
		case 0x21:
			if ((data & 0x83) != (m_regs[0x21]&0x83))
			{
				m_50Acc = 0; m_sideAcc = 0;
				m_50to25 = false;
                if(!(data&0x80) && (m_fifoHead&1)){
                    m_fifoHead=(m_fifoHead+1)&7;
                    if(m_fifoCount) --m_fifoCount;
                }
			}
			break;
		default:
			break;
		}

		m_regs[ad] = data;
	}
}

void	SteDac::Write16(int ad, uint16_t data)
{
	ad &= 0xff;
	if (0 == (ad & 1))
	{
		switch (ad)
		{
		case 0x22:
			if(!m_microwireShift){m_microwireData=data; m_microwireShift=16; m_microwireCycles=0;}
			break;
		case 0x24:
			if(!m_microwireShift) m_microwireMask = data;
			break;
		default:
			Write8(ad + 1, uint8_t(data));
			break;
		}
	}
}

uint8_t SteDac::Read8(int ad)
{
	ad &= 0xff;
	uint8_t data = ~0;
	if (ad & 1)
	{
		data = m_regs[ad];
		switch (ad)
		{
		case 0x09:	data = uint8_t(m_samplePtr >> 16);	break;
		case 0x0b:	data = uint8_t(m_samplePtr >> 8);	break;
		case 0x0d:	data = uint8_t(m_samplePtr >> 0);	break;
		}
	}
	return data;
}

uint16_t	SteDac::Read16(int ad)
{
	ad &= 0xff;
	uint16_t data = ~0;
	if (0 == (ad & 1))
	{
		switch (ad)
		{
		case 0x22:
			data = m_microwireShift ? uint16_t(uint32_t(m_microwireData)<<(16-m_microwireShift)):0;
			break;
		case 0x24:
			data = MicrowireTick();
			break;
		default:
			data = 0xff00 | Read8(ad + 1);
			break;
		}
	}
	return data;
}

int8_t	SteDac::FetchSample(const int8_t* atariRam, uint32_t ramSize, uint32_t atariAd)
{
	if (atariAd < ramSize)
		return atariRam[atariAd];
	return 0;
}

// Eight-byte STE prefetch queue. HBL cadence is an audio-only PAL approximation.
void SteDac::Refill(const int8_t* ram,uint32_t size,Mk68901& mfp){
    while((m_regs[1]&1) && m_fifoCount<=6){
        if(m_samplePtr>=m_sampleEndPtr || m_sampleEndPtr>size || m_samplePtr+1>=size){
            m_regs[1]&=0xfe; break;
        }
        m_fifo[(m_fifoHead+m_fifoCount)&7]=FetchSample(ram,size,m_samplePtr++);
        m_fifo[(m_fifoHead+m_fifoCount+1)&7]=FetchSample(ram,size,m_samplePtr++);
        m_fifoCount+=2;
        if(m_samplePtr==m_sampleEndPtr){
            mfp.SetSteDacExternalEvent();
            if(m_regs[1]&2) FetchSamplePtr(); else m_regs[1]&=0xfe;
        }
    }
}
int SteDac::Pull(const int8_t* ram,uint32_t size,Mk68901& mfp){
    if(!m_fifoCount) Refill(ram,size,mfp);
    if(!m_fifoCount) return 0;
    int v=m_fifo[m_fifoHead]; m_fifoHead=(m_fifoHead+1)&7; --m_fifoCount; return v;
}
int16_t SteDac::ComputeNextSample(const int8_t* ram,uint32_t size,Mk68901& mfp)
{
    static const uint32_t freq[4]={6258,12517,25033,50066};
    // 8.021247 MHz / 512 cycles, PAL HBL. No video subsystem required.
    m_hblPhase+=8021247;
    const uint64_t hbl=uint64_t(m_hostReplayRate)*512;
    if(m_refill || m_hblPhase>=hbl){m_hblPhase%=hbl; Refill(ram,size,mfp);m_refill=false;}
    m_innerClock+=freq[m_regs[0x21]&3];
    const bool stereo=!(m_regs[0x21]&0x80), fast=(m_regs[0x21]&3)==3;
    while(m_innerClock>=m_hostReplayRate){
        m_innerClock-=m_hostReplayRate;
        if(!(m_regs[1]&1) && !m_fifoCount){m_currentDacLevel=0;m_side=0;m_50Acc=m_sideAcc=0;m_50to25=false;continue;}
        int l=Pull(ram,size,mfp),r=stereo?Pull(ram,size,mfp):0;
        int mid=l+r,side=stereo?l-r:0;
        // Retain the original MS3/Quartet 50 kHz pair-average compatibility path.
        if(fast){m_50Acc+=mid;m_sideAcc+=side;m_50to25=!m_50to25;if(m_50to25)continue;
            mid=m_50Acc/2;side=m_sideAcc/2;m_50Acc=m_sideAcc=0;}
        m_currentDacLevel=int16_t(mid*m_masterVolume);m_side=side*m_masterVolume;
    }
    return m_currentDacLevel;
}

void SteDac::AdvanceMicrowire(uint32_t cycles){
    if(!m_microwireShift)return;
    uint64_t total=uint64_t(m_microwireCycles)+cycles;
    unsigned steps=unsigned(std::min<uint64_t>(m_microwireShift,total/8));
    m_microwireCycles=unsigned(total%8); m_microwireShift-=steps;
    if(!m_microwireShift) MicrowireProceed();
}
uint16_t SteDac::MicrowireTick(){
    unsigned n=(16-m_microwireShift)&15;
    return uint16_t((uint32_t(m_microwireMask)<<n)|(uint32_t(m_microwireMask)>>(16-n)));
}

void	SteDac::MicrowireProceed()
{
    // Scan contiguous runs of selected bits, MSB first. The leading address
    // must be binary 10; the final nine bits are command and parameter.
    uint16_t value=0; int count=0;
    for(int i=15;i>=-1;--i){
        if(i>=0 && (m_microwireMask&(1u<<i))){value=uint16_t((value<<1)|((m_microwireData>>i)&1));++count;continue;}
        if(count>=11 && ((value>>(count-2))&3)==2) break;
        count=0;value=0;
    }
    if(count>=11){
        {
			const int data = value & 0x3f;
			const int cmd = ((value >> 6) & 7);
			switch (cmd)
			{
				case 0: m_mixMode=data&3; break;
				case 1: m_bassGain=std::pow(10.0,(std::min(data&15,12)-6)/10.0); UpdateTone(); break;
				case 2: m_trebleGain=std::pow(10.0,(std::min(data&15,12)-6)/10.0); UpdateTone(); break;
				case 3: m_masterGain=std::pow(10.0,(std::min(data,40)-40)/10.0); break;
				case 4: m_rightGain=std::pow(10.0,(std::min(data&31,20)-20)/10.0); break;
				case 5: m_leftGain=std::pow(10.0,(std::min(data&31,20)-20)/10.0); break;
			default:
				break;
			}
		}
	}
}

// Shelf equations adapted from Hatari 2.6.1 src/dmaSnd.c,
// DmaSnd_Bass_Shelf / DmaSnd_Treble_Shelf (GPL-2.0-or-later).
// LMC1992 IIR code Copyright David Savinkoff 2010.
// Cascaded first-order sections, per-instance state, double precision;
// coefficients calculated at the actual render rate, including 384 kHz.
void SteDac::UpdateTone(){
    const double pi=3.14159265358979323846;
    double t=std::tan(pi*118.2763/m_hostReplayRate),g=m_bassGain,k=std::min(1.0,g);
    m_bass.a=(t-k)/(t+k);
    const double b=(1+m_bass.a)*(g-1)*0.5;
    m_bass.b0=1+b;m_bass.b1=m_bass.a+b;
    t=std::tan(pi*std::min(8438.756,0.4*m_hostReplayRate)/m_hostReplayRate);g=m_trebleGain;k=t*std::min(1.0,g);
    m_treble.a=(k-1)/(k+1);
    const double h=(1-m_treble.a)*(g-1)*0.5;
    m_treble.b0=1+h;m_treble.b1=m_treble.a-h;
}
double SteDac::Filter(Shelf& f,int c,double x){
    double y=f.b0*x+f.b1*f.x[c]-f.a*f.y[c];
    f.x[c]=x;f.y[c]=y;return y;
}

// Digital approximation of the STE LMC1992 analog tone controls.
void SteDac::Mix(int ym,int ymSide,int dma,int dmaSide,int16_t* stereo,int16_t& mono,float* precise)
{
    // Stock STE: only input 1 mixes the PSG; nominal -12 dB mode is unwired.
    const double yg=m_mixMode==1?1.0:0.0;
    // Fixed 20% headroom (-1.94 dB) before the PCM16 mid/side limits.
    // Scale both components equally; keep the LMC controls and filter response intact.
    constexpr double mixHeadroom=0.8;
    const double mid=std::clamp((ym*yg+dma)*mixHeadroom,-32768.0,32767.0);
    const double head=std::min(32767.0-mid,mid+32768.0);
    const double side=std::clamp((ymSide*yg+dmaSide)*mixHeadroom,-head,head);
    double out[2]={mid+side,mid-side};
    for(int i=0;i<2;++i){
        out[i]=Filter(m_bass,i,out[i]);
        out[i]=Filter(m_treble,i,out[i]);
        out[i]*=m_masterGain*(i?m_rightGain:m_leftGain);
        out[i]=std::clamp(out[i],-32768.0,32767.0);
    }
    if(precise){precise[0]=float(out[0]/32768.);precise[1]=float(out[1]/32768.);}
    mono=int16_t(std::lround((out[0]+out[1])*0.5));
    if(stereo){stereo[0]=int16_t(std::lround(out[0]));stereo[1]=int16_t(std::lround(out[1]));}
}
