// Portable integration test: real WaveOutSink against a format-aware WinMM mock.
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc tests/audio_float_waveout_regression.cpp src/audio_waveout.cpp -o float_waveout
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <iostream>
#include <limits>
#include <thread>
#include <vector>
struct FakeWaveOut {
    WAVEFORMATEX fmt;
    uint64_t bytes = 0;
    std::vector<float> samples;
};
static std::vector<WAVEFORMATEX> opened;
static std::vector<float> captured;
static bool rejectFloat = false;
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return new int(0); }
BOOL CloseHandle(HANDLE h) { delete static_cast<int*>(h); return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(std::min<DWORD>(ms,2)));
    return WAIT_TIMEOUT;
}
MMRESULT waveOutOpen(HWAVEOUT* o,UINT,const WAVEFORMATEX* f,DWORD_PTR,DWORD_PTR,DWORD flags) {
    assert(flags==CALLBACK_EVENT); // no WAVE_FORMAT_QUERY, ever
    assert(f->nChannels==2 && f->nBlockAlign==f->wBitsPerSample/4);
    assert(f->nAvgBytesPerSec==f->nSamplesPerSec*f->nBlockAlign);
    assert(f->wFormatTag==(f->wBitsPerSample==32?WAVE_FORMAT_IEEE_FLOAT:WAVE_FORMAT_PCM));
    opened.push_back(*f);
    if(rejectFloat && f->wBitsPerSample==32) { *o=nullptr; return 1; }
    *o=new FakeWaveOut{*f};return 0;
}
MMRESULT waveOutClose(HWAVEOUT d) {captured=std::move(d->samples);delete d;return 0;}
MMRESULT waveOutPause(HWAVEOUT){return 0;}
MMRESULT waveOutRestart(HWAVEOUT){return 0;}
MMRESULT waveOutReset(HWAVEOUT){return 0;}
MMRESULT waveOutPrepareHeader(HWAVEOUT,WAVEHDR* h,UINT){h->dwFlags&=~WHDR_DONE;return 0;}
MMRESULT waveOutUnprepareHeader(HWAVEOUT,WAVEHDR*,UINT){return 0;}
MMRESULT waveOutGetErrorTextW(MMRESULT,wchar_t* p,UINT){std::wcscpy(p,L"mock reject");return 0;}
MMRESULT waveOutGetPosition(HWAVEOUT d,MMTIME* p,UINT){p->wType=TIME_BYTES;p->u.cb=static_cast<DWORD>(d->bytes);return 0;}
MMRESULT waveOutWrite(HWAVEOUT d,WAVEHDR* h,UINT){
    assert(h->dwBufferLength%d->fmt.nBlockAlign==0);
    assert(h->dwBufferLength<=2048u*d->fmt.nBlockAlign);
    const unsigned step=d->fmt.wBitsPerSample/8;
    std::vector<float> block;
    for(unsigned i=0;i<h->dwBufferLength;i+=step){
        float value;
        if(step==4) std::memcpy(&value,h->lpData+i,4);
        else {int16_t s;std::memcpy(&s,h->lpData+i,2);value=s/32768.0f;}
        assert(std::isfinite(value) && std::abs(value)<=1);
        block.push_back(value);
    }
    if(!std::all_of(block.begin(),block.end(),[](float v){return std::abs(v)==4.f/32768;}))d->samples.insert(d->samples.end(),block.begin(),block.end());
    d->bytes+=h->dwBufferLength;h->dwFlags|=WHDR_DONE;return 0;
}
#include "sc68_codec.h"
#include "codec_support.h"
#include "../third_party/sc68/libsc68/sc68/sc68.h"
#include "../third_party/sc68/file68/sc68/file68.h"
#include "../third_party/sc68/file68/src/replay.inc.h"
#include "zip_memory.h"
extern "C" int mods3m_sc68_gunzip(void*,int,const void*,int);
static unsigned char code[] = {
  0x60,0,0,10, 0x4e,0x75,0x4e,0x75, 0x4e,0x75,0x4e,0x75,
  /* move.l #register/value,$ffff8800 -- YM tone setup */
  0x23,0xfc,0,0,0x40,0,0xff,0xff,0x88,0,
  0x23,0xfc,1,0,0,0,0xff,0xff,0x88,0,
  0x23,0xfc,7,0,0x3e,0,0xff,0xff,0x88,0,
  0x23,0xfc,8,0,0x0f,0,0xff,0xff,0x88,0,
  0x4e,0x75
};
static unsigned char *le32(unsigned char *p, unsigned n) {
  *p++=n; *p++=n>>8; *p++=n>>16; *p++=n>>24; return p;
}
static unsigned char *chunk(unsigned char *p, const char *tag, const void *b, unsigned n) {
  memcpy(p,tag,4); p=le32(p+4,n); if(n) memcpy(p,b,n); return p+n;
}
static unsigned char *number(unsigned char *p,const char *tag,unsigned n) {
  unsigned char b[4]; le32(b,n); return chunk(p,tag,b,4);
}
static int make_sc68(unsigned char *buf,int version,const unsigned *hw,int tracks) {
  const char *id=version==1?SC68_IDSTR:SC68_IDSTR_V2;
  unsigned char *p=buf+strlen(id)+1,*base=p;
  memcpy(buf,id,strlen(id)+1); p=number(p,"SC68",0)-4; /* placeholder base header only */
  for(int i=0;i<tracks;++i) {
    p=chunk(p,"SCMU",0,0); p=number(p,"SCTY",hw[i]); p=number(p,"SCFR",20);
    p=number(p,"SCLP",1); p=chunk(p,"SCDA",code,sizeof(code));
  }
  p=chunk(p,"SCEF",0,0); le32(base+4,(unsigned)(p-base)); return (int)(p-buf);
}
static int make_sndh(unsigned char *buf) {
  static const unsigned char header[]={0x60,0,0,0x20,0x60,0,0,2,0x4e,0x75,0x4e,0x75,
    'S','N','D','H','T','I','T','L','T','e','s','t',0,'H','D','N','S',0,0,0,0,0};
  memcpy(buf,header,sizeof(header)); memcpy(buf+sizeof(header),code+12,sizeof(code)-12);
  return sizeof(header)+sizeof(code)-12;
}
/* 68K driver starts looped STE stereo DMA using its own sample data. */
static int make_dma_sc68(unsigned char *buf,int combined) {
  unsigned char data[320]={0};
  unsigned char *p=data+12;
  memcpy(data,code,12);
  if(combined) { memcpy(p,code+12,sizeof(code)-14);p+=sizeof(code)-14; }
  unsigned start=SC68_LOADADDR+256,end=start+64;
  const unsigned values[][2]={{3,start>>16},{5,start>>8},{7,start},
    {15,end>>16},{17,end>>8},{19,end},{33,3},{1,3}};
  for(unsigned i=0;i<sizeof(values)/sizeof(*values);++i) {
    unsigned char op[]={0x13,0xfc,0,(unsigned char)values[i][1],0xff,0xff,0x89,(unsigned char)values[i][0]};
    memcpy(p,op,sizeof(op));p+=sizeof(op);
  }
  *p++=0x4e;*p++=0x75;
  for(unsigned i=256;i<320;++i)data[i]=(unsigned char)(i*11);
  const char *id=SC68_IDSTR_V2;
  p=buf+strlen(id)+1;unsigned char *base=p;
  memcpy(buf,id,strlen(id)+1);p=number(p,"SC68",0)-4;
  p=chunk(p,"SCMU",0,0);p=number(p,"SCTY",SC68_DMA|(combined?SC68_PSG:0));
  p=number(p,"SCFR",20);p=number(p,"SCLP",1);p=chunk(p,"SCDA",data,sizeof(data));
  p=chunk(p,"SCEF",0,0);le32(base+4,(unsigned)(p-base));return (int)(p-buf);
}

int main(){
    // Embedded resources are compressed gzip streams; test every one with
    // exactly the production C++ decompression bridge and CRC validation.
    unsigned resources=0;for(auto& r:replays){std::vector<uint8_t> b(r.dsize);assert(mods3m_sc68_gunzip(b.data(),r.dsize,r.data,r.csize)==r.dsize);++resources;}
    unsigned char buf[1024];unsigned psg[]={SC68_PSG}, amiga[]={SC68_AGA}, mixed[]={SC68_AGA,SC68_PSG,SC68_AGA,SC68_PSG};
    Sc68TrackInfo info;
    int n=make_sc68(buf,2,mixed,4);std::vector<uint8_t> b(buf,buf+n);assert(ReadSc68InfoMemory(b,info));assert((info.tracks==std::vector<int>{2,4}));assert(info.defaultSong==1);
    n=make_sc68(buf,2,amiga,1);b.assign(buf,buf+n);assert(!ReadSc68InfoMemory(b,info));
    n=make_sndh(buf);b.assign(buf,buf+n);assert(ReadSc68InfoMemory(b,info));assert(info.songs==1);
    n=make_sc68(buf,1,psg,1);b.assign(buf,buf+n);assert(ReadSc68InfoMemory(b,info));
    n=make_dma_sc68(buf,1);b.assign(buf,buf+n);assert(ReadSc68InfoMemory(b,info));
    assert(MusicNameCandidate(L"a.sc68.gz")&&MusicNameCandidate(L"a.sc68")&&MusicNameCandidate(L"a.ice"));
    unsigned cases=0;
    for(bool dma:{false,true}) {
    n=dma?make_dma_sc68(buf,1):make_sc68(buf,2,psg,1);b.assign(buf,buf+n);
    for(unsigned mono:{0u,50u,100u})
    for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u})for(unsigned resampler:{0u,1u}){
      AudioSettings cfg{rate,os,bits};cfg.resampler=resampler;
      WaveOutSink sink;std::wstring err;assert(sink.Reconfigure(cfg,err));sink.SetStereoMonoPercent(mono);sink.SetVolumePercent(100);sink.PrepareForPlayback();
      std::atomic_bool stop{false};std::atomic<uint64_t> total{0};
      if(!PlaySc68Memory(b,1,stop,sink,err,total)){std::wcerr<<err<<L"\n";return 1;}
      assert(sink.HasMusicFrames());assert(total>rate/4&&total<rate/2);sink.Close();
      assert(captured.size()==total*2);assert(std::any_of(captured.begin(),captured.end(),[](float f){return std::abs(f)>0.001f;}));
      if(bits==32)assert(std::any_of(captured.begin(),captured.end(),[](float f){return f*32768.f!=std::trunc(f*32768.f);}));
      bool different=false;for(size_t i=0;i<captured.size();i+=2)different|=captured[i]!=captured[i+1];
      assert(different==(mono!=100));
      ++cases;
    }
    }
    std::cout<<resources<<" embedded gzip resources, "<<cases<<" full SC68/Blackman/SoXR/WinMM-mock configurations passed\n";
}
