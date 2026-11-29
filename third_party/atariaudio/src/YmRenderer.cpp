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
#include <algorithm>
#include <vector>
#include "YmRenderer.h"
#include "ym2data.h"

namespace {
// Independent bounds preflight for the raw native loader, including legacy YM4.
struct Cursor {
    const uint8_t* b; size_t size,pos=0; bool ok=true;
    uint32_t get(unsigned n){if(!ok||n>size-pos){ok=false;return 0;}uint32_t v=0;while(n--)v=(v<<8)|b[pos++];return v;}
    void skip(uint64_t n){if(!ok||n>size-pos)ok=false;else pos+=size_t(n);}
    void text(){if(!ok)return;while(pos<size)if(!b[pos++])return;ok=false;}
};
bool legacy4(const uint8_t* b,size_t size,unsigned countWidth,std::vector<uint8_t>& normalized){
    Cursor c{b,size,12};uint32_t frames=c.get(4),flags=c.get(4),count=c.get(countWidth),loop=c.get(4);size_t tail=c.pos;
    if(!c.ok||!frames||count>128||(flags&~7u))return false;
    for(unsigned i=0;i<count;++i){auto n=c.get(4);c.skip(n);}
    for(int i=0;i<3;++i)c.text();c.skip(uint64_t(frames)*16);
    if(!c.ok||size-c.pos!=4||memcmp(b+c.pos,"End!",4))return false;
    normalized.assign(b,b+20);
    auto put=[&](uint32_t v,unsigned n){while(n){--n;normalized.push_back(uint8_t(v>>(8*n)));}};
    put(count,2);put(2000000,4);put(50,2);put(loop,4);put(0,2);
    normalized.insert(normalized.end(),b+tail,b+size);return true;
}
bool validateYm(const uint8_t* b,size_t size){
    if(!b||size<4||size>32u*1024u*1024u)return false;
    if(!memcmp(b,"YM2!",4)||!memcmp(b,"YM3!",4)||!memcmp(b,"YM3b",4)){
        const size_t head=b[3]=='b'?8:4;return size>head&&(size-head)%14==0;
    }
    if(size<12||memcmp(b+4,"LeOnArD!",8))return false;
    Cursor c{b,size,12};
    if(!memcmp(b,"YM4!",4)||!memcmp(b,"YM5!",4)||!memcmp(b,"YM6!",4)){
        const uint32_t frames=c.get(4);c.get(4);auto count=c.get(2),clock=c.get(4),rate=c.get(2);c.get(4);auto extra=c.get(2);c.skip(extra);
        if(!c.ok||!frames||count>128||clock<100000||clock>4000000||!rate||rate>1000)return false;
        for(unsigned i=0;i<count;++i){auto n=c.get(4);c.skip(n);}for(int i=0;i<3;++i)c.text();c.skip(uint64_t(frames)*16);return c.ok;
    }
    if(!memcmp(b,"YMT1",4)||!memcmp(b,"YMT2",4)){
        auto voices=c.get(2),rate=c.get(2),frames=c.get(4);c.get(4);auto count=c.get(2),flags=c.get(4);
        if(!c.ok||!voices||voices>8||!rate||rate>1000||!frames||!count||count>255||(flags&4))return false;
        for(int i=0;i<3;++i)c.text();for(unsigned i=0;i<count;++i){auto n=c.get(2);if(b[3]=='2')c.skip(4);c.skip(n);}c.skip(uint64_t(frames)*voices*4);return c.ok;
    }
    if(!memcmp(b,"MIX1",4)){
        c.get(4);auto bank=c.get(4),blocks=c.get(4);if(!c.ok||!bank||!blocks||blocks>65536)return false;
        uint64_t maxEnd=bank;for(unsigned i=0;i<blocks;++i){auto start=c.get(4),len=c.get(4);c.get(2);auto rate=c.get(2);if(!c.ok||!len||!rate||start>=bank||uint64_t(start)+len>uint64_t(bank)+3)return false;maxEnd=std::max(maxEnd,uint64_t(start)+len);}
        for(int i=0;i<3;++i)c.text();c.skip(maxEnd);return c.ok;
    }
    return false;
}
}
YmRenderer*	YmRenderer::Create(const void* ymMemoryData, uint32_t ymMemorySize, uint32_t hostReplayRate, uint32_t defaultYm2149Clock)
{
	YmRenderer* yr = new YmRenderer();
	if ( yr->Load(ymMemoryData, ymMemorySize, hostReplayRate, defaultYm2149Clock ))
		return yr;
	delete yr;
	return nullptr;
}

YmRenderer::YmRenderer()
{
	m_dataStream = nullptr;
	m_ymType=eYmType::eUnknown;
	m_dataStreamStride = 0;
}

YmRenderer::~YmRenderer()
{
}

uint16_t YmRenderer::StreamBE16(const char** r)
{
	const uint8_t* r8 = (const uint8_t*)*r;
	uint16_t v = (r8[0] << 8) | (r8[1]);
	*r = (const char*)(r8+2);
	return v;
}

uint32_t YmRenderer::StreamBE32(const char** r)
{
	uint32_t v = StreamBE16(r);
	v = (v<<16) | StreamBE16(r);
	return v;
}

void YmRenderer::ConvertTo4Bits(void)
{
	// MadMax 4bits table ripped from Wings Of Death original Atari replayer :)
	static const uint8_t sMadMax4BitsTable[16] = { 0x0, 0x7, 0x9, 0xa, 0xb, 0xc, 0xc, 0xd, 0xd, 0xd, 0xe, 0xe, 0xe, 0xf, 0xf, 0xf };
	for (int s = 0; s < m_sampleCount; s++)
	{
		YmSample& smp = m_samples[s];
		uint8_t* w8 = (uint8_t *)smp.data;	// we can overwrite, we're using our own copy of the data
		for (uint32_t i = 0; i < smp.len; i++)
		{
			uint8_t v = (smp.data[i])>>4;
			w8[i] = sMadMax4BitsTable[v&15];
		}
	}
}

bool YmRenderer::Load(const void* rawYmFile, uint32_t ymFileSize, uint32_t hostReplayRate, uint32_t defaultYm2149Clock)
{

	if(!rawYmFile || ymFileSize<4 || !hostReplayRate || hostReplayRate>384000 || defaultYm2149Clock<100000 || defaultYm2149Clock>4000000)return false;
	std::vector<uint8_t> normalized;
	if(!memcmp(rawYmFile,"YM4!",4)){const auto* b=static_cast<const uint8_t*>(rawYmFile); if(ymFileSize<28 || ymFileSize>32u*1024u*1024u || memcmp(b+4,"LeOnArD!",8) || (!legacy4(b,ymFileSize,4,normalized)&&!legacy4(b,ymFileSize,2,normalized)))return false; rawYmFile=normalized.data();ymFileSize=uint32_t(normalized.size());}
	if(!validateYm(static_cast<const uint8_t*>(rawYmFile),ymFileSize))return false;
	bool ret = false;
	m_innerSamplePos = 0;
	m_samplePerTick = 0;
	m_songDurationSample = 0;
	m_sampleCount = 0;
	m_tick = 0; m_songLoopTick=0; m_subSongLenInTick[0]=0; m_mixSignXor=0;

	SongInfo& si = m_songInfo;
	si.hostReplayRate = hostReplayRate;

	{
        si.rawBinaryDataSize = ymFileSize;
        si.rawBinaryData = AtariAudioMalloc(si.rawBinaryDataSize);
        if (!si.rawBinaryData) return false;
        memcpy((void*)si.rawBinaryData, rawYmFile, ymFileSize);
    }

	uint32_t ymClock = defaultYm2149Clock;

	const char* r8 = (const char*)si.rawBinaryData;
	const eYmType sign = eYmType(ReadBE32(r8));
	switch (sign)
	{
		case eYmType::eYM2a:
		case eYmType::eYM3a:
		case eYmType::eYM3b:
		{
			m_dataStreamStride = 14;
			m_flags = 1;		// interleaved
			m_subSongLenInTick[0] = (si.rawBinaryDataSize-4) / m_dataStreamStride; // -4 for header
			si.playerTickRate = 50;
			m_songLoopTick = 0;
			m_ymType = sign;
			m_dataStream = (const uint8_t *)r8 + 4;
			if (eYmType::eYM3b == m_ymType)
			{
				m_subSongLenInTick[0] = (si.rawBinaryDataSize-8)/14;
				m_songLoopTick = ReadBE32(r8+si.rawBinaryDataSize-4);
			}
			ret = true;
		}
		break;
		case eYmType::eYM4a:
		case eYmType::eYM5a://'YM5!':		// Extended YM2149 format, all machines.
		case eYmType::eYM6a://'YM6!':		// Extended YM2149 format, all machines.
		{
			if (0 == memcmp(r8 + 4, "LeOnArD!", 8))
			{
				r8 += 12;
				m_subSongLenInTick[0] = StreamBE32(&r8);
				m_flags = StreamBE32(&r8);
				m_sampleCount = StreamBE16(&r8);
				ymClock = StreamBE32(&r8);
				si.playerTickRate = StreamBE16(&r8);
				assert(si.playerTickRate > 0);
				m_songLoopTick = StreamBE32(&r8);
				int skip = StreamBE16(&r8);
				r8 += skip;
				if (m_sampleCount <= kYmMaxSamples)
				{
					if (m_sampleCount > 0)
					{
						for (int s = 0; s < m_sampleCount; s++)
						{
							YmSample& smp = m_samples[s];
							smp.len = StreamBE32(&r8);
							smp.data = (const uint8_t*)r8;
							r8 += smp.len;
						}
						if (0 == (m_flags&kYm4BitsSample)) {
							if(m_flags&kYmSignedSample)for(int i=0;i<m_sampleCount;++i)for(uint32_t j=0;j<m_samples[i].len;++j)const_cast<uint8_t*>(m_samples[i].data)[j]^=128;
							ConvertTo4Bits();
						}
					}

					si.musicName = r8;
					r8 = SkipNTString(r8);
					si.musicAuthor = r8;
					r8 = SkipNTString(r8);
					si.converter = r8;
					r8 = SkipNTString(r8);

					m_dataStream = (const uint8_t *)r8;
					m_dataStreamStride = 16;

					m_ymType = sign;
					ret = true;
				}
			}
		}
		break;
		case eYmType::eMIX1:	// 'MIX1'
		{
			si.playerTickRate = 0;				// player rate doesn't make sense in MIX1 format
			r8 += 12;
			uint32_t tmp = StreamBE32(&r8);
			m_flags = 0;		// MIX score data is not interleaved
			if (tmp & 1)
				m_flags |= kYmSignedSample;

			StreamBE32(&r8);			// skip total sample bank size
			m_mixPatternCount = StreamBE32(&r8);
			m_dataStream = (const uint8_t *)r8;
			uint64_t duration = 0;
			for (int i = 0; i < m_mixPatternCount; i++)
			{
				StreamBE32(&r8);	// skip sample start
				uint32_t len = StreamBE32(&r8);
				uint32_t mixRepeat = StreamBE16(&r8);
				if (!mixRepeat) mixRepeat=1;
				uint32_t replayRate = StreamBE16(&r8);
				assert(replayRate > 0);
				duration += ((uint64_t(len) * mixRepeat) * m_songInfo.hostReplayRate) / replayRate;
			}
			m_songDurationSample = duration;
			si.musicName = r8;
			r8 = SkipNTString(r8);
			si.musicAuthor = r8;
			r8 = SkipNTString(r8);
			si.converter = r8;
			r8 = SkipNTString(r8);
			m_mixBank = (const int8_t*)r8;	// mix bank is considered as signed
			m_mixFrac = 0;
			m_ymType = sign;
			m_mixPatternPos = -1;		// on purpose start at -1 so following FetchNext will fetch the first row
			FetchNextDigimixBlock();
			m_mixSamplePos = 0;
			m_samplePerTick = 0;
			ret = true;
		}
		break;
		case eYmType::eYMT1:
		case eYmType::eYMT2:
		{
			r8 += 12;
			m_ymType = sign;
			m_trkVoiceCount = StreamBE16(&r8);
			if (m_trkVoiceCount <= kYmMaxTrackerVoices)
			{
				si.playerTickRate = StreamBE16(&r8);
				m_subSongLenInTick[0] = StreamBE32(&r8);
				m_songLoopTick = StreamBE32(&r8);
				m_sampleCount = StreamBE16(&r8);
				m_flags = StreamBE32(&r8);
				si.musicName = r8;
				r8 = SkipNTString(r8);
				si.musicAuthor = r8;
				r8 = SkipNTString(r8);
				si.converter = r8;
				r8 = SkipNTString(r8);
				if (m_sampleCount <= kYmMaxSamples)
				{
					if (m_sampleCount > 0)
					{
						for (int s = 0; s < m_sampleCount; s++)
						{
							YmSample& smp = m_samples[s];
							smp.len = StreamBE16(&r8);
							smp.repPos = 0;
							if (eYmType::eYMT2 == m_ymType)
							{
								smp.repPos = smp.len - StreamBE16(&r8);
								if (smp.repPos >= smp.len)
									smp.repPos = 0;
								StreamBE16(&r8);	// skip useless "flags"
							}
							smp.data = (const uint8_t *)r8;
							r8 += smp.len;
						}
						if (m_flags & kYm4BitsSample) return false;		// YMT is not supposed to have 4bits samples input data
					}
					m_trkFreqShift = 0;
					if (eYmType::eYMT2 == m_ymType)
						m_trkFreqShift = (m_flags >> 28) & 15;

					m_dataStream = (const uint8_t *)r8;
					m_dataStreamStride = m_trkVoiceCount*4;	// 4 bytes per voice in YMT music score
					memset(m_trkVoices, 0, sizeof(m_trkVoices));
					ret = true;
				}
			}
		}
		break;
		default:
			break;
	}

	if (ret)
	{
		assert(ymClock > 0);
		if (m_ymType != eYmType::eMIX1)		// all format *but* MIX1 should call music driver code per frame tick
		{
			assert(m_songInfo.playerTickRate > 0);
			m_samplePerTick = si.hostReplayRate / si.playerTickRate;
			if (!m_samplePerTick) return false;
			m_songDurationSample = uint64_t(m_subSongLenInTick[0]) * si.hostReplayRate / unsigned(si.playerTickRate);
		}

		if (m_songLoopTick >= m_subSongLenInTick[0])
			m_songLoopTick = 0;

		m_mixSignXor = (m_flags & kYmSignedSample) ? 0x00 : 0x80;
		si.ym2149Clock = ymClock;
		si.subsongCount = 1;
		si.defaultSubsong = 1;
		si.fileType = eFileType::eYm;
		si.fileFormat = GetFileFormatString();
	}

	return ret;
}

uint64_t YmRenderer::GetSubsongDurationSample(int subsongId) const
{
	if ((subsongId <= 0) || (subsongId > m_songInfo.subsongCount))
		return 0;

	assert(1 == subsongId);
	return m_songDurationSample;
}

bool YmRenderer::InitSubSong(int subSongId, bool predictibleYm2149State)
{
	bool ret = false;
	if ((subSongId >= 1) && (subSongId <= m_songInfo.subsongCount))
	{
		m_innerSamplePos = 0;
		m_tick = 0;
        for(auto& fx:m_ymFx) fx={};
        memset(m_trkVoices,0,sizeof(m_trkVoices));
        m_mixFrac=0; m_mixLastSample=0; m_tickFraction=0; m_trackerSide=0;

		m_ym2149.Reset(m_songInfo.hostReplayRate, m_songInfo.ym2149Clock, predictibleYm2149State);
		m_mfp.Reset(m_songInfo.hostReplayRate);
		MuteVoices(0);		// nothing is muted by default

		// enable timer A & B for potential 2 YM fx
		m_mfp.Write8(0x07, (1 << 5) | (1 << 0));
		m_mfp.Write8(0x13, (1 << 5) | (1 << 0));
		SetTimer(0, 0, 0);
		SetTimer(1, 0, 0);

		if (eYmType::eMIX1 == m_ymType)
		{
			m_mixPatternPos = -1;		// on purpose start at -1 so following FetchNext will fetch the first row
			FetchNextDigimixBlock();
			m_mixSamplePos = 0;
			m_samplePerTick = 0;
		}

		ret = true;
	}
	m_subsongInit=ret;
	return ret;
}

uint32_t YmRenderer::ComputeCurrentVisualLevels()
{
	if ((eYmType::eMIX1 == m_ymType) ||
		(eYmType::eYMT1 == m_ymType) ||
		(eYmType::eYMT2 == m_ymType))
	{
		int8_t v = m_mixLastSample >> 1;
		return uint32_t(v)<<24;
	}
	return m_ym2149.ComputeCurrentVisualLevels();
}

int16_t YmRenderer::ComputeNextYmTrackerSample()
{
	int32_t out = 0, side=0;
	for (int v = 0; v < m_trkVoiceCount; v++)
	{
		YmTrackerVoice& voice = m_trkVoices[v];
		if ( voice.running )
		{
			assert(voice.sampleId < uint32_t(m_sampleCount));
			const YmSample& smp = m_samples[voice.sampleId];
			int data = int(int8_t(smp.data[voice.samplePos] ^ ((m_flags & kYmSignedSample)?0:0x80)));
			const int sample=data*int(voice.volume); out+=sample; if(m_trkVoiceCount>1)side+=(v&1)?-sample:sample;	// 6 bits because of MUL volume

			const uint64_t phase=uint64_t(voice.innerClock)+voice.replayRate;
            uint64_t next=uint64_t(voice.samplePos)+phase/m_songInfo.hostReplayRate;
            voice.innerClock=uint32_t(phase%m_songInfo.hostReplayRate);
            if(next>=smp.len){if(voice.loop && smp.repPos<smp.len)next=smp.repPos+(next-smp.len)%(smp.len-smp.repPos);else{voice.running=false;next=0;}}
            voice.samplePos=uint32_t(next);
		}
	}

	if (out > 32767)
		out = 32767;
	else if (out < -32768)
		out = -32768;

	side=std::clamp(side,-32768,32767);
	m_trackerSide=m_muteSteMask ? side : 0;
	m_mixLastSample = int8_t((out >> 8) & m_muteSteMask);
	return int16_t(out) & m_muteSteMask;
}

void YmRenderer::FetchNextDigimixBlock()
{
	m_mixPatternPos++;
	if (m_mixPatternPos >= m_mixPatternCount)
		m_mixPatternPos = 0;

	const char* r8 = (const char*)(m_dataStream + m_mixPatternPos * 12);
	m_mixBankOffset = ReadBE32(r8 + 0);
	m_mixSampleLen = ReadBE32(r8 + 4);
	m_mixCurrentRepeat = ReadBE16(r8 + 8);
	if(m_mixCurrentRepeat<1) m_mixCurrentRepeat=1;
	m_mixReplayRate = ReadBE16(r8 + 10);
}

int16_t YmRenderer::ComputeNextYmMixSample()
{

	m_mixLastSample = (m_mixBank[m_mixBankOffset + m_mixSamplePos] ^ m_mixSignXor);
	m_mixLastSample &= int8_t(m_muteSteMask);

	m_mixFrac += m_mixReplayRate;
	while (m_mixFrac >= m_songInfo.hostReplayRate)
	{
		m_mixSamplePos++;
		if (m_mixSamplePos >= m_mixSampleLen)
		{
			m_mixSamplePos = 0;
			m_mixCurrentRepeat--;
			if (m_mixCurrentRepeat <= 0)
				FetchNextDigimixBlock();
		}
		m_mixFrac -= m_songInfo.hostReplayRate;
	}
	return (int16_t(m_mixLastSample) * 128);
}

int16_t YmRenderer::ComputeNextSample()
{
	int16_t out = 0;
	if ((eYmType::eYMT1 == m_ymType) || (eYmType::eYMT2 == m_ymType))
	{
		const int16_t mid=ComputeNextYmTrackerSample();
		out=m_ym2149.dcAdjustStereo(mid,m_trackerSide);
	}
	else if (eYmType::eMIX1 == m_ymType)
	{
		out = m_ym2149.dcAdjust(ComputeNextYmMixSample());
	}
	else
	{
		out = m_ym2149.ComputeNextSample();

		// tick 2 Atari timers, maybe one of them is running
		for (int t = 0; t < 2; t++)
		{
			if (m_mfp.Tick(t))
			{
				YmFx& fx = m_ymFx[t];
				if (eYmFxType::eSid == fx.type)
				{
					fx.fxPhase++;
					const uint8_t r = (fx.fxPhase & 1)?fx.sidVol : 0;
					YmWrite(fx.ymVoice + 8, r);
				}
				else if (eYmFxType::eSinSid == fx.type)
				{
					static constexpr unsigned sine[8]={0,38,128,218,255,218,128,38};
					YmWrite(fx.ymVoice+8,uint8_t((sine[fx.fxPhase++&7]*fx.sidVol+127)/255));
				}
				else if (eYmFxType::eSyncBuzzer == fx.type)
				{
					YmWrite(13, fx.syncBuzzShape);
				}
				else if (eYmFxType::eDigidrum == fx.type)
				{
					if (fx.fxPhase < fx.sampleLen)
					{
						YmWrite(fx.ymVoice + 8, fx.sample[fx.fxPhase]&15);
						fx.fxPhase++;
					}
					else
					{
						// end digidrum, switch off
						SetTimer(t, 0, 0);
						fx.type = eYmFxType::eNone;
					}
				}
			}
		}
	}
	return out;
}

void YmRenderer::AudioRender(int16_t* buffer, uint32_t count)
{
	AudioRenderInternal(buffer, count, nullptr);
}

void YmRenderer::AudioRenderWithVisualInfos(int16_t* buffer, uint32_t sampleCount, uint32_t* pVisualSamples)
{
	AudioRenderInternal(buffer, sampleCount, pVisualSamples);
}

void YmRenderer::YmWrite(int reg, uint8_t d)
{
	m_ym2149.WritePort(0, reg);	// select reg
	m_ym2149.WritePort(2, d);	// write data
}

void YmRenderer::SetTimer(int slot, int prediv, int count)
{
	// drive Atari timer A or B for YM fx
	m_mfp.Write8((0 == slot) ? 0x19 : 0x1b, prediv);
	m_mfp.Write8((0 == slot) ? 0x1f : 0x21, count);
}

uint32_t YmRenderer::YmFxDecode(int fxSlot, int regCode, int regPrediv, int regCount)
{
	uint32_t skipMask = 0;

	YmFx& fx = m_ymFx[fxSlot];

	int code = ReadInterleaved(regCode)&0xf0;
	int prediv = (ReadInterleaved(regPrediv) >> 5) & 7;
	int count = ReadInterleaved(regCount);

	if (eYmType::eYM5a == m_ymType || eYmType::eYM4a == m_ymType)
	{
		// ym5 fx, convert data into ym6 
		code &= 0x30;
		if (code)
		{
			static const uint8_t sFxCode[2] = {0x0, 0x40}; // ym5 SID & ym5 digidrum
			code |= sFxCode[fxSlot];
		}
	}

	if ((code & 0x30) && prediv)
	{
		fx.ymVoice = ((code&0x30)>>4)-1;
		switch (code & 0xc0)
		{
			case 0x00:		// SID
				fx.type = eYmFxType::eSid;
				fx.sidVol = m_ymType==eYmType::eYM4a ? ReadInterleaved(5)>>4 : ReadInterleaved(fx.ymVoice + 8)&15;
				if(m_ymType==eYmType::eYM4a && (ReadInterleaved(regCode)&64))fx.fxPhase=0;
				skipMask = 1 << (fx.ymVoice + 8);
				SetTimer(fxSlot, prediv, count);
				break;

			case 0x40:		// DigiDrum
				{
					int drumId = ReadInterleaved(fx.ymVoice + 8) & 31;
					if ((drumId >= 0) && (drumId < m_sampleCount) && m_samples[drumId].len != 0)
					{
						fx.type = eYmFxType::eDigidrum;
						fx.sample = m_samples[drumId].data;
						fx.sampleLen = m_samples[drumId].len;
						skipMask = 1 << (fx.ymVoice + 8);
						fx.fxPhase = 0;
						SetTimer(fxSlot, prediv, count);
					}
				}
				break;

			case 0xc0:		// Sync-Buzzer.
				fx.type = eYmFxType::eSyncBuzzer;
				fx.syncBuzzShape = ReadInterleaved(fx.ymVoice + 8) & 15;
				skipMask = 1 << (fx.ymVoice + 8);
				SetTimer(fxSlot, prediv, count);
				break;

			case 0x80: // Eight-step sinus SID (digital approximation).
				fx.type=eYmFxType::eSinSid; fx.sidVol=ReadInterleaved(fx.ymVoice+8)&15;
				skipMask=1<<(fx.ymVoice+8); SetTimer(fxSlot,prediv,count);
				break;
		}
	}
	else
	{
		// no fx, if a fx was running, switch off timer (except for digidrum, they stop by themself)
		if (fx.type != eYmFxType::eDigidrum)
		{
			SetTimer(fxSlot, 0, 0);
			fx.type = eYmFxType::eNone;
		}
	}

	if (fx.type == eYmFxType::eDigidrum)
		skipMask |= 1 << (fx.ymVoice + 8);

	return skipMask;
}

uint8_t YmRenderer::ReadInterleaved(int reg) const
{
	if (m_flags&kYmInterleaved)
		return m_dataStream[m_subSongLenInTick[0]*reg + m_tick];	// stream interleaved

	return m_dataStream[m_tick * m_dataStreamStride + reg];
}

void YmRenderer::Ym2DriverTick()
{

	uint32_t skipMask = 0;
	uint8_t r13 = ReadInterleaved(13);
	if (r13 != 0xff)
	{
		YmWrite(11,ReadInterleaved(11));
		YmWrite(12,0);
		YmWrite(13, 10);
	}

	YmFx& fx = m_ymFx[0];
	uint8_t r10 = ReadInterleaved(10);
	if (r10 & 0x80)
	{
		r10 &= 0x7f;
		uint8_t r12 = ReadInterleaved(12);
		if ((r12) && (r10 < 40))
		{
			// digidrum
			fx.type = eYmFxType::eDigidrum;
			fx.fxPhase = 0;
			fx.sample = ym2Bank+ym2BankOffsets[r10];
			fx.sampleLen = ym2BankLens[r10];
			SetTimer(0, 1, r12);
			fx.ymVoice = 2;
		}
	}

	if (fx.type == eYmFxType::eDigidrum)
	{
		YmWrite(7, ReadInterleaved(7)|0x24);
		skipMask |= (1 << 7)|(1 << (fx.ymVoice + 8));
	}

	// send data to YM
	for (int r = 0; r <= 10; r++)
	{
		if (0 == (skipMask&(1 << r)))
			YmWrite(r, ReadInterleaved(r));
	}
}

void YmRenderer::Ym356DriverTick()
{
	uint32_t skipMask = 0;
	if ((eYmType::eYM4a == m_ymType) || (eYmType::eYM5a == m_ymType) || (eYmType::eYM6a == m_ymType))
	{
		skipMask |= YmFxDecode(0, 1, 6, 14);
		skipMask |= YmFxDecode(1, 3, 8, 15);
	}

	// very specific to ym format: if digidrm is running, switch off noise+tone on the voice
	uint8_t r7 = ReadInterleaved(7);
	for (int fx = 0; fx < 2; fx++)
	{
		if (m_ymFx[fx].type == eYmFxType::eDigidrum)
			r7 |= ((1 << 0) | (1 << 3)) << m_ymFx[fx].ymVoice;
	}
	YmWrite(7, r7);
	skipMask |= (1 << 7);

	// some YM files have one frame delay between enabling env and setting env period.
	// Set a very long period to avoid high pich env a single player tick frame
	int envPer = (ReadInterleaved(12) << 8) | ReadInterleaved(11);
	if (0 == envPer)
	{
		YmWrite(11, 0xff);
		YmWrite(12, 0xff);
		skipMask |= (1 << 11) | (1 << 12);
	}

	// send data to YM
	for (int r = 0; r <= 12; r++)
	{
		if (0 == (skipMask&(1 << r)))
			YmWrite(r, ReadInterleaved(r));
	}
	uint8_t r13 = ReadInterleaved(13);
	if (r13 != 0xff)
		YmWrite(13, r13);
}

void YmRenderer::YmTrackerDriverTick()
{
	for (int v = 0; v < m_trkVoiceCount; v++)
	{
		YmTrackerVoice& voice = m_trkVoices[v];
		uint8_t b0 = ReadInterleaved(v * 4 + 0);
		uint8_t b1 = ReadInterleaved(v * 4 + 1);
		voice.replayRate = (uint16_t(ReadInterleaved(v * 4 + 2)) << 8) | ReadInterleaved(v * 4 + 3);
		if (voice.replayRate)
		{
			voice.replayRate = voice.replayRate << m_trkFreqShift;
			voice.loop = (b1 & 0x40) != 0;
			voice.volume = ((b1 & 63)*64)/63;	// convert to full range [0..64]
			if (0xff != b0)
			{
				// note on
				voice.sampleId = b0;
				voice.samplePos = 0;
				voice.running = b0 < m_sampleCount && m_samples[b0].len != 0;
				voice.innerClock = 0;
			}
		}
		else
			voice.running = false;
	}
}

void YmRenderer::PlayerTick()
{

	switch (m_ymType)
	{
		case eYmType::eYM2a:
			Ym2DriverTick();
			break;
		case eYmType::eYM3a:
		case eYmType::eYM3b:
		case eYmType::eYM4a:
		case eYmType::eYM5a:
		case eYmType::eYM6a:
			Ym356DriverTick();
			break;
		case eYmType::eMIX1:	// on purpose no call, there is no player tick for YM "digimix"
			break;
		case eYmType::eYMT1:
		case eYmType::eYMT2:
			YmTrackerDriverTick();
		default:
			break;
	}

	// next ym music frame
	m_tick++;
	if (m_tick >= m_subSongLenInTick[0])
		m_tick = m_songLoopTick;
}

void	YmRenderer::AudioRenderInternal(int16_t* buffer, uint32_t count, uint32_t* pSampleViewInfo, bool stereo,float* precise)
{
	if (!m_subsongInit) return;
	while (count > 0)
	{
		uint32_t todo = count;

		if (m_ymType != eYmType::eMIX1)		// all format *but* MIX1 should call music driver code per frame tick
		{
			if (0 == m_innerSamplePos)
			{
				PlayerTick();
				m_innerSamplePos = m_samplePerTick;
                m_tickFraction += m_songInfo.hostReplayRate % unsigned(m_songInfo.playerTickRate);
                if(m_tickFraction>=unsigned(m_songInfo.playerTickRate)){ ++m_innerSamplePos; m_tickFraction-=unsigned(m_songInfo.playerTickRate); }
			}

			todo = (m_innerSamplePos <= count) ? m_innerSamplePos : count;
			assert(m_innerSamplePos >= todo);
		}

		if(precise){
            for(uint32_t i=0;i<todo;++i){ComputeNextSample();const float mid=m_ym2149.PreciseMid();const float h=std::min(32767.f-mid,mid+32768.f);const float side=std::clamp(m_ymType==eYmType::eMIX1?0.f:m_ym2149.PreciseSide(),-h,h);*precise++=(mid+side)/32768.f;*precise++=(mid-side)/32768.f;if(pSampleViewInfo)*pSampleViewInfo++=ComputeCurrentVisualLevels();}
        } else if (buffer)
        {
			if (stereo) {
				for(uint32_t i=0;i<todo;++i){int mid=ComputeNextSample(); int head=std::min(32767-mid,mid+32768); int side=std::clamp(m_ymType==eYmType::eMIX1?0:m_ym2149.Side(),-head,head); *buffer++=int16_t(mid+side); *buffer++=int16_t(mid-side); if(pSampleViewInfo)*pSampleViewInfo++=ComputeCurrentVisualLevels();}
			} else if (nullptr == pSampleViewInfo)
			{
				for (uint32_t s = 0; s < todo; s++)
					*buffer++ = ComputeNextSample();
			}
			else
			{
				for (uint32_t s = 0; s < todo; s++)
				{
					*buffer++ = ComputeNextSample();
					*pSampleViewInfo++ = ComputeCurrentVisualLevels();
				}
			}
		}
		else
		{
			// fast forward
			for (uint32_t s = 0; s < todo; s++)
				ComputeNextSample();
		}

		count -= todo;
		if(m_ymType != eYmType::eMIX1) m_innerSamplePos -= todo;
	}
}

void YmRenderer::MuteVoices(uint32_t muteVoiceMask)
{
	m_muteSteMask = (muteVoiceMask & (1<<3)) ? 0 : -1;
	m_ym2149.MuteVoices(muteVoiceMask);
}

const char* YmRenderer::GetFileFormatString() const
{
	switch (m_ymType)
	{
		case eYmType::eYM2a: return "YM 2";
		case eYmType::eYM3a: return "YM 3a";
		case eYmType::eYM3b: return "YM 3b";
		case eYmType::eYM4a: return "YM 4";
		case eYmType::eYM5a: return "YM 5";
		case eYmType::eYM6a: return "YM 6";
		case eYmType::eMIX1: return "YM Digimix";
		case eYmType::eYMT1: return "YM Tracker 1";
		case eYmType::eYMT2: return "YM Tracker 2";
		default:
			break;
	}
	return "";
}

void YmRenderer::AudioRenderStereoFloat(float* buffer,uint32_t count,uint32_t* visual){AudioRenderInternal(nullptr,count,visual,true,buffer);}

void YmRenderer::AudioRenderStereo(int16_t* buffer,uint32_t count,uint32_t* visual){ AudioRenderInternal(buffer,count,visual,true); }
