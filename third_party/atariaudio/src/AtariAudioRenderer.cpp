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
#include "AtariAudioRenderer.h"
#include "SndhRenderer.h"
#ifndef ATARIAUDIO_ENABLE_YM
#define ATARIAUDIO_ENABLE_YM 0
#endif
#if ATARIAUDIO_ENABLE_YM
#include "YmRenderer.h"
#endif
#include "external/ice_24.h"

AtariAudioRenderer* AtariAudioRenderer::Create(const void* fileMemoryData, uint32_t fileMemorySize, uint32_t hostReplayRate, uint32_t defaultYm2149Clock)
{
	const eFileType t = QuickFileTypeCheck(fileMemoryData, fileMemorySize);
	if ( eFileType::eSndh == t )
		return SndhRenderer::Create(fileMemoryData, fileMemorySize, hostReplayRate);	// sndh files are all 2MHz ym2149 clock
	#if ATARIAUDIO_ENABLE_YM
	if ( eFileType::eYm == t )
		return YmRenderer::Create(fileMemoryData, fileMemorySize, hostReplayRate, defaultYm2149Clock);	// ym2 or ym3 files do not provide ym2149 clock
	#else
	(void)defaultYm2149Clock;
	#endif
	return nullptr;
}

void AtariAudioRenderer::AudioRenderStereo(int16_t* buffer, uint32_t count, uint32_t* visual) {
	AudioRenderWithVisualInfos(buffer, count, visual);
	for (uint32_t i=count; i>0; --i) buffer[2*i-1]=buffer[2*i-2]=buffer[i-1];
}

void AtariAudioRenderer::AudioRenderStereoFloat(float* buffer,uint32_t count,uint32_t* visual){
    // Legacy subclasses can retain their PCM16 output. SNDH overrides this.
    for(uint32_t i=0;i<count;++i){int16_t sample[2]={};AudioRenderStereo(sample,1,visual?visual+i:nullptr);buffer[2*i]=sample[0]/32768.f;buffer[2*i+1]=sample[1]/32768.f;}
}

void AtariAudioRenderer::Destroy(AtariAudioRenderer* ar)
{
	delete ar;
}

AtariAudioRenderer::AtariAudioRenderer()
{
	static const char* sEmptyString = "";
	memset(&m_songInfo, 0, sizeof(m_songInfo));
	m_subsongInit=false;
	m_songInfo.musicName = sEmptyString;
	m_songInfo.musicAuthor = sEmptyString;
	m_songInfo.ripper = sEmptyString;
	m_songInfo.converter = sEmptyString;
	m_songInfo.year = sEmptyString;
	m_songInfo.fileFormat = sEmptyString;
}

AtariAudioRenderer::~AtariAudioRenderer()
{
	AtariAudioFree((void*)m_songInfo.rawBinaryData);
}

AtariAudioRenderer::eFileType AtariAudioRenderer::QuickFileTypeCheck(const void* rawMemory, uint32_t rawSize)
{
	if (rawMemory && rawSize >= 4)
	{
		// check packed file
		if (rawSize >= 16 && ice_24_header((unsigned char*)rawMemory))
			return eFileType::eSndh;

		#if ATARIAUDIO_ENABLE_YM
		// LHA handled by player before entry.
		#endif

		// check unpacked input file
		const char* read8 = (const char*)rawMemory;
		if (rawSize >= 16 && (0x60 == read8[0]) && (0 == memcmp(read8 + 12, "SNDH", 4)))
			return eFileType::eSndh;

		#if ATARIAUDIO_ENABLE_YM
		if (rawSize >= 12 && 0 == memcmp(read8 + 4, "LeOnArD!", 8))
			return eFileType::eYm;

		if ((0 == memcmp(read8, "YM2!", 4)) ||
			(0 == memcmp(read8, "YM3!", 4)) ||
			(0 == memcmp(read8, "YM3b", 4)))
			return eFileType::eYm;
		#endif
	}
	return eFileType::eUnknown;
}

uint32_t AtariAudioRenderer::SampleToMs(uint32_t sample) const
{
	if (0 == m_songInfo.hostReplayRate)
		return 0;

	return uint32_t(((uint64_t(sample) * 1000) / m_songInfo.hostReplayRate));
}

uint32_t AtariAudioRenderer::MsToSample(uint32_t ms) const
{
	return uint32_t(((uint64_t(ms) * m_songInfo.hostReplayRate) / 1000));
}

uint16_t	AtariAudioRenderer::ReadBE16(const char* r)
{
	const uint8_t* r8 = (const uint8_t*)r;
	uint16_t v = (r8[0] << 8) | (r8[1]);
	return v;
}

uint32_t	AtariAudioRenderer::ReadBE32(const char* r)
{
	uint32_t v = (uint32_t(ReadBE16(r)) << 16) | ReadBE16(r + 2);
	return v;
}

const char* AtariAudioRenderer::SkipNTString(const char* r)
{
	r += strlen(r) + 1;
	return r;
}

uint32_t AtariAudioRenderer::ComputeHostSamplePerTick(uint32_t hostReplayRate, int playerTickRate) const
{
	uint64_t denom = (uint64_t(hostReplayRate) * 313 * 512 * 50);
	denom /= (uint64_t(playerTickRate) * kAtariSTECpuClock);
	return uint32_t(denom);
}

void* AtariAudioMalloc(size_t size) { return malloc(size); }
void AtariAudioFree(void* p) { free(p); }
