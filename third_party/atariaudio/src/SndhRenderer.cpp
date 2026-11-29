//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "SndhRenderer.h"
#include "external/ice_24.h"
#include "external/timedb_compact.h"

SndhRenderer*	SndhRenderer::Create(const void* sndhMemoryData, uint32_t sndhMemorySize, uint32_t hostReplayRate)
{
	SndhRenderer* sr = new SndhRenderer();
	if ( sr->Load(sndhMemoryData, sndhMemorySize, hostReplayRate ))
		return sr;
	delete sr;
	return nullptr;
}

SndhRenderer::SndhRenderer()
{
	m_subsongInit = false;
}

SndhRenderer::~SndhRenderer()
{
}

bool	SndhRenderer::Load(const void* rawSndhFile, uint32_t sndhFileSize, uint32_t hostReplayRate)
{

	if (!rawSndhFile || sndhFileSize < 16 || sndhFileSize > 4*1024*1024 || !hostReplayRate || hostReplayRate>384000) return false;
	bool ret = false;
	SongInfo& si = m_songInfo;
	si.hostReplayRate = hostReplayRate;
	si.ym2149Clock = AtariAudioRenderer::kDefaultAtariYmClock;

	if (ice_24_header((unsigned char*)rawSndhFile))
	{
		si.rawBinaryDataSize = (uint32_t)ice_24_origsize((unsigned char*)rawSndhFile);
		if(si.rawBinaryDataSize<16 || si.rawBinaryDataSize>kAtariMachineRamSize-SNDH_UPLOAD_ADDR) return false;
		si.rawBinaryData = AtariAudioMalloc(si.rawBinaryDataSize);
		if (nullptr == si.rawBinaryData)
			return false;
		long csize = ice_24_depack((unsigned char*)rawSndhFile, (unsigned char*)si.rawBinaryData, sndhFileSize, si.rawBinaryDataSize);
		if (si.rawBinaryDataSize != csize)
			return false;
	}
	else
	{
		si.rawBinaryDataSize = sndhFileSize;
		if(si.rawBinaryDataSize<16 || si.rawBinaryDataSize>kAtariMachineRamSize-SNDH_UPLOAD_ADDR) return false;
		si.rawBinaryData = AtariAudioMalloc(si.rawBinaryDataSize);
		if (nullptr == si.rawBinaryData)
			return false;
		memcpy((void*)si.rawBinaryData, rawSndhFile, sndhFileSize);
	}

	for (int i = 0; i < kSubsongCountMax; i++)
		{ m_subSongLenInTick[i] = 0; m_durationSeconds[i]=0; }

	int tagCount = 0;
	const char* read8 = (const char*)si.rawBinaryData;
	if (si.rawBinaryDataSize > 16)
	{
		if ((0x60 == read8[0]) && (0 == strncmp(read8 + 12, "SNDH", 4)))
		{
			int headerSize = ReadBE16(read8 + 2) + 2; // suppose it's bra.w
			if (read8[1])
				headerSize = int(int8_t(read8[1])) + 2;			// but maybe it's bra.s
			if(headerSize<16 || uint32_t(headerSize)>si.rawBinaryDataSize) return false;
			const char* readEnd = read8 + headerSize;
			auto validString=[&](const char* str){ return str<readEnd && memchr(str,0,size_t(readEnd-str))!=nullptr; };
			auto number=[](const char* str){unsigned n=0;while(*str>='0'&&*str<='9'){if(n>100000)return 100001; n=n*10+unsigned(*str++-'0');}return int(n);};

			si.playerTickRate = 50;
			si.defaultSubsong = 1;
			si.subsongCount = 1;

			read8 += 16;
			while (readEnd-read8 >= 4)
			{
				if (0 == strncmp(read8, "#!SN", 4))
				{
					assert(si.subsongCount > 0);
					if(readEnd-read8 < 4+si.subsongCount*2) return false;
					read8 += 4 + si.subsongCount * 2;			// skip 2bytes per offset
					tagCount++;
					continue;
				}
				if (0 == strncmp(read8, "#!", 2))
				{
					if(!validString(read8+2)) return false;
					si.defaultSubsong = number(read8 + 2);
					read8 = SkipNTString(read8+2);
					tagCount++;
				}
				else if (0 == strncmp(read8, "TITL", 4))
				{
					if(!validString(read8+4)) return false;
					si.musicName = read8 + 4;
					read8 = SkipNTString(read8 + 4);
					tagCount++;
				}
				else if (0 == strncmp(read8, "COMM", 4))
				{
					if(!validString(read8+4)) return false;
					si.musicAuthor = read8 + 4;
					read8 = SkipNTString(read8 + 4);
					tagCount++;
				}
				else if (0 == strncmp(read8, "RIPP", 4))
				{
					if(!validString(read8+4)) return false;
					si.ripper = read8 + 4;
					read8 = SkipNTString(read8 + 4);
					tagCount++;
				}
				else if (0 == strncmp(read8, "CONV", 4))
				{
					if(!validString(read8+4)) return false;
					si.converter = read8 + 4;
					read8 = SkipNTString(read8 + 4);
					tagCount++;
				}
				else if ((0 == strncmp(read8, "YEAR", 4)))
				{
					if(!validString(read8+4)) return false;
					if ( read8[4] != 0)
						si.year = read8 + 4;	// many sndh files have "" as year string
					read8 = SkipNTString(read8 + 4);
					tagCount++;
				}
				else if (0 == strncmp(read8, "##", 2))
				{
					char stemp[3];
					memcpy(stemp, read8 + 2, 2);
					stemp[2] = 0;
					si.subsongCount = number(stemp);
					if ((si.subsongCount <= 0) || (si.subsongCount > kSubsongCountMax))	// some SNDH files have broken ## tag
						si.subsongCount = 1;
					read8 += 4;
					tagCount++;
				}
				else if (0 == strncmp(read8, "TIME", 4))
				{
					assert(si.subsongCount > 0);
					read8 += 4;
					if (uintptr_t(read8) & 1) { if(read8==readEnd)return false; ++read8; }
					if(readEnd-read8 < si.subsongCount*2) return false;
					for (int i = 0; i < si.subsongCount; i++)
					{
						int lenInSec = ReadBE16(read8);
						assert(si.playerTickRate > 0);
						m_durationSeconds[i] = uint32_t(lenInSec);
						read8 += 2;
					}
					tagCount++;
				}
				else if (0 == strncmp(read8, "FRMS", 4))
				{
					assert(si.subsongCount > 0);
					read8 += 4;
					if(readEnd-read8 < si.subsongCount*4) return false;
					for (int i = 0; i < si.subsongCount; i++)
					{
						m_subSongLenInTick[i] = ReadBE32(read8);
						read8 += 4;
					}
					tagCount++;
				}
				else if (0 == strncmp(read8, "HDNS", 4))
				{
					break;
				}
				else if (	(0 == strncmp(read8, "TA", 2)) ||
							(0 == strncmp(read8, "TB", 2)) ||
							(0 == strncmp(read8, "TC", 2)) ||
							(0 == strncmp(read8, "TD", 2)) ||
							(0 == strncmp(read8, "!V", 2)))
				{
					if(!validString(read8+2)) return false;
					si.playerTickRate = number(read8 + 2);
					if(si.playerTickRate<=0 || si.playerTickRate>10000) return false;
					read8 = SkipNTString(read8 + 2);
					tagCount++;
				}
				else
				{
					read8++;
				}
			}

			if (tagCount >= 1)	// sndh should at least have one tag
			{
				if ((si.defaultSubsong > si.subsongCount) || (si.defaultSubsong < 1))
					si.defaultSubsong = 1;

				// Embedded metadata takes precedence; use compact upstream table only for missing durations.
                AtariDurationDb::Fill(static_cast<const uint8_t*>(si.rawBinaryData),si.rawBinaryDataSize,m_subSongLenInTick,m_durationSeconds,si.subsongCount);

				ret = true;
			}
		}
	}

	if (ret)
	{
		assert(si.playerTickRate > 0);
		assert(si.hostReplayRate > 0);
		m_samplePerTick = si.hostReplayRate / unsigned(si.playerTickRate);
		if (!m_samplePerTick) return false;
		m_songInfo.fileFormat = "SNDH";
		si.fileType = eFileType::eSndh;
	}

	return ret;
}

bool	SndhRenderer::InitSubSong(int subSongId, bool predictibleYm2149State = false)
{
	bool ret = false;
	if ((subSongId >= 1) && (subSongId <= m_songInfo.subsongCount))
	{
		m_innerSamplePos = 0; m_tickFraction=0;
		if (!m_atariMachine.Startup(m_songInfo.hostReplayRate, predictibleYm2149State))
			return false;

		if (m_atariMachine.Upload(m_songInfo.rawBinaryData, SNDH_UPLOAD_ADDR, m_songInfo.rawBinaryDataSize))
		{
			ret = m_atariMachine.Jsr(SNDH_UPLOAD_ADDR, subSongId);
		}
	}
	m_subsongInit = ret;
	return ret;
}

void	SndhRenderer::AudioRenderInternal(int16_t* buffer, uint32_t count, uint32_t* pSampleViewInfo, bool stereo,float* precise)
{
	if (!m_subsongInit)
		return;

	while (count > 0)
	{
		if (0 == m_innerSamplePos)
		{
			if (!m_atariMachine.PlayerTick(SNDH_UPLOAD_ADDR + 8))
			{
				// player probably crash
				m_subsongInit = false;
				break;
			}
			m_innerSamplePos = m_samplePerTick;
			m_tickFraction += m_songInfo.hostReplayRate % unsigned(m_songInfo.playerTickRate);
			if(m_tickFraction>=unsigned(m_songInfo.playerTickRate)){++m_innerSamplePos; m_tickFraction-=unsigned(m_songInfo.playerTickRate);}
		}

		uint32_t todo = (m_innerSamplePos <= count) ? m_innerSamplePos : count;
		assert(m_innerSamplePos >= todo);

		if (precise) {
            for(uint32_t i=0;i<todo;++i){m_atariMachine.ComputeNextSample(nullptr,precise);precise+=2;if(pSampleViewInfo)*pSampleViewInfo++=m_atariMachine.ComputeCurrentVisualLevels();}
        } else if (buffer)
        {
			if (stereo) {
				for (uint32_t i=0;i<todo;++i) { m_atariMachine.ComputeNextSample(buffer); buffer+=2; if(pSampleViewInfo) *pSampleViewInfo++=m_atariMachine.ComputeCurrentVisualLevels(); }
			} else if (nullptr == pSampleViewInfo)
			{
				for (uint32_t s = 0; s < todo; s++)
					*buffer++ = m_atariMachine.ComputeNextSample();
			}
			else
			{
				for (uint32_t s = 0; s < todo; s++)
				{
					*buffer++ = m_atariMachine.ComputeNextSample();
					*pSampleViewInfo++ = m_atariMachine.ComputeCurrentVisualLevels();
				}
			}
		}
		else
		{
			// fast forward
			for (uint32_t s = 0; s < todo; s++)
				m_atariMachine.ComputeNextSample();
		}

		if(!m_atariMachine.Healthy()){m_subsongInit=false;return;}
		count -= todo;
		m_innerSamplePos -= todo;
	}
}

void SndhRenderer::AudioRenderStereoFloat(float* buffer,uint32_t count,uint32_t* visual){AudioRenderInternal(nullptr,count,visual,true,buffer);}

void SndhRenderer::AudioRenderStereo(int16_t* buffer, uint32_t count, uint32_t* visual) { AudioRenderInternal(buffer,count,visual,true); }

void SndhRenderer::AudioRender(int16_t* buffer, uint32_t count)
{
	AudioRenderInternal(buffer, count, nullptr);
}

void SndhRenderer::AudioRenderWithVisualInfos(int16_t* buffer, uint32_t count, uint32_t* pVisualSamples)
{
	AudioRenderInternal(buffer, count, pVisualSamples);
}

uint64_t SndhRenderer::GetSubsongDurationSample(int subsongId) const
{
	if ((subsongId <= 0) || (subsongId > m_songInfo.subsongCount))
		return 0;

	const uint64_t samples=m_subSongLenInTick[subsongId-1]?uint64_t(m_subSongLenInTick[subsongId-1])*m_songInfo.hostReplayRate/unsigned(m_songInfo.playerTickRate):uint64_t(m_durationSeconds[subsongId-1])*m_songInfo.hostReplayRate;
	return samples;	// by convention, SNDH subsong id starts at 1
}
