// Portable integration test: real WaveOutSink against a format-aware WinMM mock.
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc tests/audio_float_waveout_regression.cpp src/audio_waveout.cpp -o float_waveout
#include "audio_waveout.h"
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
int main(){
    static_assert(AudioSettings{}.sampleRate==44100 && AudioSettings{}.outputBits==16 && AudioSettings{}.oversampling==4);
    // Startup config is applied before opening any endpoint: only the saved
    // output format may be opened, with no transient 44.1 kHz PCM16 device.
    {
        WaveOutSink boot;std::wstring startupError;
        assert(boot.Reconfigure({48000,8,32},startupError));
        assert(boot.IsOpen() && opened.size()==1);
        assert(opened.back().nSamplesPerSec==48000 && opened.back().wBitsPerSample==32);
        assert(boot.Settings().oversampling==8);
        boot.Close();opened.clear();
    }
    WaveOutSink sink;std::wstring error;assert(sink.Open(error));assert(sink.IsOpen());assert(opened.size()==1 && opened.back().wBitsPerSample==16);
    // Exercise all requested output combinations, including no reopen for OS-only change.
    for(unsigned rate:{44100u,48000u})for(unsigned bits:{16u,32u}){
        assert(sink.Reconfigure({rate,2,bits},error));
        auto opens=opened.size();
        for(unsigned os:{2u,4u,8u}){
            assert(sink.Reconfigure({rate,os,bits},error));assert(opened.size()==opens);
            assert(sink.Settings().FirTaps()==(os==2?81u:os==4?321u:1281u));
            sink.PrepareForPlayback();assert(!sink.HasMusicFrames());sink.SetStereoMonoPercent(50);sink.SetVolumePercent(120);
            // L/R and gain are processed before the one and only quantizer.
            std::array<float,4096> pcm{};
            for(unsigned i=0;i<2048;++i){pcm[2*i]=0.25f+1.0f/1048576;pcm[2*i+1]=-0.125f;}
            for(unsigned i=0;i<3;++i)assert(sink.WriteFloat(pcm.data(),2048));
            // Partial packet also uses frame counts, not 16-bit byte counts.
            assert(sink.WriteFloat(pcm.data(),17));assert(sink.Drain());assert(sink.HasMusicFrames());
            assert(std::abs(sink.PlaybackSeconds()-double(3*2048+17)/rate)<1e-9);
        }
        sink.PrepareForPlayback();sink.SetStereoMonoPercent(0);sink.SetVolumePercent(100);
        std::array<float,4096> quiet{};quiet.fill(1.0f/1048576);
        assert(sink.WriteFloat(quiet.data(),2048));assert(sink.WriteFloat(quiet.data(),2048));assert(sink.Drain());
        sink.PrepareForPlayback();std::array<float,4096> clipping{};clipping.fill(2.0f);
        clipping[1]=std::numeric_limits<float>::quiet_NaN();
        assert(sink.WriteFloat(clipping.data(),2048));assert(sink.Drain());
        sink.Close();
        const float want=(0.25f+1.0f/1048576 - 0.125f*0.5f)*(1.0f/1.5f)*1.2f;
        const float expected=bits==32?want:std::lround(want*32768.0f)/32768.0f;
        assert(std::count(captured.begin(),captured.end(),expected)>=2048);
        assert(std::count(captured.begin(),captured.end(),bits==32?1.0f/1048576:0.0f)>=2048);
        assert(std::count(captured.begin(),captured.end(),bits==32?1.0f:32767.0f/32768)>=2048-1);
        // Explicit reopen after shutdown (Reconfigure clears the shutdown state).
        assert(sink.Reconfigure({rate,4,bits},error));
    }
    // Empty successful drain is not music; even a single silent frame is.
    sink.PrepareForPlayback();assert(sink.Drain()&&!sink.HasMusicFrames());
    sink.PrepareForPlayback();float silence[2]{};assert(sink.WriteFloat(silence,1));
    assert(sink.Drain()&&sink.HasMusicFrames());sink.Stop();
    // Filter-only change must be visible to the decoder without reopening WaveOut.
    {auto cfg=sink.Settings();auto opens=opened.size();cfg.atariAnalogFilter=1;
     assert(sink.Reconfigure(cfg,error));assert(sink.Settings().atariAnalogFilter==1&&opened.size()==opens);
     cfg.atariAnalogFilter=2;assert(sink.Reconfigure(cfg,error));assert(sink.Settings().atariAnalogFilter==2&&opened.size()==opens);
     cfg.atariAnalogFilter=3;assert(!sink.Reconfigure(cfg,error));error.clear();}
    rejectFloat=true;assert(!sink.Reconfigure({44100,4,32},error));assert(!sink.IsOpen());
    assert(sink.Reconfigure({44100,4,16},error));assert(sink.IsOpen()); // manual return to PCM16
    sink.Close();std::cout<<"12 output configurations; float precision, mix/gain, clip, frame cursor and rejected-format recovery OK\n";
}
