/*-----------------------------------------------------------------------------

	ST-Sound ( YM files player library )

	Copyright (C) 1995-1999 Arnaud Carre ( http://leonard.oxg.free.fr )

	Extended YM-2149 Emulator, with ATARI music demos effects.
	(SID-Like, Digidrum, Sync Buzzer, Sinus SID and Pattern SID)

-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------

	This file is part of ST-Sound

	ST-Sound is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	ST-Sound is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with ST-Sound; if not, write to the Free Software
	Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

-----------------------------------------------------------------------------*/


#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "Ym2149Ex.h"

extern	int	bSoundFilter;

//-------------------------------------------------------------------
// env shapes.
//-------------------------------------------------------------------
static	int Env00xx[8]={ 1,0,0,0,0,0,0,0 };
static	int	Env01xx[8]={ 0,1,0,0,0,0,0,0 };
static	int Env1000[8]={ 1,0,1,0,1,0,1,0 };
static	int Env1001[8]={ 1,0,0,0,0,0,0,0 };
static	int Env1010[8]={ 1,0,0,1,1,0,0,1 };
static	int Env1011[8]={ 1,0,1,1,1,1,1,1 };
static	int Env1100[8]={ 0,1,0,1,0,1,0,1 };
static	int Env1101[8]={ 0,1,1,1,1,1,1,1 };
static	int Env1110[8]={ 0,1,1,0,0,1,1,0 };
static	int	Env1111[8]={ 0,1,0,0,0,0,0,0 };
static	int *EnvWave[16] = {Env00xx,Env00xx,Env00xx,Env00xx,
							Env01xx,Env01xx,Env01xx,Env01xx,
							Env1000,Env1001,Env1010,Env1011,
							Env1100,Env1101,Env1110,Env1111};

static const unsigned short ymVolumeTable[16] =
{20,53,88,125,193,258,385,525,753,1029,1523,2077,3110,4395,7073,10922};


//----------------------------------------------------------------------
// Very cool and fast DC Adjuster ! This is the *new* stuff of that
// package coz I get that idea working on SainT in 2004 !
// ( almost everything here is from 1995 !)
//----------------------------------------------------------------------
CDcAdjuster::CDcAdjuster()
{
	Reset();
}

void	CDcAdjuster::Reset(void)
{
	for (int i=0;i<m_length;i++)
		m_buffer[i] = 0;

	m_pos = 0;
	m_sum = 0;
}

void CDcAdjuster::SetRate(unsigned rate) { m_length = std::clamp(int(uint64_t(rate)*512/44100),1,8192); Reset(); }

void	CDcAdjuster::AddSample(int sample)
{
	m_sum -= m_buffer[m_pos];
	m_sum += sample;

	m_buffer[m_pos] = sample;
	if (++m_pos == m_length) m_pos = 0;
}




static	unsigned char *ym2149EnvInit(unsigned char *pEnv,int a,int b)
{
int i;
int d;

		d = b-a;
		a *= 15;
		for (i=0;i<16;i++)
		{
			*pEnv++ = (unsigned char)a;
			a += d;
		}
		return pEnv;
}


CYm2149Ex::CYm2149Ex(uint32_t masterClock,int prediv,uint32_t playRate)
{
int i,env;


		frameCycle = 0;

	//--------------------------------------------------------
	// build env shapes.
	//--------------------------------------------------------
		
		for (env=0;env<16;env++)
		{
			int *pse = EnvWave[env];
			for (int phase=0;phase<4;phase++)
			{
				ym2149EnvInit(&envData[env][phase/2][(phase%2)*16],pse[phase*2+0],pse[phase*2+1]);
			}
		}

		internalClock = masterClock/prediv;		// YM at 2Mhz on ATARI ST
		replayFrequency = playRate;
        m_dcAdjust.SetRate(playRate);
        for (auto& dc : voiceDc) dc.SetRate(playRate);				// DAC at 44.1Khz on PC
		cycleSample = 0;

	// Set volume voice pointers.
		pVolA = &volA;
		pVolB = &volB;
		pVolC = &volC;

	// Reset YM2149
		reset();


}

CYm2149Ex::~CYm2149Ex()
{
}

void	CYm2149Ex::setClock(uint32_t _clock)
{
		internalClock = _clock;
}


uint32_t CYm2149Ex::toneStepCompute(int rHigh,int rLow)
{
double step;
unsigned int istep;
int per;


	per = rHigh&15;
	per = (per<<8)+rLow;
	if (per<=5) 
	{
		return 0;
	}

	step = internalClock;
	step /= ((double)per*8.0*(double)replayFrequency);
	step *= 32768.0*65536.0;
	istep = static_cast<uint32_t>(std::fmod(step,4294967296.0));
	return istep;
}

uint32_t CYm2149Ex::noiseStepCompute(int rNoise)
{
double step;
unsigned int istep;
int per;


	per = (rNoise&0x1f);
	if (per<3)
	{
		return 0;
	}
	step = internalClock;
	step /= ((double)per*8.0*(double)replayFrequency);
	step *= 65536.0/2.0;
	istep = static_cast<uint32_t>(std::fmod(step,4294967296.0));
	return istep;
}

unsigned	int	CYm2149Ex::rndCompute(void)
{
		int	rBit = (rndRack&1) ^ ((rndRack>>2)&1);
		rndRack = (rndRack>>1) | (rBit<<16);
		return (rBit ? 0 : 0xffff);
}

uint32_t CYm2149Ex::envStepCompute(int rHigh,int rLow)
{
double step;
unsigned int istep;
int per;


	per = rHigh;
	per = (per<<8)+rLow;
        if (!per) per = 1;
	step = internalClock;
	step /= ((double)per*512.0*(double)replayFrequency);
	step *= 65536.0*65536.0;
	istep = static_cast<uint32_t>(std::fmod(step,4294967296.0));
	return istep;
}


void	CYm2149Ex::reset(void)
{
        memset(registers,0,sizeof(registers));
        stepA=stepB=stepC=posA=posB=posC=noiseStep=noisePos=envStep=envPos=0;
        volA=volB=volC=volE=0;
        syncBuzzerStep=0; syncBuzzerShape=0;
        for (auto& dc : voiceDc) dc.Reset();
		writeRegister(7,0x3f);
		writeRegister(8,0);
		writeRegister(9,0);
		writeRegister(10,0);
		currentNoise = 0xffff;
		rndRack = 1;
		sidStop(0);
		sidStop(1);
		sidStop(2);

		envShape = 0;
		envPhase = 0;
		envPos = 0;

		m_dcAdjust.Reset();


		memset(specialEffect,0,sizeof(specialEffect));

		bSyncBuzzer = YM_FALSE;

}


void	CYm2149Ex::sidVolumeCompute(int voice,int *pVol)
{

		struct	YmSpecialEffect	*pVoice = specialEffect+voice;

		if (pVoice->bSid)
		{
			if (pVoice->sidPos & (uint32_t(1)<<31))
				writeRegister(8+voice,pVoice->sidVol);
			else
				writeRegister(8+voice,0);
		}
		else if (pVoice->bDrum)
		{
//			writeRegister(8+voice,pVoice->drumData[pVoice->drumPos>>DRUM_PREC]>>4);

			*pVol = (pVoice->drumData[pVoice->drumPos>>DRUM_PREC] * 255) / 6;

			switch (voice)
			{
				case 0:
					pVolA = &volA;
					mixerTA = 0xffff;
					mixerNA = 0xffff;
					break;
				case 1:
					pVolB = &volB;
					mixerTB = 0xffff;
					mixerNB = 0xffff;
					break;
				case 2:
					pVolC = &volC;
					mixerTC = 0xffff;
					mixerNC = 0xffff;
					break;
			}

			pVoice->drumPos += pVoice->drumStep;
			if ((pVoice->drumPos>>DRUM_PREC) >= pVoice->drumSize)
			{
				pVoice->bDrum = 0;
			}

		}
}

signed short CYm2149Ex::nextSample(void)
{
int vol;
int bt,bn;

		if (noisePos&0xffff0000)
		{
			currentNoise ^= rndCompute();
			noisePos &= 0xffff;
		}
		bn = currentNoise;

		volE = ymVolumeTable[envData[envShape][envPhase][envPos>>(32-5)]];

		sidVolumeCompute(0,&volA);
		sidVolumeCompute(1,&volB);
		sidVolumeCompute(2,&volC);

	//---------------------------------------------------
	// Tone+noise+env+DAC for three voices !
	//---------------------------------------------------
		bt = ((posA & 0x80000000u ? 0xffffu : 0u) | mixerTA) & (bn | mixerNA);
		vol = voiceSample[0] = (*pVolA)&bt;
		bt = ((posB & 0x80000000u ? 0xffffu : 0u) | mixerTB) & (bn | mixerNB);
		vol += (voiceSample[1] = (*pVolB)&bt);
		bt = ((posC & 0x80000000u ? 0xffffu : 0u) | mixerTC) & (bn | mixerNC);
		vol += (voiceSample[2] = (*pVolC)&bt);

	//---------------------------------------------------
	// Inc
	//---------------------------------------------------
		posA += stepA;
		posB += stepB;
		posC += stepC;
		noisePos += noiseStep;
		envPos += envStep;
		if (envPhase==0)
		{
			if (envPos<envStep)
			{
				envPhase = 1;
			}
		}

		specialEffect[0].sidPos += specialEffect[0].sidStep;
		specialEffect[1].sidPos += specialEffect[1].sidStep;
		specialEffect[2].sidPos += specialEffect[2].sidStep;

	//---------------------------------------------------
	// Normalize process
	//---------------------------------------------------
		m_dcAdjust.AddSample(vol);
		return (vol - m_dcAdjust.GetDcLevel());
}


int		CYm2149Ex::readRegister(int reg)
{
		if ((reg>=0) && (reg<=13)) return registers[reg];
		else return -1;
}

void	CYm2149Ex::writeRegister(int reg,int data)
{

		switch (reg)
		{
		case 0:
			registers[0] = data&255;
			stepA = toneStepCompute(registers[1],registers[0]);
			if (!stepA) posA = (uint32_t(1)<<31);		// Assume output always 1 if 0 period (for Digi-sample !)
			break;

		case 2:
			registers[2] = data&255;
			stepB = toneStepCompute(registers[3],registers[2]);
			if (!stepB) posB = (uint32_t(1)<<31);		// Assume output always 1 if 0 period (for Digi-sample !)
			break;

		case 4:
			registers[4] = data&255;
			stepC = toneStepCompute(registers[5],registers[4]);
			if (!stepC) posC = (uint32_t(1)<<31);		// Assume output always 1 if 0 period (for Digi-sample !)
			break;

		case 1:
			registers[1] = data&15;
			stepA = toneStepCompute(registers[1],registers[0]);
			if (!stepA) posA = (uint32_t(1)<<31);		// Assume output always 1 if 0 period (for Digi-sample !)
			break;

		case 3:
			registers[3] = data&15;
			stepB = toneStepCompute(registers[3],registers[2]);
			if (!stepB) posB = (uint32_t(1)<<31);		// Assume output always 1 if 0 period (for Digi-sample !)
			break;

		case 5:
			registers[5] = data&15;
			stepC = toneStepCompute(registers[5],registers[4]);
			if (!stepC) posC = (uint32_t(1)<<31);		// Assume output always 1 if 0 period (for Digi-sample !)
			break;

		case 6:
			registers[6] = data&0x1f;
			noiseStep = noiseStepCompute(registers[6]);
			if (!noiseStep)
			{
				noisePos = 0;
				currentNoise = 0xffff;
			}
			break;

		case 7:
			registers[7] = data&255;
			mixerTA = (data&(1<<0)) ? 0xffff : 0;
			mixerTB = (data&(1<<1)) ? 0xffff : 0;
			mixerTC = (data&(1<<2)) ? 0xffff : 0;
			mixerNA = (data&(1<<3)) ? 0xffff : 0;
			mixerNB = (data&(1<<4)) ? 0xffff : 0;
			mixerNC = (data&(1<<5)) ? 0xffff : 0;
			break;

		case 8:
			registers[8] = data&31;
			volA = ymVolumeTable[data&15];
			if (data&0x10)
				pVolA = &volE;
			else
				pVolA = &volA;
			break;
		
		case 9:
			registers[9] = data&31;
			volB = ymVolumeTable[data&15];
			if (data&0x10)
				pVolB = &volE;
			else
				pVolB = &volB;
			break;
		
		case 10:
			registers[10] = data&31;
			volC = ymVolumeTable[data&15];
			if (data&0x10)
				pVolC = &volE;
			else
				pVolC = &volC;
			break;

		case 11:
			registers[11] = data&255;
			envStep = envStepCompute(registers[12],registers[11]);
			break;

		case 12:
			registers[12] = data&255;
			envStep = envStepCompute(registers[12],registers[11]);
			break;

		case 13:
			registers[13] = data&0xf;
			envPos = 0;
			envPhase = 0;
			envShape = data&0xf;
			break;

		}
}

void	CYm2149Ex::update(signed short *pSampleBuffer,int nbSample)
{





		if (nbSample>0)
		{
			do
			{
				*pSampleBuffer++ = nextSample();
			}
			while (--nbSample);
		}

		// The host applies the common anti-alias FIR instead.

}

void	CYm2149Ex::drumStart(int voice,unsigned char *pDrumBuffer,uint32_t drumSize,int drumFreq)
{
	if (!pDrumBuffer || !drumSize || drumFreq<=0) return;
    specialEffect[voice].drumData = pDrumBuffer;
	specialEffect[voice].drumPos = 0;
	specialEffect[voice].drumSize = drumSize;
	specialEffect[voice].drumStep = static_cast<uint32_t>((uint64_t(drumFreq)<<DRUM_PREC)/replayFrequency);
	specialEffect[voice].bDrum = 1;
}

void	CYm2149Ex::drumStop(int voice)
{
		specialEffect[voice].bDrum = 0;
}

void	CYm2149Ex::sidStart(int voice,int timerFreq,int vol,bool resetPhase)
{
		if (resetPhase) specialEffect[voice].sidPos = 0;
		double tmp = (double)timerFreq*((double)(uint32_t(1)<<31))/(double)replayFrequency;
		specialEffect[voice].sidStep = static_cast<uint32_t>(std::fmod(tmp,4294967296.0));
		specialEffect[voice].sidVol = vol&15;
		specialEffect[voice].bSid = 1;
}

void	CYm2149Ex::sidSinStart(int voice,int timerFreq,int vol)
{
/*
		double tmp = (double)timerFreq*((double)(1<<(32-3)))/(double)replayFrequency;
		ymVoice[voice].sidStep = (uint32_t)tmp;
		ymVoice[voice].sidVol = vol&15;
		ymVoice[voice].bSid = YM_FALSE;
		ymVoice[voice].bSidSin = YM_TRUE;
*/
}

void	CYm2149Ex::sidStop(int voice)
{
		specialEffect[voice].bSid = 0;
}

void	CYm2149Ex::syncBuzzerStart(int timerFreq,int _envShape)
{
		double tmp = (double)timerFreq*((double)(uint32_t(1)<<31))/(double)replayFrequency;
		syncBuzzerShape = _envShape&15;
		syncBuzzerStep = static_cast<uint32_t>(std::fmod(tmp,4294967296.0));
		bSyncBuzzer = 1;
}

void	CYm2149Ex::syncBuzzerStop(void)
{
		bSyncBuzzer = 0;
}


// Stereo A / B / C: preserve the original mono mix as mid.
void CYm2149Ex::stereoSample(int16_t* lr, int16_t* voices) {
    int mid = nextSample();
    int v[3];
    for (int c=0;c<3;++c) {
        voiceDc[c].AddSample(voiceSample[c]);
        v[c]=voiceSample[c]-voiceDc[c].GetDcLevel();
        voices[c]=static_cast<int16_t>(std::clamp(v[c],-32768,32767));
    }
    int headroom=std::min(32767-mid,mid+32768);
    int side=std::clamp(v[0]-v[2],-headroom,headroom);
    lr[0]=static_cast<int16_t>(mid+side); lr[1]=static_cast<int16_t>(mid-side);
}
