// Portable integration test: real WaveOutSink against a format-aware WinMM mock.
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc tests/audio_float_waveout_regression.cpp src/audio_waveout.cpp -o float_waveout
#include "audio_waveout.h"
#include "openmpt_codec.h"
#include <filesystem>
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
    for(unsigned i=0;i<h->dwBufferLength;i+=step){
        float value;
        if(step==4) std::memcpy(&value,h->lpData+i,4);
        else {int16_t s;std::memcpy(&s,h->lpData+i,2);value=s/32768.0f;}
        assert(std::isfinite(value) && std::abs(value)<=1);
        d->samples.push_back(value);
    }
    d->bytes+=h->dwBufferLength;h->dwFlags|=WHDR_DONE;return 0;
}
int main(int argc,char**argv){assert(argc==2);auto path=std::filesystem::path(argv[1]).wstring(); OpenMPTExtraInfo info;assert(ReadOpenMPTExtraInfo(path,info)&&info.channels>0&&!info.metadata.empty());
for(unsigned r:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u}){WaveOutSink sink;std::wstring error;assert(sink.Reconfigure({r,os,bits},error));sink.PrepareForPlayback();sink.SetStereoMonoPercent(0);sink.SetVolumePercent(100);std::atomic_bool cancel{false};std::atomic<uint64_t> total{0};assert(PlayOpenMPT(path,cancel,sink,error,total));assert(error.empty());assert(total>0);assert(sink.PlaybackSeconds()>0);sink.Close();double peak=0;unsigned fractional=0;for(float x:captured){peak=std::max(peak,std::abs(double(x)));fractional+=std::abs(double(x)*32768-std::round(double(x)*32768))>0.001;}assert(peak>0.01);assert(bits==32?fractional>0:fractional==0);std::cout<<r<<" "<<os<<" "<<bits<<" frames="<<total<<" peak="<<peak<<" fractional="<<fractional<<" PASS\n";}}
