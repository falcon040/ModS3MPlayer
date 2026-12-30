// Portable real WaveOutSink test against a controlled device cursor. The mock
// stops advancing at the end of two music blocks, although the pump can queue
// future idle buffers. The FFT must inspect played, not merely submitted frames.
#include "audio_waveout.h"
#include "stereo_mono_mix.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <iostream>
#include <thread>
struct FakeWaveOut {
    WAVEFORMATEX fmt;
    uint64_t submitted=0, played=0;
    unsigned musicBlocks=0;
};
static bool failPosition = false;
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return new int(0); }
BOOL CloseHandle(HANDLE h) { delete static_cast<int*>(h); return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); return WAIT_TIMEOUT; }
MMRESULT waveOutOpen(HWAVEOUT* o, UINT, const WAVEFORMATEX* f, DWORD_PTR, DWORD_PTR, DWORD) { *o=new FakeWaveOut{*f}; return 0; }
MMRESULT waveOutClose(HWAVEOUT d){delete d;return 0;}
MMRESULT waveOutPause(HWAVEOUT){return 0;}
MMRESULT waveOutRestart(HWAVEOUT){return 0;}
MMRESULT waveOutReset(HWAVEOUT){return 0;}
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR* h,UINT){h->dwFlags&=~WHDR_DONE;return 0;}
MMRESULT waveOutUnprepareHeader(HWAVEOUT,WAVEHDR*,UINT){return 0;}
MMRESULT waveOutGetErrorTextW(MMRESULT,wchar_t* p,UINT){std::wcscpy(p,L"mock");return 0;}
MMRESULT waveOutGetPosition(HWAVEOUT d,MMTIME* p,UINT){if(failPosition)return 1;p->wType=TIME_SAMPLES;p->u.sample=static_cast<DWORD>(d->played);return 0;}
MMRESULT waveOutWrite(HWAVEOUT d,WAVEHDR* h,UINT){
    const unsigned stride=d->fmt.nBlockAlign;
    const unsigned frames=h->dwBufferLength/stride;
    bool music=false;
    for(unsigned i=0;i<frames;++i){
        float v;
        if(stride==8)std::memcpy(&v,h->lpData+i*stride,4);
        else {int16_t q;std::memcpy(&q,h->lpData+i*stride,2);v=q/32768.f;}
        if(std::abs(v)>.01f){music=true;break;}
    }
    d->submitted+=frames;
    if(d->musicBlocks<2){
        if(music)++d->musicBlocks;
        d->played=d->submitted;h->dwFlags|=WHDR_DONE;
    }else assert(!music);
    return 0;
}
int main(){
    spectrum::Analyzer fft;
    for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u}){
        WaveOutSink sink;std::wstring error;
        assert(sink.Reconfigure({rate,os,bits},error));
        sink.PrepareForPlayback();
        sink.SetStereoMonoPercent(50);sink.SetVolumePercent(80);
        std::array<float,spectrum::kFftSize*2> data{};
        for(size_t i=0;i<spectrum::kFftSize;++i){
            const float v=.5f*float(std::sin(2*spectrum::kPi*96*i/spectrum::kFftSize));
            data[2*i]=v;data[2*i+1]=-v*.5f;
        }
        assert(sink.WriteFloat(data.data(),2048));assert(sink.WriteFloat(data.data()+4096,2048));assert(sink.Drain());
        // The pump's completed-header position must be sufficient even before
        // the first successful WinMM cursor query (future idle blocks excluded).
        failPosition=true;
        const auto fallback=sink.GetSpectrumSnapshot();
        failPosition=false;
        auto snap=sink.GetSpectrumSnapshot();assert(snap.valid&&snap.rate==rate);
        assert(fallback.valid&&fallback.stereo==snap.stereo);
        stereo_mono_mix::ApplyFloat(data.data(),spectrum::kFftSize,50);
        for(size_t i=0;i<data.size();++i){
            float want=data[i]*(80.f/100.f);
            if(bits==16)want=std::lround(want*32768.f)/32768.f;
            assert(snap.stereo[i]==want);
        }
        auto bands=fft.Measure(snap);
        assert(*std::max_element(bands.begin(),bands.end())>.5f);
        sink.SetPaused(true);assert(!sink.GetSpectrumSnapshot().valid);
        sink.SetPaused(false);assert(sink.GetSpectrumSnapshot().stereo==snap.stereo);
        sink.Stop();assert(!sink.GetSpectrumSnapshot().valid);
        sink.PrepareForPlayback();assert(!sink.GetSpectrumSnapshot().valid);
        sink.Close();assert(!sink.GetSpectrumSnapshot().valid);
    }
    std::cout<<"12 configurations: final output samples at playback cursor, mix/gain/quantization, pause/resume, stop and track change OK\n";
}
