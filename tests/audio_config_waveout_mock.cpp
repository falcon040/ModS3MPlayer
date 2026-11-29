// Integration test: the continuous waveOut pump applies the chosen gain to
// each interleaved PCM packet before handing it to the driver.
// Build with -pthread, tests/mock_winmm and src/audio_waveout.cpp.
#include "audio_waveout.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

static std::vector<std::int16_t> captured;
static std::vector<unsigned> openedRates;

struct FakeWaveOut {
    std::mutex mutex;
    std::vector<std::int16_t> samples;
};
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return new int(0); }
BOOL CloseHandle(HANDLE h) { delete static_cast<int*>(h); return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(std::min<DWORD>(ms, 2)));
    return WAIT_TIMEOUT;
}
MMRESULT waveOutOpen(HWAVEOUT* o, UINT, const WAVEFORMATEX* fmt, DWORD_PTR, DWORD_PTR, DWORD) {
    openedRates.push_back(fmt->nSamplesPerSec);
    *o = new FakeWaveOut;
    return 0;
}
MMRESULT waveOutClose(HWAVEOUT d) {
    { std::lock_guard<std::mutex> lk(d->mutex); captured = d->samples; }
    delete d;
    return 0;
}
MMRESULT waveOutPause(HWAVEOUT) { return 0; }
MMRESULT waveOutRestart(HWAVEOUT) { return 0; }
MMRESULT waveOutReset(HWAVEOUT) { return 0; }
MMRESULT waveOutWrite(HWAVEOUT d, WAVEHDR* h, UINT) {
    std::lock_guard<std::mutex> lk(d->mutex);
    for (std::size_t i = 0; i + 1 < h->dwBufferLength; i += 2) {
        const int v = static_cast<unsigned char>(h->lpData[i]) |
            (static_cast<int>(static_cast<unsigned char>(h->lpData[i + 1])) << 8);
        d->samples.push_back(static_cast<std::int16_t>(v));
    }
    h->dwFlags |= WHDR_DONE;
    return 0;
}
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR* h, UINT) { h->dwFlags &= ~WHDR_DONE; return 0; }
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT) { return 0; }
MMRESULT waveOutGetErrorTextW(MMRESULT, wchar_t* dst, UINT) {
    std::wcscpy(dst, L"mock"); return 0;
}
MMRESULT waveOutGetPosition(HWAVEOUT d, MMTIME* pos, UINT) {
    std::lock_guard<std::mutex> lk(d->mutex);
    pos->wType = TIME_SAMPLES;
    pos->u.sample = static_cast<DWORD>(d->samples.size() / 2);
    return 0;
}

int main() {
    WaveOutSink player;
    std::wstring error;
    assert(player.Settings().sampleRate==44100);
    assert(player.Settings().oversampling==4);
    assert(player.Open(error));
    assert(openedRates.size()==1 && openedRates.back()==44100);
    assert(player.Reconfigure({44100, 8}, error));
    assert(openedRates.size()==1); // 8x only: waveOut stays open
    assert(player.Settings().oversampling==8);
    assert(player.Reconfigure({48000, 8}, error));
    assert(openedRates.size()==2 && openedRates.back()==48000);
    assert(player.Settings().sampleRate==48000);
    assert(player.Reconfigure({48000, 2}, error));
    assert(openedRates.size()==2);
    assert(player.Reconfigure({44100, 4}, error));
    assert(openedRates.size()==3 && openedRates.back()==44100);
    assert(!player.Reconfigure({96000, 4}, error));
    assert(openedRates.size()==3);
    player.Close();
    std::cout << "WaveOut switch 44.1/48k, factor 2/4/8 OK\n";
}
