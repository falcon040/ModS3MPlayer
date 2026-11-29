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
int main(){unsigned cases=0;for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u})for(unsigned n:{73u,10001u})for(bool effects:{false,true}){
    AudioSettings cfg{rate,os,bits};cfg.resampler=1;
    std::vector<float> in(n*os*2),ref(n*2+8);for(size_t i=0;i<in.size()/2;++i){in[2*i]=float(.15+.08*sin(i*.02));in[2*i+1]=float(-.1+.06*cos(i*.017));}
    auto quality=soxr_quality_spec(6,SOXR_DOUBLE_PRECISION|SOXR_HI_PREC_CLOCK);quality.phase_response=50;quality.passband_end=(rate==48000?21000.:19400.)/(rate*.5);quality.stopband_begin=1.;auto io=soxr_io_spec(SOXR_FLOAT32_I,SOXR_FLOAT32_I);auto runtime=soxr_runtime_spec(1);runtime.log2_min_dft_size=8;runtime.log2_large_dft_size=12;
    size_t idone=0,odone=0;assert(!soxr_oneshot(rate*os,rate,2,in.data(),n*os,&idone,ref.data(),n+4,&odone,&io,&quality,&runtime));assert(idone==n*os&&odone==n);
    audio_dsp::Settings dsp;if(effects){dsp.equalizer=true;dsp.bands={1,-2,0,2,0,1,0,-1,2,0};dsp.preamp=-6;dsp.crystal=12;dsp.bauer=true;audio_dsp::Processor proc;proc.Apply(ref.data(),n,rate,dsp);}
    WaveOutSink sink;std::wstring err;assert(sink.Reconfigure(cfg,err));sink.SetStereoMonoPercent(0);sink.SetVolumePercent(100);sink.SetDspSettings(dsp);sink.PrepareForPlayback();
    {ConfigurableDownsampler ds(cfg);for(unsigned p=0;p<n;){unsigned chunk=std::min(509u,n-p);std::vector<float> out(chunk*2);assert(ds.Process(in.data()+2*p*os,chunk*os,out.data())==chunk);assert(sink.WriteFloat(out.data(),chunk));p+=chunk;}assert(sink.Drain());assert(std::abs(sink.PlaybackSeconds()-double(n)/rate)<1e-9);}
    sink.Close();if(captured.size()!=2*n){std::cerr<<"count "<<captured.size()<<" expected "<<2*n<<'\n';return 1;}double errmax=0;for(size_t i=0;i<captured.size();++i){float wanted=bits==16?std::lround(ref[i]*32768.f)/32768.f:ref[i];errmax=std::max(errmax,std::abs(double(captured[i])-wanted));}if(errmax>(bits==16?1./32768:1e-6)){std::cerr<<"signal "<<errmax<<'\n';return 1;}++cases;
}std::cout<<cases<<" SoXR WaveOut short/long stream / exact duration / direct-reference sample cases (effects off/on) OK\n";}
