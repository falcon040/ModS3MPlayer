// Portable simulation of the actual WaveOutSink against a deterministic WinMM
// mock. Validates that no initial PCM frame is discarded or started early.
// Build on Linux (single line):
// g++ -std=c++17 -Itests/mock_winmm -Isrc tests/audio_start_regression.cpp src/audio_waveout.cpp -o /tmp/waveout_test
#include "audio_waveout.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iostream>
#include <vector>

struct FakeWaveOut {
    bool running = false;
    std::deque<WAVEHDR*> queue;
    std::vector<char> played;
    unsigned restarts = 0;
};
static FakeWaveOut* currentDevice = nullptr;
static std::vector<char> allPlayed;
static unsigned restartsTotal = 0;
static void flush(FakeWaveOut* device) {
    while (device->running && !device->queue.empty()) {
        WAVEHDR* h = device->queue.front();
        device->queue.pop_front();
        device->played.insert(device->played.end(), h->lpData, h->lpData + h->dwBufferLength);
        allPlayed.insert(allPlayed.end(), h->lpData, h->lpData + h->dwBufferLength);
        h->dwFlags |= WHDR_DONE;
    }
}
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return new int(0); }
BOOL CloseHandle(HANDLE h) { delete static_cast<int*>(h); return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD) { return WAIT_TIMEOUT; }
MMRESULT waveOutOpen(HWAVEOUT* out, UINT, const WAVEFORMATEX* format, DWORD_PTR, DWORD_PTR, DWORD) {
    assert(format->nSamplesPerSec == 44100 && format->nChannels == 2);
    assert(format->wBitsPerSample == 16);
    currentDevice = *out = new FakeWaveOut;
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutClose(HWAVEOUT d) { flush(d); delete d; currentDevice = nullptr; return 0; }
MMRESULT waveOutPause(HWAVEOUT d) { d->running = false; return 0; }
MMRESULT waveOutRestart(HWAVEOUT d) {
    d->running = true;
    ++d->restarts;
    ++restartsTotal;
    flush(d);
    return 0;
}
MMRESULT waveOutReset(HWAVEOUT d) {
    d->running = false;
    for (auto* h : d->queue) h->dwFlags |= WHDR_DONE;
    d->queue.clear();
    return 0;
}
MMRESULT waveOutWrite(HWAVEOUT d, WAVEHDR* h, UINT) {
    d->queue.push_back(h);
    flush(d);
    return 0;
}
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR* h, UINT) { h->dwFlags &= ~WHDR_DONE; return 0; }
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT) { return 0; }
MMRESULT waveOutGetErrorTextW(MMRESULT, wchar_t* message, UINT) {
    std::wcscpy(message,L"Mock-WinMM error"); return MMSYSERR_NOERROR;
}
MMRESULT waveOutGetPosition(HWAVEOUT d, MMTIME* cursor, UINT) {
    cursor->wType = TIME_SAMPLES;
    cursor->u.sample = static_cast<DWORD>(d->played.size()/4);
    return 0;
}
static std::vector<unsigned char> pattern(int16_t code, size_t frames=2048) {
    std::vector<unsigned char> pcm(frames*4);
    for (size_t i=0;i<frames;i++) {
        std::memcpy(pcm.data()+i*4, &code, sizeof(code));
        std::memcpy(pcm.data()+i*4+2, &code, sizeof(code));
    }
    return pcm;
}
int main() {
    std::wstring error;
    {
        WaveOutSink out;
        out.PrepareForPlayback();
        assert(out.Open(error));
        for (int i=1;i<=5;++i) {
            auto pcm=pattern(i*100);
            assert(out.Write(pcm.data(),static_cast<unsigned>(pcm.size())));
            assert(allPlayed.empty()); // 5 full blocks queued, no start yet
            assert(restartsTotal == 0);
        }
        auto pcm=pattern(600);
        assert(out.Write(pcm.data(),static_cast<unsigned>(pcm.size())));
        assert(restartsTotal==1);
        assert(allPlayed.size() == 6*8192);
        for (int i=0;i<6;i++) {
            int16_t actual{};
            std::memcpy(&actual, allPlayed.data()+i*8192, 2);
            assert(actual==(i+1)*100); // first sample of EVERY block intact
        }
        for (int i=7;i<=10;i++) {
            auto next=pattern(static_cast<int16_t>(i*100));
            assert(out.Write(next.data(),static_cast<unsigned>(next.size())));
        }
        assert(out.Drain());
        assert(allPlayed.size()==10*8192);
        out.Close();
    }
    // A short tune (< 6 buffers) MUST start when Drain is called.
    {
        allPlayed.clear();
        restartsTotal=0;
        WaveOutSink out;
        out.PrepareForPlayback();
        assert(out.Open(error));
        auto pcm=pattern(777,80);
        assert(out.Write(pcm.data(),static_cast<unsigned>(pcm.size())));
        assert(allPlayed.empty());
        assert(out.Drain());
        assert(restartsTotal == 1 && allPlayed.size()==pcm.size());
        out.Close();
    }
    // Pausing during prebuffer must not accidentally start the device.
    {
        allPlayed.clear();
        restartsTotal=0;
        WaveOutSink out;
        out.PrepareForPlayback();
        assert(out.Open(error));
        out.SetPaused(true);
        for(int i=0;i<6;i++) {
            auto pcm=pattern(444);
            assert(out.Write(pcm.data(),static_cast<unsigned>(pcm.size())));
        }
        assert(allPlayed.empty());
        out.SetPaused(false);
        assert(restartsTotal==1 && allPlayed.size()==6*8192);
        assert(out.Drain());
        out.Close();
    }
    // Cancellation before startup must not output stale PCM.
    {
        allPlayed.clear();
        restartsTotal=0;
        WaveOutSink out;
        out.PrepareForPlayback();
        assert(out.Open(error));
        auto pcm=pattern(888);
        assert(out.Write(pcm.data(),static_cast<unsigned>(pcm.size())));
        out.Stop();
        assert(!out.Drain());
        assert(allPlayed.empty());
        out.Close();
    }
    std::cout << "WaveOut startup tests OK: prebuffer, frame 0, short songs, pause, stop\n";
}
